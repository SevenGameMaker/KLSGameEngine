#pragma once

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D_Layer.h>

#include <cstdint>
#include <vector>

namespace KLS
{
    namespace core
    {
        template<typename TExtra>
        class KLS_Simulation;

        // ============================================================
        // KLS_CellCacheEntry
        //
        // kEmptySlot (0xFFFFFFFF) is the sentinel. Slot indices are
        // dense and start at 0, so 0 is a valid slot index and CANNOT
        // be used as "empty."
        // ============================================================
        struct KLS_CellCacheEntry
        {
            static constexpr uint32_t kEmptySlot = 0xFFFFFFFFu;
            static constexpr uint32_t kMaxOccupants = 8;

            uint32_t m_Occupants[kMaxOccupants]{
                kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot,
                kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot
            };
            uint32_t m_ReservedBy = kEmptySlot;
            uint32_t m_ProposedWinner = kEmptySlot;
            uint32_t m_ProposedFrame = 0;
        };

        class KLS_UnitOccupancyCache final
        {
        public:
            static constexpr uint32_t kMaxOccupantsPerCell = KLS_CellCacheEntry::kMaxOccupants;
            static constexpr uint32_t kEmptySlot = KLS_CellCacheEntry::kEmptySlot;

            void Create(uint32_t cellCountX, uint32_t cellCountZ);
            void Cleanup();
            bool IsInitialized() const noexcept;

            uint32_t GetCellCountX() const noexcept { return m_CellCountX; }
            uint32_t GetCellCountZ() const noexcept { return m_CellCountZ; }

            void ClearAll();

            void OnSpawn(uint32_t slot, const KLS_Map2D_CellCoord& cell);
            void OnDestroy(uint32_t slot, const KLS_Map2D_CellCoord& cell);
            void OnCellChange(uint32_t slot,
                const KLS_Map2D_CellCoord& oldCell,
                const KLS_Map2D_CellCoord& newCell);

            // nullptr = clear old reservation. Non-null = set new reservation.
            void OnReservationChange(uint32_t slot,
                const KLS_Map2D_CellCoord& oldCell,
                const KLS_Map2D_CellCoord* newCell);

            template<typename TExtra>
            void RebuildFromSimulation(const KLS_Simulation<TExtra>& sim);

            bool IsCellOccupiedByOther(const KLS_Map2D_CellCoord& cell,
                uint32_t selfSlot) const;
            bool IsCellReservedByOther(const KLS_Map2D_CellCoord& cell,
                uint32_t selfSlot) const;
            void GetUnitsInCell(const KLS_Map2D_CellCoord& cell,
                std::vector<uint32_t>& out) const;
            void GetUnitsInRect(const KLS_Map2D_CellCoord& min,
                const KLS_Map2D_CellCoord& max,
                std::vector<uint32_t>& out) const;

            const KLS_CellCacheEntry& GetEntry(const KLS_Map2D_CellCoord& cell) const;

            void BeginResolveFrame(uint32_t frameIndex);
            void MarkProposal(const KLS_Map2D_CellCoord& cell, uint32_t slot);
            bool IsProposalWinner(const KLS_Map2D_CellCoord& cell,
                uint32_t slot) const;

        private:
            uint32_t CellIndex(const KLS_Map2D_CellCoord& c) const noexcept;
            bool     IsValidCell(const KLS_Map2D_CellCoord& c) const noexcept;

            uint32_t m_CellCountX = 0;
            uint32_t m_CellCountZ = 0;
            uint32_t m_FrameCounter = 0;
            std::vector<KLS_CellCacheEntry> m_Cells;
        };

    } // namespace core
} // namespace KLS