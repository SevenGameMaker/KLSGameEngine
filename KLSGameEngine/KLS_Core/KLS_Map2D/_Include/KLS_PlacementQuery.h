#pragma once
#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h>

namespace KLS
{
    // Why a building footprint cannot be placed at a location.
    enum class KLS_PlaceBlock : uint8_t
    {
        None = 0,               // footprint is placeable
        TerrainUnavailable,     // at least one footprint corner has no terrain
        TooSteep,               // height spread across the footprint exceeds the threshold
        Occupied,               // footprint overlaps a NavigationObstacle or Reservation
    };

    struct KLS_PlacementResult
    {
        KLS_PlaceBlock m_Block = KLS_PlaceBlock::None;
    };

    // Placement query — composes terrain sampling and occupancy into one answer:
    // "can a building footprint be placed here, and if not, why?"
    //
    // This is the generic "does a footprint fit on the terrain" rule; it does not
    // depend on any game definition. Consumers (the ghost, the debug overlay, the
    // actual placement code) all call TestFootprint so they can never disagree.
    //
    // Rule, checked in this order (first failure wins):
    //   1. Occupied   — occupancy IsOccupied(footprint, NavigationObstacle, check_reservations=true)
    //   2. TerrainUnavailable — any of the footprint's 4 corners has no terrain sample
    //   3. TooSteep   — max corner height - min corner height > the steepness threshold
    //   4. None       — placeable
    class KLS_PlacementQuery
    {
    public:
        // Height spread across the footprint (millimetres) above which the footprint is
        // considered too steep to build on. Default 1000 mm (1 m) — matches the earlier
        // ghost/overlay rule.
        static constexpr int32_t k_DefaultSteepThresholdMm = 1000;

        KLS_PlacementQuery(KLS_TerrainManager* terrain, KLS_OccupancyManager* occupancy)
            : m_TerrainMgr(terrain), m_OccupancyMgr(occupancy) {}

        // Test an arbitrary footprint AABB (world coordinate units).
        KLS_PlacementResult TestFootprint(const KLS::KLS_AABB& footprint,
            int32_t steep_threshold_mm = k_DefaultSteepThresholdMm) const;

        // Convenience: test a rectangular footprint centred on a world position.
        KLS_PlacementResult TestFootprintAt(const KLS::KLS_WorldPos& center,
            float half_x_m,
            float half_z_m,
            int32_t steep_threshold_mm = k_DefaultSteepThresholdMm) const;

    private:
        KLS_TerrainManager* m_TerrainMgr = nullptr;
        KLS_OccupancyManager* m_OccupancyMgr = nullptr;
    };
}