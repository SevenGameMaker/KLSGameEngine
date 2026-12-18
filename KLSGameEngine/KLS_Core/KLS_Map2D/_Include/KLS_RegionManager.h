#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Region.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>

#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_JobSystem.h>

#include <unordered_set>
#include <vector>
#include <mutex>

namespace KLS
{
    class KLS_RegionManager
    {
    public:
        KLS_RegionManager();
        ~KLS_RegionManager();

        void Initialize(
            KLS::core::KLS_Application* app,
            KLS_RegionDirectory* region_dir,
            KLS_TerrainManager* terrain_mgr,
            KLS_ModificationManager* mod_mgr,
            uint64_t world_seed);

        // Update the center of focus (e.g., camera position)
        void SetFocusPosition(const KLS_WorldPos& focus_pos);

        // Process load/unload requests based on the current focus
        void Update();

        // Get the count of currently resident regions
        size_t GetResidentRegionCount() const;

    private:
        KLS::core::KLS_Application* m_app;
        KLS_RegionDirectory* m_region_dir;
        KLS_TerrainManager* m_terrain_mgr;
        KLS_ModificationManager* m_mod_mgr;
        uint64_t m_world_seed;

        mutable std::mutex m_mutex;
        KLS_WorldPos m_focus_pos;
        KLS_RegionCoord m_current_focus_region;

        // The set of regions we want to be resident
        std::unordered_set<KLS_RegionCoord> m_desired_regions;

        // Track which regions are currently generating to avoid duplicate jobs
        std::unordered_set<KLS_RegionCoord> m_in_flight_regions;

        int32_t m_view_radius_regions = 2; // 5x5 grid of regions

        void RequestRegionGeneration(const KLS_RegionCoord& coord);
        void EvictRegion(const KLS_RegionCoord& coord);
    };
}