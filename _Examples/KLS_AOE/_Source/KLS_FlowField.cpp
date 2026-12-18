#include <KLS_Core/KLS_Map2D/_Include/KLS_FlowField.h>

#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/_Include/_KLS_Defines.h>

#include <algorithm>
#include <cstring>
#include <limits>

namespace KLS
{
    namespace core
    {
        namespace
        {
            constexpr uint32_t kUnreachableCost = std::numeric_limits<uint32_t>::max();

            constexpr int8_t kDirDX[9] = { 0,  0,  1,  1,  1,  0, -1, -1, -1 };
            constexpr int8_t kDirDZ[9] = { 0, -1, -1,  0,  1,  1,  1,  0, -1 };

            inline uint8_t queryCost(const KLS_Map2D_Layer& layer,
                const KLS_FlowField_TraversalQuery& q,
                const KLS_Map2D_CellCoord& c)
            {
                if (q.m_UseLayerCostFastPath)
                    return layer.getCost(c);

                if (q.m_GetCost)
                    return q.m_GetCost(c);

                return KLS_FlowField_TraversalQuery::kBlockedCost;
            }

            inline bool queryBlocked(const KLS_FlowField_TraversalQuery& q,
                const KLS_Map2D_CellCoord& c)
            {
                return q.m_IsBlocked && q.m_IsBlocked(c);
            }
        }

        // ============================================================
        // Traversal query factory
        // ============================================================

        KLS_FlowField_TraversalQuery KLS_FlowField_TraversalQuery::FromLayer()
        {
            KLS_FlowField_TraversalQuery q;
            q.m_UseLayerCostFastPath = true;
            return q;
        }

        // ============================================================
        // KLS_FlowField
        // ============================================================

        KLS_FlowField::KLS_FlowField() = default;
        KLS_FlowField::~KLS_FlowField() { cleanup(); }

        bool KLS_FlowField::create(const KLS_Map2D_Layer& layer)
        {
            cleanup();

            if (!layer.isInitialized()) return KLS_FAILURE;

            const auto& info = layer.getInfo();
            if (info.m_CellCountX == 0 || info.m_CellCountZ == 0) return KLS_FAILURE;

            m_CellCountX = info.m_CellCountX;
            m_CellCountZ = info.m_CellCountZ;

            const size_t total = static_cast<size_t>(m_CellCountX) * m_CellCountZ;
            try
            {
                m_Cells.assign(total, KLS_FlowField_Cell{});
                m_Goals.reserve(64);
            }
            catch (...)
            {
                cleanup();
                return KLS_FAILURE;
            }
            return KLS_SUCCESS;
        }

        bool KLS_FlowField::cleanup()
        {
            m_Cells.clear();
            m_Goals.clear();
            m_CellCountX = 0;
            m_CellCountZ = 0;
            return KLS_SUCCESS;
        }

        bool KLS_FlowField::isInitialized() const noexcept { return !m_Cells.empty(); }
        uint32_t KLS_FlowField::getCellCountX() const noexcept { return m_CellCountX; }
        uint32_t KLS_FlowField::getCellCountZ() const noexcept { return m_CellCountZ; }

        uint64_t KLS_FlowField::getCellIndex(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return static_cast<uint64_t>(c.m_Z) * m_CellCountX + c.m_X;
        }

        bool KLS_FlowField::isValidCell(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return c.m_X < m_CellCountX && c.m_Z < m_CellCountZ;
        }

        bool KLS_FlowField::addGoal(const KLS_Map2D_CellCoord& c)
        {
            if (!isValidCell(c)) return KLS_FAILURE;
            for (const auto& g : m_Goals)
                if (g.m_X == c.m_X && g.m_Z == c.m_Z) return KLS_SUCCESS;
            m_Goals.push_back({ c.m_X, c.m_Z });
            return KLS_SUCCESS;
        }

        void KLS_FlowField::clearGoals() { m_Goals.clear(); }

        void KLS_FlowField::resetCosts()
        {
            for (auto& cell : m_Cells)
            {
                cell.m_IntegratedCost = kUnreachableCost;
                cell.m_Direction = 0;
            }
        }

        void KLS_FlowField::dijkstraRegion(const KLS_Map2D_Layer& layer,
            uint32_t minX, uint32_t minZ,
            uint32_t maxX, uint32_t maxZ,
            const KLS_FlowField_TraversalQuery& query,
            KLS_FlowFieldScratch& scratch)
        {
            // Reset the region's cost + direction.
            for (uint32_t z = minZ; z < maxZ; ++z)
            {
                for (uint32_t x = minX; x < maxX; ++x)
                {
                    auto& cell = m_Cells[static_cast<size_t>(z) * m_CellCountX + x];
                    cell.m_IntegratedCost = kUnreachableCost;
                    cell.m_Direction = 0;
                }
            }

            if (m_Goals.empty()) return;

            scratch.ensureCapacity(m_Cells.size());

            const uint32_t kBucketCount = KLS_FlowFieldScratch::kBucketCount;
            std::fill(scratch.m_BucketHeads.begin(),
                scratch.m_BucketHeads.begin() + kBucketCount, 0);

            // Seed goals inside the region.
            for (const auto& g : m_Goals)
            {
                if (g.m_X < minX || g.m_X >= maxX ||
                    g.m_Z < minZ || g.m_Z >= maxZ)
                    continue;

                const uint64_t idx = static_cast<uint64_t>(g.m_Z) * m_CellCountX + g.m_X;
                auto& cell = m_Cells[static_cast<size_t>(idx)];
                cell.m_IntegratedCost = 0;
                cell.m_Direction = 0;

                scratch.m_BucketNext[idx] = scratch.m_BucketHeads[0];
                scratch.m_BucketHeads[0] = static_cast<uint32_t>(idx + 1);
            }

            // Drain buckets in ascending order.
            for (uint32_t bucket = 0; bucket < kBucketCount; ++bucket)
            {
                while (scratch.m_BucketHeads[bucket] != 0)
                {
                    const uint32_t nodeOneBased = scratch.m_BucketHeads[bucket];
                    scratch.m_BucketHeads[bucket] = scratch.m_BucketNext[nodeOneBased - 1];

                    const uint32_t idx = nodeOneBased - 1;
                    const auto& cell = m_Cells[idx];

                    // Stale entry: skip if already relaxed past this bucket.
                    if (cell.m_IntegratedCost != bucket) continue;

                    const uint32_t x = idx % m_CellCountX;
                    const uint32_t z = idx / m_CellCountX;

                    for (int d = 1; d <= 8; ++d)
                    {
                        const int32_t nx = static_cast<int32_t>(x) + kDirDX[d];
                        const int32_t nz = static_cast<int32_t>(z) + kDirDZ[d];

                        if (nx < static_cast<int32_t>(minX) || nx >= static_cast<int32_t>(maxX) ||
                            nz < static_cast<int32_t>(minZ) || nz >= static_cast<int32_t>(maxZ))
                            continue;

                        KLS_Map2D_CellCoord nc;
                        nc.m_X = static_cast<uint32_t>(nx);
                        nc.m_Z = static_cast<uint32_t>(nz);

                        const uint8_t rawCost = queryCost(layer, query, nc);
                        if (rawCost >= KLS_FlowField_TraversalQuery::kBlockedCost) continue;
                        if (queryBlocked(query, nc)) continue;

                        const uint32_t mul = (d & 1) ? query.m_OrthogonalMul : query.m_DiagonalMul;
                        const uint32_t stepCost = mul * static_cast<uint32_t>(rawCost);
                        const uint32_t newCost = bucket + stepCost;

                        if (newCost >= kBucketCount) continue;

                        const uint64_t nidx = static_cast<uint64_t>(nz) * m_CellCountX + nx;
                        auto& ncell = m_Cells[static_cast<size_t>(nidx)];
                        if (newCost < ncell.m_IntegratedCost)
                        {
                            ncell.m_IntegratedCost = newCost;
                            scratch.m_BucketNext[nidx] = scratch.m_BucketHeads[newCost];
                            scratch.m_BucketHeads[newCost] = static_cast<uint32_t>(nidx + 1);
                        }
                    }
                }
            }
        }

        void KLS_FlowField::computeDirections(const KLS_Map2D_Layer& layer,
            const KLS_FlowField_TraversalQuery& query,
            KLS_JobSystem* jobs)
        {
            const uint32_t W = m_CellCountX;
            const uint32_t H = m_CellCountZ;

            auto work = [this, &layer, &query, W, H](uint32_t z)
                {
                    for (uint32_t x = 0; x < W; ++x)
                    {
                        auto& cell = m_Cells[static_cast<size_t>(z) * W + x];

                        if (cell.m_IntegratedCost == kUnreachableCost || cell.m_IntegratedCost == 0)
                        {
                            cell.m_Direction = 0;
                            continue;
                        }

                        uint32_t bestCost = cell.m_IntegratedCost;
                        uint8_t  bestDir = 0;

                        for (int d = 1; d <= 8; ++d)
                        {
                            const int32_t nx = static_cast<int32_t>(x) + kDirDX[d];
                            const int32_t nz = static_cast<int32_t>(z) + kDirDZ[d];
                            if (nx < 0 || nz < 0 ||
                                nx >= static_cast<int32_t>(W) ||
                                nz >= static_cast<int32_t>(H))
                                continue;

                            KLS_Map2D_CellCoord nc;
                            nc.m_X = static_cast<uint32_t>(nx);
                            nc.m_Z = static_cast<uint32_t>(nz);

                            const uint8_t rawCost = queryCost(layer, query, nc);
                            if (rawCost >= KLS_FlowField_TraversalQuery::kBlockedCost) continue;
                            if (queryBlocked(query, nc)) continue;

                            const auto& ncell = m_Cells[static_cast<size_t>(nz) * W + nx];
                            if (ncell.m_IntegratedCost < bestCost)
                            {
                                bestCost = ncell.m_IntegratedCost;
                                bestDir = static_cast<uint8_t>(d);
                            }
                        }
                        cell.m_Direction = bestDir;
                    }
                };

            if (jobs)
            {
                jobs->ParallelFor(0, H, [&](size_t z) { work(static_cast<uint32_t>(z)); });
            }
            else
            {
                for (uint32_t z = 0; z < H; ++z) work(z);
            }
        }

        bool KLS_FlowField::rebuild(const KLS_Map2D_Layer& layer,
            const KLS_FlowField_TraversalQuery& query,
            KLS_FlowFieldScratch& scratch,
            KLS_JobSystem* jobs)
        {
            if (!isInitialized() || !layer.isInitialized()) return KLS_FAILURE;

            resetCosts();
            dijkstraRegion(layer, 0, 0, m_CellCountX, m_CellCountZ, query, scratch);
            computeDirections(layer, query, jobs);
            return KLS_SUCCESS;
        }

        bool KLS_FlowField::rebuildRegion(const KLS_Map2D_Layer& layer,
            const std::vector<KLS_Map2D_DirtyRect>& dirtyRects,
            const KLS_FlowField_TraversalQuery& query,
            KLS_FlowFieldScratch& scratch,
            KLS_JobSystem* jobs)
        {
            if (!isInitialized() || !layer.isInitialized()) return KLS_FAILURE;
            if (dirtyRects.empty()) return KLS_SUCCESS;

            for (const auto& r : dirtyRects)
                dijkstraRegion(layer, r.m_MinX, r.m_MinZ, r.m_MaxX, r.m_MaxZ, query, scratch);

            computeDirections(layer, query, jobs);
            return KLS_SUCCESS;
        }

        KLS_FlowField_Dir KLS_FlowField::getDirection(const KLS_Map2D_CellCoord& c) const noexcept
        {
            if (!isValidCell(c)) return KLS_FlowField_Dir::None;
            return static_cast<KLS_FlowField_Dir>(
                m_Cells[static_cast<size_t>(getCellIndex(c))].m_Direction);
        }

        uint32_t KLS_FlowField::getIntegratedCost(const KLS_Map2D_CellCoord& c) const noexcept
        {
            if (!isValidCell(c)) return kUnreachableCost;
            return m_Cells[static_cast<size_t>(getCellIndex(c))].m_IntegratedCost;
        }

        const KLS_FlowField_Cell* KLS_FlowField::getCell(const KLS_Map2D_CellCoord& c) const noexcept
        {
            if (!isValidCell(c)) return nullptr;
            return &m_Cells[static_cast<size_t>(getCellIndex(c))];
        }

        const KLS_FlowField_Cell* KLS_FlowField::getCells() const noexcept { return m_Cells.data(); }

    } // namespace core
} // namespace KLS