#include "tests.h"

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Grid.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Persistence.h>

#include <filesystem>

namespace KLS_AOE_Test
{
    static KLS::KLS_ModificationManager* g_mod_mgr = nullptr;
    static KLS::KLS_TerrainManager* g_terrain_mgr = nullptr;
    static KLS::KLS_NavigationManager* g_nav_mgr = nullptr;
    static std::vector<KLS::core::KLS_Entity> g_markers;

    void RunTest4(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Starting KLS_AOE Foundation Test 4 (Modifications) ---");

        g_mod_mgr = new KLS::KLS_ModificationManager();
        g_terrain_mgr = new KLS::KLS_TerrainManager();
        g_nav_mgr = new KLS::KLS_NavigationManager();

        g_terrain_mgr->Initialize(g_mod_mgr);
        g_nav_mgr->Initialize(level ? level->getApplication() : nullptr, g_terrain_mgr, g_mod_mgr);

        // Generate a tile so we have something to modify
        KLS::KLS_TerrainTileCoord tile_coord(0, 0);
        g_terrain_mgr->GetOrGenerateTile(tile_coord, 12345);

        // The center of our test is (50, 50) meters
        KLS::KLS_WorldPos center_pos(50 * KLS::COORD_SCALE, 0, 50 * KLS::COORD_SCALE);

        int32_t original_elev = 0;
        g_terrain_mgr->GetElevation(center_pos, original_elev);
        KLS_INFO("Original Elevation at (50,50): {0} mm", original_elev);

        // Flatten the terrain by 2000mm at a radius of 10m
        g_terrain_mgr->ModifyElevation(center_pos, 2000, 10.0f);

        int32_t new_elev = 0;
        g_terrain_mgr->GetElevation(center_pos, new_elev);
        KLS_INFO("New Elevation at (50,50): {0} mm", new_elev);

        // Visualize the new flat area using ECS markers
        if (level && level->getECSWorld())
        {
            auto* world = level->getECSWorld();
            std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";
            KLS::core::KLS_AssetId sphereMesh = level->getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "sphere.obj");
            KLS::core::KLS_AssetId material = level->getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, assetDir / "Materials" / "HelloWorld.kmat");

            for (int z = 40; z <= 60; z += 2)
            {
                for (int x = 40; x <= 60; x += 2)
                {
                    KLS::KLS_WorldPos p(x * KLS::COORD_SCALE, 0, z * KLS::COORD_SCALE);
                    int32_t h;
                    g_terrain_mgr->GetElevation(p, h);

                    std::string markerName = "mod_marker_" + std::to_string(x) + "_" + std::to_string(z);
                    KLS::core::KLS_Entity marker = world->createEntity(markerName);
                    if (marker.isValid())
                    {
                        g_markers.push_back(marker);
                        KLS::core::KLSC_Transform t;
                        t.m_Translation = { static_cast<float>(x), static_cast<float>(h) / 1000.0f, static_cast<float>(z) };
                        t.m_Scale = { 0.5f, 0.5f, 0.5f };

                        KLS::core::KLSC_Mesh m;
                        m.m_MeshAsset = sphereMesh;
                        m.m_MaterialAsset = material;

                        world->setComponent(marker, t);
                        world->setComponent(marker, m);
                    }
                }
            }
        }

        KLS_INFO("Modification History Count: {0}", g_mod_mgr->GetHistory().size());
        KLS_INFO("--- Finished KLS_AOE Foundation Test 4 ---");
    }

    void CleanupTest4(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Cleaning up KLS_AOE Foundation Test 4 ---");
        if (level && level->getECSWorld())
        {
            auto* world = level->getECSWorld();
            for (auto& entity : g_markers)
            {
                if (entity.isValid()) world->destroyEntity(entity);
            }
        }
        g_markers.clear();
        if (g_nav_mgr) { delete g_nav_mgr; g_nav_mgr = nullptr; }
        if (g_terrain_mgr) { delete g_terrain_mgr; g_terrain_mgr = nullptr; }
        if (g_mod_mgr) { delete g_mod_mgr; g_mod_mgr = nullptr; }
    }
}