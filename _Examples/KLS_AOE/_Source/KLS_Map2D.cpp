#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>

#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/_Include/_KLS_Defines.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace KLS
{
    namespace core
    {
        namespace
        {
            constexpr size_t kSampleRowsPerJob = 32;
        }

        KLS_Map2D::KLS_Map2D() = default;
        KLS_Map2D::~KLS_Map2D() { cleanup(); }

        bool KLS_Map2D::create(const KLS_Map2D_SourceData& source, KLS_JobSystem* jobs)
        {
            cleanup();

            if (source.m_Width < 2 || source.m_Height < 2 ||
                source.m_Size.x <= 0.0f || source.m_Size.y <= 0.0f)
                return KLS_FAILURE;

            if (!std::isfinite(source.m_Origin.x) || !std::isfinite(source.m_Origin.y) ||
                !std::isfinite(source.m_Size.x) || !std::isfinite(source.m_Size.y))
                return KLS_FAILURE;

            const uint64_t expected =
                static_cast<uint64_t>(source.m_Width) * static_cast<uint64_t>(source.m_Height);

            if (expected != source.m_Heights.size() ||
                expected > static_cast<uint64_t>(std::numeric_limits<size_t>::max()))
                return KLS_FAILURE;

            for (float h : source.m_Heights)
                if (!std::isfinite(h)) return KLS_FAILURE;

            try
            {
                m_Heights.resize(static_cast<size_t>(expected));
                m_Slopes.resize(static_cast<size_t>(expected));

                if (jobs)
                {
                    jobs->ParallelFor(0, m_Heights.size(),
                        [this, &source](size_t i) { m_Heights[i] = source.m_Heights[i]; });
                }
                else
                {
                    m_Heights = source.m_Heights;
                }
            }
            catch (...)
            {
                cleanup();
                return KLS_FAILURE;
            }

            m_Origin = source.m_Origin;
            m_Size = source.m_Size;
            m_SourceWidth = source.m_Width;
            m_SourceHeight = source.m_Height;
            m_Initialized = true;

            buildSlopeTable(jobs);
            return KLS_SUCCESS;
        }

        bool KLS_Map2D::cleanup()
        {
            m_Layers.clear();
            m_Heights.clear();
            m_Slopes.clear();
            m_Origin = glm::vec2(0.0f);
            m_Size = glm::vec2(0.0f);
            m_SourceWidth = 0;
            m_SourceHeight = 0;
            m_Initialized = false;
            return KLS_SUCCESS;
        }

        bool KLS_Map2D::isInitialized() const noexcept { return m_Initialized; }

        const glm::vec2& KLS_Map2D::getOrigin() const noexcept { return m_Origin; }
        const glm::vec2& KLS_Map2D::getSize()   const noexcept { return m_Size; }

        uint32_t KLS_Map2D::getSourceWidth()  const noexcept { return m_SourceWidth; }
        uint32_t KLS_Map2D::getSourceHeight() const noexcept { return m_SourceHeight; }

        float KLS_Map2D::getHeightAt(uint32_t x, uint32_t z) const noexcept
        {
            return m_Heights[static_cast<size_t>(z) * m_SourceWidth + x];
        }

        bool KLS_Map2D::sampleHeightInternal(const glm::vec2& world, float& outHeight) const noexcept
        {
            const glm::vec2 local = world - m_Origin;

            const double sx = static_cast<double>(local.x) / m_Size.x * (m_SourceWidth - 1);
            const double sz = static_cast<double>(local.y) / m_Size.y * (m_SourceHeight - 1);

            const double cx = std::clamp(sx, 0.0, static_cast<double>(m_SourceWidth - 1));
            const double cz = std::clamp(sz, 0.0, static_cast<double>(m_SourceHeight - 1));

            const uint32_t x0 = static_cast<uint32_t>(std::floor(cx));
            const uint32_t z0 = static_cast<uint32_t>(std::floor(cz));
            const uint32_t x1 = std::min(x0 + 1, m_SourceWidth - 1);
            const uint32_t z1 = std::min(z0 + 1, m_SourceHeight - 1);

            const float fx = static_cast<float>(cx - x0);
            const float fz = static_cast<float>(cz - z0);

            const float h00 = getHeightAt(x0, z0);
            const float h10 = getHeightAt(x1, z0);
            const float h01 = getHeightAt(x0, z1);
            const float h11 = getHeightAt(x1, z1);

            outHeight = glm::mix(glm::mix(h00, h10, fx),
                glm::mix(h01, h11, fx), fz);
            return KLS_SUCCESS;
        }

        bool KLS_Map2D::sampleHeight(const glm::vec2& world, float& outHeight) const noexcept
        {
            if (!m_Initialized ||
                !std::isfinite(world.x) || !std::isfinite(world.y))
                return KLS_FAILURE;
            return sampleHeightInternal(world, outHeight);
        }

        bool KLS_Map2D::sampleTerrain(const glm::vec2& world, float& outHeight, glm::vec3& outNormal) const noexcept
        {
            if (!sampleHeight(world, outHeight)) return KLS_FAILURE;

            const glm::vec2 local = world - m_Origin;
            const double sx = static_cast<double>(local.x) / m_Size.x * (m_SourceWidth - 1);
            const double sz = static_cast<double>(local.y) / m_Size.y * (m_SourceHeight - 1);
            const uint32_t ix = static_cast<uint32_t>(std::clamp(
                std::floor(sx), 0.0, static_cast<double>(m_SourceWidth - 1)));
            const uint32_t iz = static_cast<uint32_t>(std::clamp(
                std::floor(sz), 0.0, static_cast<double>(m_SourceHeight - 1)));

            const glm::vec2 slope = m_Slopes[static_cast<size_t>(iz) * m_SourceWidth + ix];
            outNormal = glm::normalize(glm::vec3(-slope.x, 1.0f, -slope.y));
            return KLS_SUCCESS;
        }

        void KLS_Map2D::buildSlopeTable(KLS_JobSystem* jobs)
        {
            const uint32_t W = m_SourceWidth;
            const uint32_t H = m_SourceHeight;
            const float stepX = m_Size.x / static_cast<float>(W - 1);
            const float stepZ = m_Size.y / static_cast<float>(H - 1);
            const float inv2StepX = 1.0f / (2.0f * stepX);
            const float inv2StepZ = 1.0f / (2.0f * stepZ);

            auto work = [this, W, H, inv2StepX, inv2StepZ](size_t idx)
                {
                    const uint32_t z = static_cast<uint32_t>(idx / W);
                    const uint32_t x = static_cast<uint32_t>(idx % W);

                    const uint32_t xL = (x > 0) ? (x - 1) : 0;
                    const uint32_t xR = (x + 1 < W) ? (x + 1) : (W - 1);
                    const uint32_t zD = (z > 0) ? (z - 1) : 0;
                    const uint32_t zU = (z + 1 < H) ? (z + 1) : (H - 1);

                    const float hL = m_Heights[static_cast<size_t>(z) * W + xL];
                    const float hR = m_Heights[static_cast<size_t>(z) * W + xR];
                    const float hD = m_Heights[static_cast<size_t>(zD) * W + x];
                    const float hU = m_Heights[static_cast<size_t>(zU) * W + x];

                    m_Slopes[idx] = glm::vec2(
                        (hR - hL) * ((xL == xR) ? 0.0f : inv2StepX),
                        (hU - hD) * ((zD == zU) ? 0.0f : inv2StepZ));
                };

            const size_t total = static_cast<size_t>(W) * H;
            if (jobs)
            {
                const size_t rowChunks = (H + kSampleRowsPerJob - 1) / kSampleRowsPerJob;
                jobs->ParallelFor(0, rowChunks, [&](size_t chunk)
                    {
                        const size_t begin = chunk * kSampleRowsPerJob * W;
                        const size_t end = std::min(begin + kSampleRowsPerJob * W, total);
                        for (size_t i = begin; i < end; ++i) work(i);
                    });
            }
            else
            {
                for (size_t i = 0; i < total; ++i) work(i);
            }
        }

        bool KLS_Map2D::addLayer(const KLS_Map2D_LayerConfig& config, uint32_t& outLayerIndex)
        {
            if (!m_Initialized) return KLS_FAILURE;

            if (config.m_Origin.x < m_Origin.x ||
                config.m_Origin.y < m_Origin.y ||
                config.m_Origin.x + config.m_Coverage.x > m_Origin.x + m_Size.x ||
                config.m_Origin.y + config.m_Coverage.y > m_Origin.y + m_Size.y)
                return KLS_FAILURE;

            auto layer = std::make_unique<KLS_Map2D_Layer>();
            if (!layer->create(config)) return KLS_FAILURE;

            try { m_Layers.push_back(std::move(layer)); }
            catch (...) { return KLS_FAILURE; }

            outLayerIndex = static_cast<uint32_t>(m_Layers.size() - 1);
            return KLS_SUCCESS;
        }

        bool KLS_Map2D::removeLayer(uint32_t layerIndex)
        {
            if (layerIndex >= m_Layers.size()) return KLS_FAILURE;
            m_Layers.erase(m_Layers.begin() + layerIndex);
            return KLS_SUCCESS;
        }

        KLS_Map2D_Layer* KLS_Map2D::getLayer(uint32_t layerIndex) noexcept
        {
            return layerIndex < m_Layers.size() ? m_Layers[layerIndex].get() : nullptr;
        }

        const KLS_Map2D_Layer* KLS_Map2D::getLayer(uint32_t layerIndex) const noexcept
        {
            return layerIndex < m_Layers.size() ? m_Layers[layerIndex].get() : nullptr;
        }

        size_t KLS_Map2D::getLayerCount() const noexcept { return m_Layers.size(); }

        void KLS_Map2D::sampleCellCold(KLS_Map2D_Layer& layer, const KLS_Map2D_CellCoord& c) const
        {
            const glm::vec2 center = layer.cellToWorld(c);

            float centerHeight = 0.0f;
            if (!sampleHeightInternal(center, centerHeight)) return;

            const glm::vec2 local = center - m_Origin;
            const double sx = static_cast<double>(local.x) / m_Size.x * (m_SourceWidth - 1);
            const double sz = static_cast<double>(local.y) / m_Size.y * (m_SourceHeight - 1);
            const uint32_t ix = static_cast<uint32_t>(std::clamp(
                std::floor(sx), 0.0, static_cast<double>(m_SourceWidth - 1)));
            const uint32_t iz = static_cast<uint32_t>(std::clamp(
                std::floor(sz), 0.0, static_cast<double>(m_SourceHeight - 1)));
            const glm::vec2 slope = m_Slopes[static_cast<size_t>(iz) * m_SourceWidth + ix];
            const glm::vec3 normal = glm::normalize(glm::vec3(-slope.x, 1.0f, -slope.y));

            const glm::vec2 half = layer.getInfo().m_CellSize * 0.5f;
            const glm::vec2 samples[4] = {
                center + glm::vec2(-half.x, -half.y),
                center + glm::vec2(half.x, -half.y),
                center + glm::vec2(-half.x,  half.y),
                center + glm::vec2(half.x,  half.y),
            };

            float minH = centerHeight;
            float maxH = centerHeight;
            for (const auto& p : samples)
            {
                const glm::vec2 clamped(
                    std::clamp(p.x, m_Origin.x, m_Origin.x + m_Size.x),
                    std::clamp(p.y, m_Origin.y, m_Origin.y + m_Size.y));
                float s = 0.0f;
                if (sampleHeightInternal(clamped, s))
                {
                    minH = std::min(minH, s);
                    maxH = std::max(maxH, s);
                }
            }

            KLS_Map2D_CellCold cold;
            cold.m_Height = centerHeight;
            cold.m_MinHeight = minH;
            cold.m_MaxHeight = maxH;
            cold.m_Normal = normal;
            layer.setCellCold(c, cold);
        }

        bool KLS_Map2D::sampleCell(uint32_t layerIndex, const KLS_Map2D_CellCoord& c)
        {
            KLS_Map2D_Layer* layer = getLayer(layerIndex);
            if (!layer || !layer->isValidCell(c) || !layer->hasColdStorage())
                return KLS_FAILURE;
            sampleCellCold(*layer, c);
            return KLS_SUCCESS;
        }

        bool KLS_Map2D::sampleAllCells(uint32_t layerIndex, KLS_JobSystem* jobs)
        {
            KLS_Map2D_Layer* layer = getLayer(layerIndex);
            if (!layer || !layer->hasColdStorage()) return KLS_FAILURE;

            const auto& info = layer->getInfo();
            const uint32_t W = info.m_CellCountX;
            const uint32_t H = info.m_CellCountZ;

            if (jobs)
            {
                const size_t rowChunks = (H + kSampleRowsPerJob - 1) / kSampleRowsPerJob;
                jobs->ParallelFor(0, rowChunks, [this, layer, W](size_t chunk)
                    {
                        const uint32_t zBegin = static_cast<uint32_t>(chunk * kSampleRowsPerJob);
                        const uint32_t zEnd = std::min(zBegin + static_cast<uint32_t>(kSampleRowsPerJob),
                            layer->getInfo().m_CellCountZ);
                        KLS_Map2D_CellCoord c;
                        for (uint32_t z = zBegin; z < zEnd; ++z)
                        {
                            c.m_Z = z;
                            for (uint32_t x = 0; x < W; ++x)
                            {
                                c.m_X = x;
                                sampleCellCold(*layer, c);
                            }
                        }
                    });
            }
            else
            {
                KLS_Map2D_CellCoord c;
                for (uint32_t z = 0; z < H; ++z)
                {
                    c.m_Z = z;
                    for (uint32_t x = 0; x < W; ++x)
                    {
                        c.m_X = x;
                        sampleCellCold(*layer, c);
                    }
                }
            }
            return KLS_SUCCESS;
        }

    } // namespace core
} // namespace KLS