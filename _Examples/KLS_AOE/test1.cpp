#include "tests.h"

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Grid.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Region.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_SpatialIndex.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Persistence.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>

#include <filesystem>

namespace KLS_AOE_Test
{
    static KLS::KLS_RegionDirectory* g_region_dir = nullptr;
    static KLS::KLS_TerrainManager* g_terrain_mgr = nullptr;
    static KLS::KLS_DynamicSpatialIndex* g_spatial_index = nullptr;
    static KLS::KLS_OccupancyManager* g_occupancy_mgr = nullptr;
    static KLS::KLS_NavigationManager* g_nav_mgr = nullptr;
    static KLS::KLS_PersistenceManager* g_persistence_mgr = nullptr;
    static KLS::KLS_ModificationManager* g_mod_mgr = nullptr;

    static std::vector<KLS::core::KLS_Entity> g_path_entities;

    void RunTest1(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Starting KLS_AOE Foundation Test 1 ---");

        KLS::KLS_WorldDefinition world_def;
        world_def.m_world_seed = 12345;

        KLS::KLS_Grid dynamic_grid(1, KLS::DYNAMIC_GRID_CELL_SIZE_UNITS, KLS::DYNAMIC_GRID_CELL_SIZE_UNITS);
        KLS::KLS_Grid nav_grid(2, KLS::NAV_GRID_CELL_SIZE_UNITS, KLS::NAV_GRID_CELL_SIZE_UNITS);
        KLS::KLS_Grid occupancy_grid(3, 1 * KLS::COORD_SCALE, 1 * KLS::COORD_SCALE);

        g_mod_mgr = new KLS::KLS_ModificationManager();
        g_region_dir = new KLS::KLS_RegionDirectory();
        g_terrain_mgr = new KLS::KLS_TerrainManager();
        KLS::KLS_DynamicSpatialIndex* g_spatial_index = new KLS::KLS_DynamicSpatialIndex(dynamic_grid, 250, 250, -125, -125);
        g_occupancy_mgr = new KLS::KLS_OccupancyManager(occupancy_grid);
        g_nav_mgr = new KLS::KLS_NavigationManager();
        g_persistence_mgr = new KLS::KLS_PersistenceManager();

        g_terrain_mgr->Initialize(g_mod_mgr);

        KLS::core::KLS_Application* app = level ? level->getApplication() : nullptr;
        g_nav_mgr->Initialize(app, g_terrain_mgr, g_mod_mgr);

        KLS::KLS_WorldPos pos_a(100 * KLS::COORD_SCALE, 0, 100 * KLS::COORD_SCALE);
        KLS::KLS_RegionCoord reg_a = KLS::KLS_WorldPosToRegion(pos_a);

        KLS::KLS_RegionRecord* record = g_region_dir->FindOrCreate(reg_a);
        g_region_dir->SetState(reg_a, KLS::KLS_RegionState::Unloaded, KLS::KLS_RegionState::Resident);
        KLS_INFO("Region created and set to Resident");

        int32_t cx, cz;
        dynamic_grid.WorldToCell(pos_a, cx, cz);
        KLS_INFO("Grid Mapping: WorldPos(100, 100) mapped to Cell({0}, {1}) using 4m grid", cx, cz);

        // Generate terrain tiles covering the entire path bounding box.
        for (int tx = 0; tx <= 3; ++tx)
        {
            for (int tz = 0; tz <= 3; ++tz)
            {
                KLS::KLS_TerrainTileCoord tile_coord(tx, tz);
                g_terrain_mgr->GetOrGenerateTile(tile_coord, world_def.m_world_seed);
            }
        }

        int32_t elevation;
        KLS::KLS_TerrainQueryStatus t_status = g_terrain_mgr->GetElevation(pos_a, elevation);
        if (t_status == KLS::KLS_TerrainQueryStatus::Available)
        {
            KLS_INFO("Original Terrain Elevation at (100, 100): {0} mm", elevation);
        }

        KLS::KLS_EntityHandle unit_1(1, 1);
        KLS::KLS_AABB unit_1_bounds(
            KLS::KLS_WorldPos(98 * KLS::COORD_SCALE, 0, 98 * KLS::COORD_SCALE),
            KLS::KLS_WorldPos(102 * KLS::COORD_SCALE, 2000000, 102 * KLS::COORD_SCALE)
        );
        g_spatial_index->Insert(unit_1, unit_1_bounds);

        std::vector<KLS::KLS_EntityHandle> query_results;
        KLS::KLS_AABB query_bounds(
            KLS::KLS_WorldPos(90 * KLS::COORD_SCALE, 0, 90 * KLS::COORD_SCALE),
            KLS::KLS_WorldPos(110 * KLS::COORD_SCALE, 0, 110 * KLS::COORD_SCALE)
        );
        g_spatial_index->QueryAABB(query_bounds, query_results);
        KLS_INFO("Spatial Query found {0} entities", query_results.size());

        uint64_t res_id = g_occupancy_mgr->Reserve(unit_1, unit_1_bounds, 0);
        if (res_id != 0)
        {
            KLS_INFO("Occupancy reservation successful. ID: {0}", res_id);
        }

        KLS::KLS_MovementProfile profile;
        profile.m_max_slope_rad = 1.05f;
        profile.m_max_step_height_m = 5.0f;
        profile.m_cost_flat = 1.0f;
        profile.m_cost_slope = 5.0f;

        // --- 1. Local Path (within a single region) ---
        KLS::KLS_WorldPos start_local(0, 0, 0);
        KLS::KLS_WorldPos end_local(10 * KLS::COORD_SCALE, 0, 10 * KLS::COORD_SCALE);
        std::vector<KLS::KLS_WorldPos> path;

        KLS::KLS_PathStatus nav_status = g_nav_mgr->FindPath(start_local, end_local, profile, path);
        if (nav_status == KLS::KLS_PathStatus::Success)
        {
            KLS_INFO("Local navigation path found with {0} waypoints", path.size());
        }

        // --- 2. Hierarchical Path (crossing a region boundary) ---
        KLS::KLS_WorldPos start_hier(10 * KLS::COORD_SCALE, 0, 10 * KLS::COORD_SCALE);
        KLS::KLS_WorldPos end_hier(300 * KLS::COORD_SCALE, 0, 300 * KLS::COORD_SCALE);
        std::vector<KLS::KLS_WorldPos> hier_path;

        nav_status = g_nav_mgr->FindPath(start_hier, end_hier, profile, hier_path);
        if (nav_status == KLS::KLS_PathStatus::Success)
        {
            KLS_INFO("Hierarchical path found with {0} waypoints", hier_path.size());

            if (level && level->getECSWorld())
            {
                auto* world = level->getECSWorld();
                std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";
                KLS::core::KLS_AssetId sphereMesh = level->getApplication()->getAssetManager()->getPersistentAssetId(
                    KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "sphere.obj");
                KLS::core::KLS_AssetId material = level->getApplication()->getAssetManager()->getPersistentAssetId(
                    KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, assetDir / "Materials" / "HelloWorld.kmat");

                for (size_t i = 0; i < hier_path.size(); ++i)
                {
                    if (i % 5 != 0 && i != hier_path.size() - 1) continue;

                    std::string markerName = "hier_point_" + std::to_string(i);
                    KLS::core::KLS_Entity pointEntity = world->createEntity(markerName);
                    if (pointEntity.isValid())
                    {
                        g_path_entities.push_back(pointEntity);

                        KLS::core::KLSC_Transform transform;
                        transform.m_Translation = {
                            static_cast<float>(hier_path[i].m_x) / static_cast<float>(KLS::COORD_SCALE),
                            2.0f,
                            static_cast<float>(hier_path[i].m_z) / static_cast<float>(KLS::COORD_SCALE)
                        };
                        transform.m_Scale = { 1.0f, 1.0f, 1.0f };

                        KLS::core::KLSC_Mesh mesh;
                        mesh.m_MeshAsset = sphereMesh;
                        mesh.m_MaterialAsset = material;

                        world->setComponent(pointEntity, transform);
                        world->setComponent(pointEntity, mesh);
                    }
                }
            }
        }
        else
        {
            KLS_WARN("Hierarchical navigation failed with status: {0}", static_cast<int>(nav_status));
        }

        // --- 3. Modification and Persistence ---
        // Flatten a 15m radius hill to 5000mm at (100, 100)
        g_terrain_mgr->ModifyElevation(pos_a, 5000, 15.0f);
        KLS_INFO("Applied terrain modification before saving.");

        std::string save_file = "test_world.kls";
        if (g_persistence_mgr->SaveWorld(save_file, world_def, *g_terrain_mgr, *g_mod_mgr))
        {
            KLS_INFO("World saved successfully.");

            KLS::KLS_WorldDefinition loaded_def;
            // Create fresh systems to prove we aren't just reading cached data
            KLS::KLS_TerrainManager loaded_terrain;
            KLS::KLS_ModificationManager loaded_mod_mgr;

            if (g_persistence_mgr->LoadWorld(save_file, loaded_def, loaded_terrain, loaded_mod_mgr))
            {
                KLS_INFO("World loaded successfully. Seed: {0}", loaded_def.m_world_seed);

                int32_t loaded_elevation;
                if (loaded_terrain.GetElevation(pos_a, loaded_elevation) == KLS::KLS_TerrainQueryStatus::Available)
                {
                    KLS_INFO("Loaded terrain elevation at (100, 100): {0} mm", loaded_elevation);
                }

                KLS_INFO("Loaded modification history count: {0}", loaded_mod_mgr.GetHistory().size());
            }
        }

        if (level && level->getECSWorld())
        {
            auto* ecs = level->getECSWorld();
            if (ecs)
            {
                KLS_INFO("Successfully accessed ECS from the active Level.");
            }
        }

        KLS_INFO("--- Finished KLS_AOE Foundation Test 1 ---");
    }

    void CleanupTest1(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Cleaning up KLS_AOE Foundation Test 1 ---");

        if (level && level->getECSWorld())
        {
            auto* world = level->getECSWorld();
            for (auto& entity : g_path_entities)
            {
                if (entity.isValid())
                {
                    world->destroyEntity(entity);
                }
            }
        }
        g_path_entities.clear();

        if (g_persistence_mgr) { delete g_persistence_mgr; g_persistence_mgr = nullptr; }
        if (g_nav_mgr) { delete g_nav_mgr; g_nav_mgr = nullptr; }
        if (g_occupancy_mgr) { delete g_occupancy_mgr; g_occupancy_mgr = nullptr; }
        if (g_spatial_index) { delete g_spatial_index; g_spatial_index = nullptr; }
        if (g_terrain_mgr) { delete g_terrain_mgr; g_terrain_mgr = nullptr; }
        if (g_region_dir) { delete g_region_dir; g_region_dir = nullptr; }
        if (g_mod_mgr) { delete g_mod_mgr; g_mod_mgr = nullptr; }
    }
}