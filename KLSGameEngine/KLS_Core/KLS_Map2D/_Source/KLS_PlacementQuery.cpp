#include <KLS_Core/KLS_Map2D/_Include/KLS_PlacementQuery.h>
#include <algorithm>

namespace KLS
{
    KLS_PlacementResult KLS_PlacementQuery::TestFootprint(const KLS::KLS_AABB& footprint,
        int32_t steep_threshold_mm) const
    {
        KLS_PlacementResult result;

        // 1) Occupied — a building/resource reservation overlaps the footprint.
        if (m_OccupancyMgr)
        {
            if (m_OccupancyMgr->IsOccupied(footprint, KLS_OccupancyCategory::NavigationObstacle, true))
            {
                result.m_Block = KLS_PlaceBlock::Occupied;
                return result;
            }
        }

        // 2) Terrain at the 4 footprint corners.
        if (!m_TerrainMgr)
        {
            result.m_Block = KLS_PlaceBlock::TerrainUnavailable;
            return result;
        }

        const KLS::KLS_WorldPos corners[4] = {
            footprint.m_min,
            KLS::KLS_WorldPos(footprint.m_max.m_x, 0, footprint.m_min.m_z),
            footprint.m_max,
            KLS::KLS_WorldPos(footprint.m_min.m_x, 0, footprint.m_max.m_z)
        };

        int32_t min_h = INT32_MAX;
        int32_t max_h = INT32_MIN;
        for (int c = 0; c < 4; ++c)
        {
            int32_t h = 0;
            if (m_TerrainMgr->GetElevation(corners[c], h) == KLS_TerrainQueryStatus::Available)
            {
                min_h = std::min(min_h, h);
                max_h = std::max(max_h, h);
            }
            else
            {
                result.m_Block = KLS_PlaceBlock::TerrainUnavailable;
                return result;
            }
        }

        // 3) Too steep — height spread across the footprint exceeds the threshold.
        if (max_h - min_h > steep_threshold_mm)
        {
            result.m_Block = KLS_PlaceBlock::TooSteep;
            return result;
        }

        // 4) Placeable.
        result.m_Block = KLS_PlaceBlock::None;
        return result;
    }

    KLS_PlacementResult KLS_PlacementQuery::TestFootprintAt(const KLS::KLS_WorldPos& center,
        float half_x_m,
        float half_z_m,
        int32_t steep_threshold_mm) const
    {
        const int64_t half_x = static_cast<int64_t>(half_x_m * COORD_SCALE);
        const int64_t half_z = static_cast<int64_t>(half_z_m * COORD_SCALE);

        KLS::KLS_AABB footprint;
        footprint.m_min = KLS::KLS_WorldPos(center.m_x - half_x, 0, center.m_z - half_z);
        footprint.m_max = KLS::KLS_WorldPos(center.m_x + half_x, 0, center.m_z + half_z);

        return TestFootprint(footprint, steep_threshold_mm);
    }
}