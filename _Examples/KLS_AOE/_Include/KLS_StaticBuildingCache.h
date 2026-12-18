#pragma once

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D_Layer.h>

#include <cstdint>
#include <unordered_set>
#include <vector>

namespace KLS
{
    namespace core
    {
        // ============================================================
        // KLS_StaticBuildingCache
        //
        // Dense per-cell map of building slot → cell. Buildings are
        // static: placed once, removed once, never moved.
        //
        // Invariants:
        //  - Every cell of a building's footprint contains its slot.
        //  - A cell can have at most one building slot.
        // ============================================================
        class KLS_StaticBuildingCache final
        {
        public:
            void Create(uint32_t cellCountX, uint32_t cellCountZ);
            void Cleanup();
            bool IsInitialized() const noexcept;

            void AddBuilding(uint32_t slot,
                const KLS_Map2D_CellCoord& origin,
                uint8_t sizeX, uint8_t sizeZ);

            void RemoveBuilding(uint32_t slot,
                const KLS_Map2D_CellCoord& origin,
                uint8_t sizeX, uint8_t sizeZ);

            uint32_t GetBuildingAt(const KLS_Map2D_CellCoord& c) const noexcept;

            void GetBuildingsInRect(const KLS_Map2D_CellCoord& min,
                const KLS_Map2D_CellCoord& max,
                std::vector<uint32_t>& out) const;

        private:
            uint32_t CellIndex(const KLS_Map2D_CellCoord& c) const noexcept;
            bool     IsValidCell(const KLS_Map2D_CellCoord& c) const noexcept;

            uint32_t m_CellCountX = 0;
            uint32_t m_CellCountZ = 0;
            std::vector<uint32_t> m_Cells;
        };

    } // namespace core
} // namespace KLS