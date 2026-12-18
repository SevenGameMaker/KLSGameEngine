#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_RegionManager.h>
#include <algorithm>
#include <cmath>

namespace KLS
{
    KLS_RegionManager::KLS_RegionManager()
        : m_app(nullptr), m_region_dir(nullptr), m_terrain_mgr(nullptr), m_mod_mgr(nullptr), m_world_seed(0)
    {}

    KLS_RegionManager::~KLS_RegionManager() {}

    void KLS_RegionManager::Initialize(
        KLS::core::KLS_Application* app,
        KLS_RegionDirectory* region_dir,
        KLS_TerrainManager* terrain_mgr,
        KLS_ModificationManager* mod_mgr,
        uint64_t world_seed)
    {
        m_app = app;
        m_region_dir = region_dir;
        m_terrain_mgr = terrain_mgr;
        m_mod_mgr = mod_mgr;
        m_world_seed = world_seed;

        m_current_focus_region = KLS_RegionCoord(INT32_MAX, INT32_MAX);
    }

    void KLS_RegionManager::SetFocusPosition(const KLS_WorldPos& focus_pos)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_focus_pos = focus_pos;
    }

    size_t KLS_RegionManager::GetResidentRegionCount() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_desired_regions.size();
    }

    void KLS_RegionManager::Update()
    {
        KLS_RegionCoord new_focus_region;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            new_focus_region = KLS_WorldPosToRegion(m_focus_pos);
        }

        if (new_focus_region == m_current_focus_region)
        {
            return;
        }

        m_current_focus_region = new_focus_region;

        std::unordered_set<KLS_RegionCoord> new_desired;
        for (int32_t dz = -m_view_radius_regions; dz <= m_view_radius_regions; ++dz)
        {
            for (int32_t dx = -m_view_radius_regions; dx <= m_view_radius_regions; ++dx)
            {
                new_desired.insert(KLS_RegionCoord(new_focus_region.m_x + dx, new_focus_region.m_z + dz));
            }
        }

        std::lock_guard<std::mutex> lock(m_mutex);

        for (const auto& reg : new_desired)
        {
            if (m_desired_regions.find(reg) == m_desired_regions.end())
            {
                RequestRegionGeneration(reg);
            }
        }

        std::vector<KLS_RegionCoord> to_evict;
        for (const auto& reg : m_desired_regions)
        {
            if (new_desired.find(reg) == new_desired.end())
            {
                to_evict.push_back(reg);
            }
        }

        for (const auto& reg : to_evict)
        {
            EvictRegion(reg);
        }

        m_desired_regions = new_desired;
    }

    void KLS_RegionManager::RequestRegionGeneration(const KLS_RegionCoord& coord)
    {
        if (m_in_flight_regions.find(coord) != m_in_flight_regions.end())
            return;

        KLS_RegionRecord* record = m_region_dir->FindOrCreate(coord);
        if (record->m_state == KLS_RegionState::Resident)
            return;

        m_region_dir->SetState(coord, record->m_state, KLS_RegionState::Generating);
        m_in_flight_regions.insert(coord);

        // Integrate with JobSystem if available
        auto* jobSystem = m_app ? m_app->getJobSystem() : nullptr;
        if (jobSystem)
        {
            // Dispatch to worker thread using the actual KLS_JobSystem API
            jobSystem->SubmitDetached([this, coord]() {
                int32_t region_tx = coord.m_x * (REGION_SIZE_METERS / TERRAIN_TILE_SIZE_METERS);
                int32_t region_tz = coord.m_z * (REGION_SIZE_METERS / TERRAIN_TILE_SIZE_METERS);

                for (int32_t tz = 0; tz < 2; ++tz)
                {
                    for (int32_t tx = 0; tx < 2; ++tx)
                    {
                        KLS_TerrainTileCoord t_coord(region_tx + tx, region_tz + tz);
                        // Terrain manager uses a mutex around m_tiles, so it is thread-safe.
                        m_terrain_mgr->GetOrGenerateTile(t_coord, m_world_seed);
                    }
                }

                // Transition to resident and clear in-flight
                m_region_dir->SetState(coord, KLS_RegionState::Generating, KLS_RegionState::Resident);

                std::lock_guard<std::mutex> lock(m_mutex);
                m_in_flight_regions.erase(coord);
                });
        }
        else
        {
            // Fallback to synchronous (e.g., in a unit test without a JobSystem)
            int32_t region_tx = coord.m_x * (REGION_SIZE_METERS / TERRAIN_TILE_SIZE_METERS);
            int32_t region_tz = coord.m_z * (REGION_SIZE_METERS / TERRAIN_TILE_SIZE_METERS);

            for (int32_t tz = 0; tz < 2; ++tz)
            {
                for (int32_t tx = 0; tx < 2; ++tx)
                {
                    KLS_TerrainTileCoord t_coord(region_tx + tx, region_tz + tz);
                    m_terrain_mgr->GetOrGenerateTile(t_coord, m_world_seed);
                }
            }

            m_region_dir->SetState(coord, KLS_RegionState::Generating, KLS_RegionState::Resident);
            m_in_flight_regions.erase(coord);
        }
    }

    void KLS_RegionManager::EvictRegion(const KLS_RegionCoord& coord)
    {
        KLS_RegionRecord* record = m_region_dir->Find(coord);
        if (record && record->m_state == KLS_RegionState::Resident)
        {
            m_region_dir->SetState(coord, KLS_RegionState::Resident, KLS_RegionState::Unloaded);
        }
    }
}