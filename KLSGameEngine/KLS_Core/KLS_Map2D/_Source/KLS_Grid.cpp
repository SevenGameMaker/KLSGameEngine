#include <KLS_Core/KLS_Map2D/_Include/KLS_Grid.h>

namespace KLS
{
    KLS_Grid::KLS_Grid(uint32_t grid_id, int64_t cell_width_units, int64_t cell_depth_units)
        : m_grid_id(grid_id), m_cell_width(cell_width_units), m_cell_depth(cell_depth_units)
    {
        // Validation per ADR-003
        if (m_cell_width <= 0) m_cell_width = COORD_SCALE; // Default to 1m
        if (m_cell_depth <= 0) m_cell_depth = COORD_SCALE; // Default to 1m
    }

    void KLS_Grid::WorldToCell(const KLS_WorldPos& pos, int32_t& out_cell_x, int32_t& out_cell_z) const
    {
        out_cell_x = static_cast<int32_t>(KLS_FloorDiv(pos.m_x, m_cell_width));
        out_cell_z = static_cast<int32_t>(KLS_FloorDiv(pos.m_z, m_cell_depth));
    }

    void KLS_Grid::CellToWorld(int32_t cell_x, int32_t cell_z, KLS_WorldPos& out_min, KLS_WorldPos& out_max) const
    {
        out_min.m_x = static_cast<int64_t>(cell_x) * m_cell_width;
        out_min.m_y = 0; // v1 flat vertical
        out_min.m_z = static_cast<int64_t>(cell_z) * m_cell_depth;

        out_max.m_x = out_min.m_x + m_cell_width;
        out_max.m_y = 0;
        out_max.m_z = out_min.m_z + m_cell_depth;
    }

    void KLS_Grid::CellCenter(int32_t cell_x, int32_t cell_z, KLS_WorldPos& out_center) const
    {
        out_center.m_x = static_cast<int64_t>(cell_x) * m_cell_width + (m_cell_width / 2);
        out_center.m_y = 0;
        out_center.m_z = static_cast<int64_t>(cell_z) * m_cell_depth + (m_cell_depth / 2);
    }
}