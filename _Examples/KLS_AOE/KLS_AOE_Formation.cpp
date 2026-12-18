#include "KLS_AOE_Formation.h"

namespace KLS::core
{
    std::vector<KLS::KLS_WorldPos> KLS_Formation::GenerateGridFormation(
        const KLS::KLS_WorldPos& center,
        size_t unit_count,
        float spacing_meters)
    {
        std::vector<KLS::KLS_WorldPos> positions;
        if (unit_count == 0) return positions;

        // Calculate grid dimensions (e.g., 5 units -> 3x2 grid)
        int32_t cols = static_cast<int32_t>(std::ceil(std::sqrt(unit_count)));
        int32_t rows = static_cast<int32_t>(std::ceil(static_cast<float>(unit_count) / cols));

        int64_t spacing_units = static_cast<int64_t>(spacing_meters * KLS::COORD_SCALE);

        // Calculate starting offset so the grid is centered on the target
        int64_t start_x = center.m_x - ((cols - 1) * spacing_units) / 2;
        int64_t start_z = center.m_z - ((rows - 1) * spacing_units) / 2;

        for (size_t i = 0; i < unit_count; ++i)
        {
            int32_t row = static_cast<int32_t>(i) / cols;
            int32_t col = static_cast<int32_t>(i) % cols;

            KLS::KLS_WorldPos p;
            p.m_x = start_x + (col * spacing_units);
            p.m_y = center.m_y;
            p.m_z = start_z + (row * spacing_units);

            positions.push_back(p);
        }

        return positions;
    }
}