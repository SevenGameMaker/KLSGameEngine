#include <KLS_Core/KLS_Map2D/_Include/KLS_VisibilityGrid.h>

#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/_Include/_KLS_Defines.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace KLS
{
    namespace core
    {
        // ============================================================
        // Stable per-worker slot shim.
        // KLS_JobSystem exposes no GetCurrentThreadIndex(); assign a stable
        // thread_local slot on first entry into any job. If the engine ever
        // gains GetCurrentThreadIndex(), delete this and call it directly.
        // ============================================================
        namespace
        {
            constexpr uint32_t kMaxWorkerSlots = 64;

            std::atomic<uint32_t> g_NextWorkerSlot{ 0 };

            inline uint32_t currentWorkerSlot() noexcept
            {
                thread_local const uint32_t slot =
                    []() -> uint32_t
                    {
                        const uint32_t id = g_NextWorkerSlot.fetch_add(1, std::memory_order_relaxed);
                        return (id < kMaxWorkerSlots) ? id : 0;
                    }();
                return slot;
            }
        }

        KLS_VisibilityGrid::KLS_VisibilityGrid() = default;
        KLS_VisibilityGrid::~KLS_VisibilityGrid() { cleanup(); }

        bool KLS_VisibilityGrid::create(const KLS_Map2D_Layer& layer, uint32_t playerCount)
        {
            cleanup();

            if (!layer.isInitialized()) return KLS_FAILURE;
            if (playerCount == 0 || playerCount > kMaxPlayers) return KLS_FAILURE;

            const auto& info = layer.getInfo();
            if (info.m_CellCountX == 0 || info.m_CellCountZ == 0) return KLS_FAILURE;

            m_CellCountX = info.m_CellCountX;
            m_CellCountZ = info.m_CellCountZ;
            m_PlayerCount = playerCount;

            const size_t total = static_cast<size_t>(m_CellCountX) * m_CellCountZ;
            try
            {
                m_Visible.assign(total, 0);
                m_Explored.assign(total, 0);
            }
            catch (...)
            {
                cleanup();
                return KLS_FAILURE;
            }
            return KLS_SUCCESS;
        }

        bool KLS_VisibilityGrid::cleanup()
        {
            m_Visible.clear();
            m_Explored.clear();
            m_ThreadScratchVisible.clear();
            m_ThreadScratchExplored.clear();
            m_ScratchReady = false;
            m_CellCountX = 0;
            m_CellCountZ = 0;
            m_PlayerCount = 0;
            return KLS_SUCCESS;
        }

        bool KLS_VisibilityGrid::isInitialized() const noexcept { return !m_Visible.empty(); }
        uint32_t KLS_VisibilityGrid::getCellCountX()  const noexcept { return m_CellCountX; }
        uint32_t KLS_VisibilityGrid::getCellCountZ()  const noexcept { return m_CellCountZ; }
        uint32_t KLS_VisibilityGrid::getPlayerCount() const noexcept { return m_PlayerCount; }

        uint64_t KLS_VisibilityGrid::getCellIndex(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return static_cast<uint64_t>(c.m_Z) * m_CellCountX + c.m_X;
        }

        bool KLS_VisibilityGrid::isValidCell(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return c.m_X < m_CellCountX && c.m_Z < m_CellCountZ;
        }

        void KLS_VisibilityGrid::clearVisible()
        {
            std::memset(m_Visible.data(), 0, m_Visible.size());
        }

        void KLS_VisibilityGrid::revealCircleTo(uint8_t* visibleBuf,
            uint8_t* exploredBuf,
            uint32_t cellCountX,
            uint32_t cellCountZ,
            const KLS_Map2D_CellCoord& center,
            float radius,
            uint8_t player) noexcept
        {
            if (radius <= 0.0f) return;
            if (center.m_X >= cellCountX || center.m_Z >= cellCountZ) return;

            const uint8_t bit = static_cast<uint8_t>(1u << player);

            const int32_t cx = static_cast<int32_t>(center.m_X);
            const int32_t cz = static_cast<int32_t>(center.m_Z);

            const int32_t ir = static_cast<int32_t>(std::ceil(radius));
            const float   r2 = radius * radius;

            const int32_t xMin = std::max(cx - ir, 0);
            const int32_t xMax = std::min(cx + ir, static_cast<int32_t>(cellCountX) - 1);
            const int32_t zMin = std::max(cz - ir, 0);
            const int32_t zMax = std::min(cz + ir, static_cast<int32_t>(cellCountZ) - 1);

            for (int32_t z = zMin; z <= zMax; ++z)
            {
                const int32_t dz = z - cz;
                for (int32_t x = xMin; x <= xMax; ++x)
                {
                    const int32_t dx = x - cx;
                    const float   d2 = static_cast<float>(dx * dx + dz * dz);
                    if (d2 > r2) continue;

                    const size_t idx = static_cast<size_t>(z) * cellCountX + x;
                    visibleBuf[idx] |= bit;
                    exploredBuf[idx] |= bit;
                }
            }
        }

        void KLS_VisibilityGrid::revealCircle(const KLS_Map2D_CellCoord& center,
            float radius,
            uint8_t player)
        {
            if (!isInitialized()) return;
            if (player >= m_PlayerCount) return;

            revealCircleTo(m_Visible.data(),
                m_Explored.data(),
                m_CellCountX,
                m_CellCountZ,
                center,
                radius,
                player);
        }

        void KLS_VisibilityGrid::ensureScratchBuffers(uint32_t threadCount) const
        {
            const size_t total = m_Visible.size();
            const uint32_t slots = std::min(threadCount, kMaxWorkerSlots);

            if (!m_ScratchReady ||
                m_ThreadScratchVisible.size() != slots ||
                m_ThreadScratchExplored.size() != slots)
            {
                m_ThreadScratchVisible.assign(slots, std::vector<uint8_t>(total, 0));
                m_ThreadScratchExplored.assign(slots, std::vector<uint8_t>(total, 0));
                m_ScratchReady = true;
            }
        }

        void KLS_VisibilityGrid::revealBatch(const RevealRequest* units,
            size_t count,
            KLS_JobSystem* jobs)
        {
            revealBatchInternal(nullptr, units, count, nullptr, nullptr, jobs);
        }

        void KLS_VisibilityGrid::revealBatchLoS(const KLS_Map2D_Layer& layer,
            const RevealRequest* units,
            size_t count,
            BlockingPredicate blocks,
            void* userData,
            KLS_JobSystem* jobs)
        {
            if (!blocks)
            {
                // No predicate means "nothing blocks" -> fall back to plain reveal.
                revealBatch(units, count, jobs);
                return;
            }
            revealBatchInternal(&layer, units, count, blocks, userData, jobs);
        }

        void KLS_VisibilityGrid::revealBatchInternal(const KLS_Map2D_Layer* layer,
            const RevealRequest* units,
            size_t count,
            BlockingPredicate blocks,
            void* userData,
            KLS_JobSystem* jobs)
        {
            if (!isInitialized() || count == 0) return;

            const size_t total = m_Visible.size();

            // Small batch: single-threaded. Dispatch overhead dominates
            // below ~256 requests.
            if (!jobs || count < 256)
            {
                for (size_t i = 0; i < count; ++i)
                {
                    if (layer && blocks)
                    {
                        // LoS-aware serial path. Implement inline; the
                        // parallel path below uses the same primitive.
                        const auto& req = units[i];
                        const uint8_t bit = static_cast<uint8_t>(1u << req.m_Player);

                        const int32_t cx = static_cast<int32_t>(req.m_Center.m_X);
                        const int32_t cz = static_cast<int32_t>(req.m_Center.m_Z);
                        const int32_t ir = static_cast<int32_t>(std::ceil(req.m_Radius));
                        const float   r2 = req.m_Radius * req.m_Radius;

                        const int32_t xMin = std::max(cx - ir, 0);
                        const int32_t xMax = std::min(cx + ir, static_cast<int32_t>(m_CellCountX) - 1);
                        const int32_t zMin = std::max(cz - ir, 0);
                        const int32_t zMax = std::min(cz + ir, static_cast<int32_t>(m_CellCountZ) - 1);

                        for (int32_t z = zMin; z <= zMax; ++z)
                        {
                            const int32_t dz = z - cz;
                            for (int32_t x = xMin; x <= xMax; ++x)
                            {
                                const int32_t dx = x - cx;
                                const float   d2 = static_cast<float>(dx * dx + dz * dz);
                                if (d2 > r2) continue;

                                KLS_Map2D_CellCoord target
                                {
                                    static_cast<uint32_t>(x),
                                    static_cast<uint32_t>(z)
                                };

                                bool blocked = false;
                                layer->traceLine(req.m_Center, target,
                                    [&](const KLS_Map2D_CellCoord& tc) -> bool
                                    {
                                        // Skip the source cell; only intermediate
                                        // cells occlude.
                                        if (tc == req.m_Center)   return true;
                                        if (tc == target)         return true;
                                        if (blocks(*layer, tc, userData))
                                        {
                                            blocked = true;
                                            return false;
                                        }
                                        return true;
                                    });

                                if (blocked) continue;

                                const size_t idx = static_cast<size_t>(z) * m_CellCountX + x;
                                m_Visible[idx] |= bit;
                                m_Explored[idx] |= bit;
                            }
                        }
                    }
                    else
                    {
                        revealCircleTo(m_Visible.data(),
                            m_Explored.data(),
                            m_CellCountX,
                            m_CellCountZ,
                            units[i].m_Center,
                            units[i].m_Radius,
                            units[i].m_Player);
                    }
                }
                return;
            }

            // ---- Parallel path ----
            const uint32_t threadCount = static_cast<uint32_t>(jobs->GetThreadCount());
            const uint32_t slots = std::min(threadCount, kMaxWorkerSlots);
            if (slots == 0) return;

            ensureScratchBuffers(threadCount);

            jobs->ParallelFor(0, slots, [this, total](size_t s)
                {
                    std::memset(m_ThreadScratchVisible[s].data(), 0, total);
                    std::memset(m_ThreadScratchExplored[s].data(), 0, total);
                });

            jobs->ParallelFor(0, count, [this, units, layer, blocks, userData](size_t i)
                {
                    const uint32_t slot = currentWorkerSlot();
                    const uint32_t safeSlot = (slot < m_ThreadScratchVisible.size())
                        ? slot
                        : 0;

                    uint8_t* visScratch = m_ThreadScratchVisible[safeSlot].data();
                    uint8_t* expScratch = m_ThreadScratchExplored[safeSlot].data();

                    if (layer && blocks)
                    {
                        const auto& req = units[i];
                        const uint8_t bit = static_cast<uint8_t>(1u << req.m_Player);

                        const int32_t cx = static_cast<int32_t>(req.m_Center.m_X);
                        const int32_t cz = static_cast<int32_t>(req.m_Center.m_Z);
                        const int32_t ir = static_cast<int32_t>(std::ceil(req.m_Radius));
                        const float   r2 = req.m_Radius * req.m_Radius;

                        const int32_t xMin = std::max(cx - ir, 0);
                        const int32_t xMax = std::min(cx + ir, static_cast<int32_t>(m_CellCountX) - 1);
                        const int32_t zMin = std::max(cz - ir, 0);
                        const int32_t zMax = std::min(cz + ir, static_cast<int32_t>(m_CellCountZ) - 1);

                        for (int32_t z = zMin; z <= zMax; ++z)
                        {
                            const int32_t dz = z - cz;
                            for (int32_t x = xMin; x <= xMax; ++x)
                            {
                                const int32_t dx = x - cx;
                                const float   d2 = static_cast<float>(dx * dx + dz * dz);
                                if (d2 > r2) continue;

                                KLS_Map2D_CellCoord target
                                {
                                    static_cast<uint32_t>(x),
                                    static_cast<uint32_t>(z)
                                };

                                bool blocked = false;
                                layer->traceLine(req.m_Center, target,
                                    [&](const KLS_Map2D_CellCoord& tc) -> bool
                                    {
                                        if (tc == req.m_Center) return true;
                                        if (tc == target)       return true;
                                        if (blocks(*layer, tc, userData))
                                        {
                                            blocked = true;
                                            return false;
                                        }
                                        return true;
                                    });

                                if (blocked) continue;

                                const size_t idx = static_cast<size_t>(z) * m_CellCountX + x;
                                visScratch[idx] |= bit;
                                expScratch[idx] |= bit;
                            }
                        }
                    }
                    else
                    {
                        revealCircleTo(visScratch, expScratch,
                            m_CellCountX, m_CellCountZ,
                            units[i].m_Center, units[i].m_Radius,
                            units[i].m_Player);
                    }
                });

            // OR-reduce scratch into live buffers. Partitioned by slot so
            // each reduce task writes a disjoint range.
            const size_t chunk = (total + slots - 1) / slots;
            jobs->ParallelFor(0, slots, [this, chunk, total](size_t s)
                {
                    const size_t begin = std::min<size_t>(s * chunk, total);
                    const size_t end = std::min<size_t>(begin + chunk, total);
                    if (begin >= end) return;

                    const uint8_t* v = m_ThreadScratchVisible[s].data();
                    const uint8_t* e = m_ThreadScratchExplored[s].data();

                    uint8_t* liveV = m_Visible.data();
                    uint8_t* liveE = m_Explored.data();

                    for (size_t i = begin; i < end; ++i)
                    {
                        liveV[i] |= v[i];
                        liveE[i] |= e[i];
                    }
                });
        }

        bool KLS_VisibilityGrid::isVisible(const KLS_Map2D_CellCoord& c, uint8_t player) const noexcept
        {
            if (!isValidCell(c) || player >= m_PlayerCount) return false;
            return (m_Visible[static_cast<size_t>(getCellIndex(c))] & (1u << player)) != 0;
        }

        bool KLS_VisibilityGrid::isExplored(const KLS_Map2D_CellCoord& c, uint8_t player) const noexcept
        {
            if (!isValidCell(c) || player >= m_PlayerCount) return false;
            return (m_Explored[static_cast<size_t>(getCellIndex(c))] & (1u << player)) != 0;
        }

        uint8_t KLS_VisibilityGrid::getVisibleMask(const KLS_Map2D_CellCoord& c) const noexcept
        {
            if (!isValidCell(c)) return 0;
            return m_Visible[static_cast<size_t>(getCellIndex(c))];
        }

        uint8_t KLS_VisibilityGrid::getExploredMask(const KLS_Map2D_CellCoord& c) const noexcept
        {
            if (!isValidCell(c)) return 0;
            return m_Explored[static_cast<size_t>(getCellIndex(c))];
        }

        const uint8_t* KLS_VisibilityGrid::getVisibleBuffer()  const noexcept { return m_Visible.data(); }
        const uint8_t* KLS_VisibilityGrid::getExploredBuffer() const noexcept { return m_Explored.data(); }

    } // namespace core
} // namespace KLS