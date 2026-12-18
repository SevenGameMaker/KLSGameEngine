#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>

namespace KLS
{
    // Moved here from SpatialIndex.h so Occupancy and SpatialIndex can share it
    struct KLS_GridCell
    {
        int32_t m_x;
        int32_t m_z;

        bool operator==(const KLS_GridCell& other) const { return m_x == other.m_x && m_z == other.m_z; }
    };

    class KLS_Grid
    {
    public:
        KLS_Grid(uint32_t grid_id, int64_t cell_width_units, int64_t cell_depth_units);
        ~KLS_Grid() = default;

        void WorldToCell(const KLS_WorldPos& pos, int32_t& out_cell_x, int32_t& out_cell_z) const;
        void CellToWorld(int32_t cell_x, int32_t cell_z, KLS_WorldPos& out_min, KLS_WorldPos& out_max) const;
        void CellCenter(int32_t cell_x, int32_t cell_z, KLS_WorldPos& out_center) const;

        uint32_t GetGridId() const { return m_grid_id; }
        int64_t GetCellWidth() const { return m_cell_width; }
        int64_t GetCellDepth() const { return m_cell_depth; }

    private:
        uint32_t m_grid_id;
        int64_t m_cell_width;
        int64_t m_cell_depth;
    };
}