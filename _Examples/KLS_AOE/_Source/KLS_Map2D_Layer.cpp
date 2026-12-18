#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D_Layer.h>

#include <KLS_Core/_Include/_KLS_Defines.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace KLS
{
    namespace core
    {
        KLS_Map2D_Layer::KLS_Map2D_Layer() = default;
        KLS_Map2D_Layer::~KLS_Map2D_Layer() { cleanup(); }

        bool KLS_Map2D_Layer::create(const KLS_Map2D_LayerConfig& config)
        {
            cleanup();

            if (config.m_CellSize.x <= 0.0f || config.m_CellSize.y <= 0.0f ||
                config.m_Coverage.x <= 0.0f || config.m_Coverage.y <= 0.0f)
                return KLS_FAILURE;

            if (!std::isfinite(config.m_Origin.x) || !std::isfinite(config.m_Origin.y) ||
                !std::isfinite(config.m_Coverage.x) || !std::isfinite(config.m_Coverage.y) ||
                !std::isfinite(config.m_CellSize.x) || !std::isfinite(config.m_CellSize.y))
                return KLS_FAILURE;

            const double countX = std::ceil(static_cast<double>(config.m_Coverage.x)
                / static_cast<double>(config.m_CellSize.x));
            const double countZ = std::ceil(static_cast<double>(config.m_Coverage.y)
                / static_cast<double>(config.m_CellSize.y));

            if (countX < 1.0 || countZ < 1.0 ||
                countX > static_cast<double>(std::numeric_limits<uint32_t>::max()) ||
                countZ > static_cast<double>(std::numeric_limits<uint32_t>::max()))
                return KLS_FAILURE;

            const uint64_t totalCells = static_cast<uint64_t>(countX) * static_cast<uint64_t>(countZ);
            if (totalCells > static_cast<uint64_t>(std::numeric_limits<size_t>::max()))
                return KLS_FAILURE;

            m_Info.m_Name = config.m_Name;
            m_Info.m_Origin = config.m_Origin;
            m_Info.m_Coverage = config.m_Coverage;
            m_Info.m_CellSize = config.m_CellSize;
            m_Info.m_CellCountX = static_cast<uint32_t>(countX);
            m_Info.m_CellCountZ = static_cast<uint32_t>(countZ);
            m_Info.m_HasColdStorage = config.m_EnableColdStorage;

            try
            {
                m_HotCells.assign(static_cast<size_t>(totalCells), KLS_Map2D_CellHot{});
                if (config.m_EnableColdStorage)
                    m_ColdCells.assign(static_cast<size_t>(totalCells), KLS_Map2D_CellCold{});
            }
            catch (...)
            {
                cleanup();
                return KLS_FAILURE;
            }

            m_DirtyRects.clear();
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::cleanup()
        {
            m_HotCells.clear();
            m_ColdCells.clear();
            m_DirtyRects.clear();
            m_Info = {};
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::isInitialized() const noexcept { return !m_HotCells.empty(); }
        const KLS_Map2D_LayerInfo& KLS_Map2D_Layer::getInfo() const noexcept { return m_Info; }

        KLS_Map2D_GridInfo KLS_Map2D_Layer::buildGridInfo(float lineWidth) const noexcept
        {
            KLS_Map2D_GridInfo info;
            if (!isInitialized()) return info;

            info.m_Origin = m_Info.m_Origin;
            info.m_CellSize = m_Info.m_CellSize;
            info.m_CellCountX = m_Info.m_CellCountX;
            info.m_CellCountZ = m_Info.m_CellCountZ;
            info.m_LineWidth = lineWidth;

            info.m_Extent = glm::vec2(
                static_cast<float>(info.m_CellCountX) * info.m_CellSize.x,
                static_cast<float>(info.m_CellCountZ) * info.m_CellSize.y);
            return info;
        }

        uint64_t KLS_Map2D_Layer::getCellIndex(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return static_cast<uint64_t>(c.m_Z) * m_Info.m_CellCountX + c.m_X;
        }

        bool KLS_Map2D_Layer::isValidCell(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return isInitialized()
                && c.m_X < m_Info.m_CellCountX
                && c.m_Z < m_Info.m_CellCountZ;
        }

        // ---- Conversions ----

        bool KLS_Map2D_Layer::worldToCell(const glm::vec2& world, KLS_Map2D_CellCoord& out) const noexcept
        {
            const glm::vec2 local = world - m_Info.m_Origin;

            const double x = std::floor(static_cast<double>(local.x) / static_cast<double>(m_Info.m_CellSize.x));
            const double z = std::floor(static_cast<double>(local.y) / static_cast<double>(m_Info.m_CellSize.y));

            if (x < 0.0 || z < 0.0 ||
                x >= static_cast<double>(m_Info.m_CellCountX) ||
                z >= static_cast<double>(m_Info.m_CellCountZ))
                return KLS_FAILURE;

            out.m_X = static_cast<uint32_t>(x);
            out.m_Z = static_cast<uint32_t>(z);
            return KLS_SUCCESS;
        }

        KLS_Map2D_CellCoord KLS_Map2D_Layer::worldToCellClamped(const glm::vec2& world) const noexcept
        {
            KLS_Map2D_CellCoord out{};
            const glm::vec2 local = world - m_Info.m_Origin;
            const double x = std::floor(static_cast<double>(local.x) / static_cast<double>(m_Info.m_CellSize.x));
            const double z = std::floor(static_cast<double>(local.y) / static_cast<double>(m_Info.m_CellSize.y));

            out.m_X = static_cast<uint32_t>(std::clamp(x, 0.0, static_cast<double>(m_Info.m_CellCountX - 1)));
            out.m_Z = static_cast<uint32_t>(std::clamp(z, 0.0, static_cast<double>(m_Info.m_CellCountZ - 1)));
            return out;
        }

        glm::vec2 KLS_Map2D_Layer::worldToCellF(const glm::vec2& world) const noexcept
        {
            const glm::vec2 local = world - m_Info.m_Origin;
            return glm::vec2(local.x / m_Info.m_CellSize.x, local.y / m_Info.m_CellSize.y);
        }

        glm::vec2 KLS_Map2D_Layer::cellToWorld(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return m_Info.m_Origin + glm::vec2(
                (static_cast<float>(c.m_X) + 0.5f) * m_Info.m_CellSize.x,
                (static_cast<float>(c.m_Z) + 0.5f) * m_Info.m_CellSize.y);
        }

        glm::vec2 KLS_Map2D_Layer::cellDeltaToWorld(const glm::vec2& cellDelta) const noexcept
        {
            return glm::vec2(cellDelta.x * m_Info.m_CellSize.x,
                cellDelta.y * m_Info.m_CellSize.y);
        }

        // ---- Hot accessors ----

        uint16_t KLS_Map2D_Layer::getUserTag(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return m_HotCells[static_cast<size_t>(getCellIndex(c))].m_UserTag;
        }

        uint16_t KLS_Map2D_Layer::getUserFlags(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return m_HotCells[static_cast<size_t>(getCellIndex(c))].m_UserFlags;
        }

        uint8_t KLS_Map2D_Layer::getCost(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return m_HotCells[static_cast<size_t>(getCellIndex(c))].m_Cost;
        }

        bool KLS_Map2D_Layer::setUserTag(const KLS_Map2D_CellCoord& c, uint16_t tag)
        {
            if (!isValidCell(c)) return KLS_FAILURE;
            m_HotCells[static_cast<size_t>(getCellIndex(c))].m_UserTag = tag;
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::setUserFlags(const KLS_Map2D_CellCoord& c, uint16_t flags)
        {
            if (!isValidCell(c)) return KLS_FAILURE;
            m_HotCells[static_cast<size_t>(getCellIndex(c))].m_UserFlags = flags;
            markDirty(c);
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::addUserFlags(const KLS_Map2D_CellCoord& c, uint16_t flags)
        {
            if (!isValidCell(c)) return KLS_FAILURE;
            m_HotCells[static_cast<size_t>(getCellIndex(c))].m_UserFlags |= flags;
            markDirty(c);
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::removeUserFlags(const KLS_Map2D_CellCoord& c, uint16_t flags)
        {
            if (!isValidCell(c)) return KLS_FAILURE;
            m_HotCells[static_cast<size_t>(getCellIndex(c))].m_UserFlags &= static_cast<uint16_t>(~flags);
            markDirty(c);
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::setCost(const KLS_Map2D_CellCoord& c, uint8_t cost)
        {
            if (!isValidCell(c)) return KLS_FAILURE;
            m_HotCells[static_cast<size_t>(getCellIndex(c))].m_Cost = cost;
            markDirty(c);
            return KLS_SUCCESS;
        }

        KLS_Map2D_CellHot* KLS_Map2D_Layer::getHotCells()       noexcept { return m_HotCells.data(); }
        const KLS_Map2D_CellHot* KLS_Map2D_Layer::getHotCells() const noexcept { return m_HotCells.data(); }

        // ---- Cold ----

        bool KLS_Map2D_Layer::hasColdStorage() const noexcept { return !m_ColdCells.empty(); }

        bool KLS_Map2D_Layer::getHeight(const KLS_Map2D_CellCoord& c, float& outHeight) const noexcept
        {
            if (!isValidCell(c) || m_ColdCells.empty()) return KLS_FAILURE;
            outHeight = m_ColdCells[static_cast<size_t>(getCellIndex(c))].m_Height;
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::getNormal(const KLS_Map2D_CellCoord& c, glm::vec3& outNormal) const noexcept
        {
            if (!isValidCell(c) || m_ColdCells.empty()) return KLS_FAILURE;
            outNormal = m_ColdCells[static_cast<size_t>(getCellIndex(c))].m_Normal;
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::getCellCold(const KLS_Map2D_CellCoord& c, KLS_Map2D_CellCold& out) const noexcept
        {
            if (!isValidCell(c) || m_ColdCells.empty()) return KLS_FAILURE;
            out = m_ColdCells[static_cast<size_t>(getCellIndex(c))];
            return KLS_SUCCESS;
        }

        bool KLS_Map2D_Layer::setCellCold(const KLS_Map2D_CellCoord& c, const KLS_Map2D_CellCold& in)
        {
            if (!isValidCell(c) || m_ColdCells.empty()) return KLS_FAILURE;
            m_ColdCells[static_cast<size_t>(getCellIndex(c))] = in;
            return KLS_SUCCESS;
        }

        KLS_Map2D_CellCold* KLS_Map2D_Layer::getColdCells()       noexcept { return m_ColdCells.data(); }
        const KLS_Map2D_CellCold* KLS_Map2D_Layer::getColdCells() const noexcept { return m_ColdCells.data(); }

        // ---- Dirty tracking ----

        void KLS_Map2D_Layer::appendDirty(const KLS_Map2D_DirtyRect& r)
        {
            for (auto& existing : m_DirtyRects)
            {
                const bool overlaps =
                    !(r.m_MaxX < existing.m_MinX || r.m_MinX > existing.m_MaxX ||
                        r.m_MaxZ < existing.m_MinZ || r.m_MinZ > existing.m_MaxZ);

                if (overlaps)
                {
                    existing.m_MinX = std::min(existing.m_MinX, r.m_MinX);
                    existing.m_MinZ = std::min(existing.m_MinZ, r.m_MinZ);
                    existing.m_MaxX = std::max(existing.m_MaxX, r.m_MaxX);
                    existing.m_MaxZ = std::max(existing.m_MaxZ, r.m_MaxZ);
                    return;
                }
            }
            m_DirtyRects.push_back(r);
        }

        void KLS_Map2D_Layer::markDirty(const KLS_Map2D_CellCoord& c, uint32_t radius)
        {
            if (!isValidCell(c)) return;

            KLS_Map2D_DirtyRect r;
            r.m_MinX = (c.m_X > radius) ? (c.m_X - radius) : 0;
            r.m_MinZ = (c.m_Z > radius) ? (c.m_Z - radius) : 0;
            r.m_MaxX = std::min(c.m_X + radius + 1, m_Info.m_CellCountX);
            r.m_MaxZ = std::min(c.m_Z + radius + 1, m_Info.m_CellCountZ);
            appendDirty(r);
        }

        void KLS_Map2D_Layer::markRectDirty(uint32_t minX, uint32_t minZ, uint32_t maxX, uint32_t maxZ)
        {
            if (minX >= maxX || minZ >= maxZ) return;
            KLS_Map2D_DirtyRect r;
            r.m_MinX = std::min(minX, m_Info.m_CellCountX);
            r.m_MinZ = std::min(minZ, m_Info.m_CellCountZ);
            r.m_MaxX = std::min(maxX, m_Info.m_CellCountX);
            r.m_MaxZ = std::min(maxZ, m_Info.m_CellCountZ);
            appendDirty(r);
        }

        const std::vector<KLS_Map2D_DirtyRect>& KLS_Map2D_Layer::getDirtyRects() const noexcept { return m_DirtyRects; }
        void KLS_Map2D_Layer::clearDirtyRects() noexcept { m_DirtyRects.clear(); }

    } // namespace core
} // namespace KLS