#pragma once

#include <glm/glm.hpp>

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>

#include <cstdint>
#include <cstddef>
#include <vector>

namespace KLS
{
    namespace core
    {
        class KLS_JobSystem;

        // ============================================================
        // Per-cell visibility for up to 8 players (uint8 bitmask).
        //
        //   m_Visible  : currently seen; cleared every tick.
        //   m_Explored : ever seen; monotonic, persists.
        //
        // revealBatch() is the only multi-threaded entry point. It is
        // race-free by construction: per-thread scratch buffers + a
        // single OR-reduce over disjoint ranges.
        //
        // Optional LoS mode: when revealBatchLoS() is used, cells
        // flagged as vision-blocking (predicate supplied by the game)
        // occlude further cells along the line. This is used for AoE4-
        // style stealth forests. The predicate is provided per call,
        // so the visibility grid stays domain-agnostic.
        // ============================================================
        class KLS_VisibilityGrid final
        {
        public:
            static constexpr uint32_t kMaxPlayers = 8;

            struct RevealRequest
            {
                KLS::core::KLS_Map2D_CellCoord m_Center;
                float                           m_Radius;
                uint8_t                         m_Player;
            };

            // Predicate: return true if the cell blocks line of sight.
            // Used only by revealBatchLoS. Non-LoS paths don't consult it.
            using BlockingPredicate = bool(*)(const KLS::core::KLS_Map2D_Layer&,
                const KLS::core::KLS_Map2D_CellCoord&,
                void* userData);

            KLS_VisibilityGrid();
            ~KLS_VisibilityGrid();

            KLS_VisibilityGrid(const KLS_VisibilityGrid&) = delete;
            KLS_VisibilityGrid& operator=(const KLS_VisibilityGrid&) = delete;
            KLS_VisibilityGrid(KLS_VisibilityGrid&&) noexcept = default;
            KLS_VisibilityGrid& operator=(KLS_VisibilityGrid&&) noexcept = default;

            bool create(const KLS_Map2D_Layer& layer, uint32_t playerCount);
            bool cleanup();

            bool isInitialized() const noexcept;

            uint32_t getCellCountX() const noexcept;
            uint32_t getCellCountZ() const noexcept;
            uint32_t getPlayerCount() const noexcept;

            // Clears only the current-visible mask. Explored is preserved.
            void clearVisible();

            // ---- Simple reveal (no LoS) ----
            void revealCircle(const KLS_Map2D_CellCoord& center,
                float radius,
                uint8_t player);

            void revealBatch(const RevealRequest* units,
                size_t count,
                KLS_JobSystem* jobs);

            // ---- LoS-aware reveal ----
            // Same as revealBatch, but each candidate cell is only revealed
            // if traceLine from source to cell encounters no blocking cell.
            // `layer` provides the traceLine primitive.
            //
            // Use for stealth forests: supply a predicate that returns true
            // for cells with the RTS "BlocksVision" flag.
            void revealBatchLoS(const KLS_Map2D_Layer& layer,
                const RevealRequest* units,
                size_t count,
                BlockingPredicate blocks,
                void* userData,
                KLS_JobSystem* jobs);

            // ---- Queries ----
            bool    isVisible(const KLS_Map2D_CellCoord& c, uint8_t player) const noexcept;
            bool    isExplored(const KLS_Map2D_CellCoord& c, uint8_t player) const noexcept;
            uint8_t getVisibleMask(const KLS_Map2D_CellCoord& c) const noexcept;
            uint8_t getExploredMask(const KLS_Map2D_CellCoord& c) const noexcept;

            const uint8_t* getVisibleBuffer()  const noexcept;
            const uint8_t* getExploredBuffer() const noexcept;

        private:
            uint32_t m_CellCountX = 0;
            uint32_t m_CellCountZ = 0;
            uint32_t m_PlayerCount = 0;

            std::vector<uint8_t> m_Visible;
            std::vector<uint8_t> m_Explored;

            // Per-thread scratch for both masks.
            mutable std::vector<std::vector<uint8_t>> m_ThreadScratchVisible;
            mutable std::vector<std::vector<uint8_t>> m_ThreadScratchExplored;
            mutable bool m_ScratchReady = false;

            uint64_t getCellIndex(const KLS_Map2D_CellCoord& c) const noexcept;
            bool     isValidCell(const KLS_Map2D_CellCoord& c) const noexcept;

            static void revealCircleTo(uint8_t* visibleBuf,
                uint8_t* exploredBuf,
                uint32_t cellCountX,
                uint32_t cellCountZ,
                const KLS_Map2D_CellCoord& center,
                float radius,
                uint8_t player) noexcept;

            void ensureScratchBuffers(uint32_t threadCount) const;

            // Shared implementation used by revealBatch and revealBatchLoS.
            // When `layer` is non-null and `blocks` is non-null, LoS is
            // applied per candidate cell.
            void revealBatchInternal(const KLS_Map2D_Layer* layer,
                const RevealRequest* units,
                size_t count,
                BlockingPredicate blocks,
                void* userData,
                KLS_JobSystem* jobs);
        };

    } // namespace core
} // namespace KLS