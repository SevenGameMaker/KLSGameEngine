#pragma once

#include <glm/glm.hpp>

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>

#include <cstdint>
#include <cstddef>
#include <vector>
#include <functional>

namespace KLS
{
    namespace core
    {
        class KLS_JobSystem;

        // ============================================================
        // Direction encoding for a flow field cell.
        //  0 = no direction (impassable, unreachable, or at the goal)
        //  1..8 = N, NE, E, SE, S, SW, W, NW
        // ============================================================
        enum class KLS_FlowField_Dir : uint8_t
        {
            None = 0,
            N = 1, NE = 2, E = 3, SE = 4,
            S = 5, SW = 6, W = 7, NW = 8,
        };

        // Inverse of the direction enum. Free function, cached lookup.
        inline glm::vec2 KLS_FlowField_DirToVec(KLS_FlowField_Dir d) noexcept
        {
            static constexpr glm::vec2 kTable[9] = {
                { 0.0f,  0.0f },
                { 0.0f, -1.0f },
                { 1.0f, -1.0f },
                { 1.0f,  0.0f },
                { 1.0f,  1.0f },
                { 0.0f,  1.0f },
                { -1.0f,  1.0f },
                { -1.0f,  0.0f },
                { -1.0f, -1.0f },
            };
            return kTable[static_cast<int>(d)];
        }

        // Per-cell data. 8 bytes, cache-friendly.
        struct KLS_FlowField_Cell final
        {
            uint32_t m_IntegratedCost = 0xFFFFFFFFu;
            uint8_t  m_Direction = 0;
            uint8_t  m_Reserved[3] = { 0, 0, 0 };
        };
        static_assert(sizeof(KLS_FlowField_Cell) == 8, "FlowField cell must be 8 bytes");

        // ============================================================
        // Traversal query — how the flow field asks the game layer
        // "can I enter this cell, and what does it cost?"
        //
        // Domain-agnostic by design: the flow field never inspects
        // m_UserFlags directly. The game supplies m_GetCost (and
        // optionally m_IsBlocked).
        // ============================================================
        struct KLS_FlowField_TraversalQuery
        {
            static constexpr uint8_t kBlockedCost = 255;

            // Required: cost of entering this cell. Return kBlockedCost
            // to mark impassable.
            std::function<uint8_t(const KLS_Map2D_CellCoord&)> m_GetCost;

            // Optional: extra blocking predicate (buildings, unit occupancy).
            // If set and returns true, the cell is blocked regardless of
            // m_GetCost. May be null.
            std::function<bool(const KLS_Map2D_CellCoord&)> m_IsBlocked;

            // Fast path: when true, the flow field calls layer.getCost(c)
            // directly instead of m_GetCost. Set by FromLayer(). m_IsBlocked
            // is still honored if set.
            bool m_UseLayerCostFastPath = true;

            // ---- Cost multipliers ----
            // Applied by the flow field when adding a step's cost to the
            // running total. Defaults approximate 10x orthogonal and 10*sqrt(2)
            // diagonal to keep everything in integer math.
            uint32_t m_OrthogonalMul = 10;
            uint32_t m_DiagonalMul = 14;

            // Convenience: cost comes directly from the layer's m_Cost field,
            // impassability is "cost == 255", no extra blocked predicate.
            static KLS_FlowField_TraversalQuery FromLayer();
        };

        // ============================================================
        // Shared Dijkstra scratch. Owned by the caller and reused
        // across rebuilds. Zero allocation in steady state.
        // ============================================================
        struct KLS_FlowFieldScratch final
        {
            static constexpr uint32_t kBucketCount = 3571;

            std::vector<uint32_t> m_BucketHeads;
            std::vector<uint32_t> m_BucketNext;

            void ensureCapacity(size_t cellCount)
            {
                if (m_BucketHeads.size() != kBucketCount)
                    m_BucketHeads.assign(kBucketCount, 0);
                if (m_BucketNext.size() < cellCount)
                    m_BucketNext.resize(cellCount, 0);
            }
        };

        // ============================================================
        // KLS_FlowField
        // ============================================================
        class KLS_FlowField final
        {
        public:
            KLS_FlowField();
            ~KLS_FlowField();

            KLS_FlowField(const KLS_FlowField&) = delete;
            KLS_FlowField& operator=(const KLS_FlowField&) = delete;
            KLS_FlowField(KLS_FlowField&&) noexcept = default;
            KLS_FlowField& operator=(KLS_FlowField&&) noexcept = default;

            bool create(const KLS_Map2D_Layer& layer);
            bool cleanup();

            bool isInitialized() const noexcept;

            uint32_t getCellCountX() const noexcept;
            uint32_t getCellCountZ() const noexcept;

            // ---- Goal management ----
            bool addGoal(const KLS_Map2D_CellCoord& c);
            void clearGoals();

            // Full rebuild from goals.
            bool rebuild(const KLS_Map2D_Layer& layer,
                const KLS_FlowField_TraversalQuery& query,
                KLS_FlowFieldScratch& scratch,
                KLS_JobSystem* jobs = nullptr);

            // Incremental rebuild over dirty rects.
            bool rebuildRegion(const KLS_Map2D_Layer& layer,
                const std::vector<KLS_Map2D_DirtyRect>& dirtyRects,
                const KLS_FlowField_TraversalQuery& query,
                KLS_FlowFieldScratch& scratch,
                KLS_JobSystem* jobs = nullptr);

            // ---- Queries ----
            KLS_FlowField_Dir getDirection(const KLS_Map2D_CellCoord& c) const noexcept;
            uint32_t          getIntegratedCost(const KLS_Map2D_CellCoord& c) const noexcept;

            const KLS_FlowField_Cell* getCell(const KLS_Map2D_CellCoord& c) const noexcept;
            const KLS_FlowField_Cell* getCells() const noexcept;

        private:
            struct GoalEntry { uint32_t m_X; uint32_t m_Z; };

            uint32_t m_CellCountX = 0;
            uint32_t m_CellCountZ = 0;

            std::vector<KLS_FlowField_Cell> m_Cells;
            std::vector<GoalEntry>          m_Goals;

            uint64_t getCellIndex(const KLS_Map2D_CellCoord& c) const noexcept;
            bool     isValidCell(const KLS_Map2D_CellCoord& c) const noexcept;

            void resetCosts();
            void computeDirections(const KLS_Map2D_Layer& layer,
                const KLS_FlowField_TraversalQuery& query,
                KLS_JobSystem* jobs);
            void dijkstraRegion(const KLS_Map2D_Layer& layer,
                uint32_t minX, uint32_t minZ,
                uint32_t maxX, uint32_t maxZ,
                const KLS_FlowField_TraversalQuery& query,
                KLS_FlowFieldScratch& scratch);
        };

    } // namespace core
} // namespace KLS