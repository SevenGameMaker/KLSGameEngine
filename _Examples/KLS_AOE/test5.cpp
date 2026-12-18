#include "tests.h"

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_RegionManager.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Region.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>

#include <filesystem>
#include <cmath>

namespace KLS_AOE_Test
{
    static KLS::KLS_RegionManager* g_region_mgr = nullptr;
    static KLS::KLS_RegionDirectory* g_region_dir = nullptr;
    static KLS::KLS_TerrainManager* g_terrain_mgr = nullptr;
    static KLS::KLS_ModificationManager* g_mod_mgr = nullptr;
    static std::vector<KLS::core::KLS_Entity> g_markers;

    void RunTest5(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Starting KLS_AOE Foundation Test 5 (Streaming) ---");

        g_mod_mgr = new KLS::KLS_ModificationManager();
        g_region_dir = new KLS::KLS_RegionDirectory();
        g_terrain_mgr = new KLS::KLS_TerrainManager();
        g_region_mgr = new KLS::KLS_RegionManager();

        g_terrain_mgr->Initialize(g_mod_mgr);
        g_region_mgr->Initialize(
            level ? level->getApplication() : nullptr,
            g_region_dir,
            g_terrain_mgr,
            g_mod_mgr,
            12345);

        // 1. Set focus to origin (0, 0)
        KLS::KLS_WorldPos focus(0, 0, 0);
        g_region_mgr->SetFocusPosition(focus);
        g_region_mgr->Update();

        KLS_INFO("Focus set to (0,0). Resident regions: {0}", g_region_mgr->GetResidentRegionCount());

        // 2. Move focus far away to (1000m, 1000m)
        focus = KLS::KLS_WorldPos(1000 * KLS::COORD_SCALE, 0, 1000 * KLS::COORD_SCALE);
        g_region_mgr->SetFocusPosition(focus);
        g_region_mgr->Update();

        if (level && level->getApplication()) {
            level->getApplication()->getJobSystem()->WaitIdle();
        }

        KLS_INFO("Focus moved to (1000,1000). Resident regions: {0}", g_region_mgr->GetResidentRegionCount());

        // 3. Visualize the streaming boundaries and move the camera
        if (level && level->getECSWorld())
        {
            auto* world = level->getECSWorld();
            std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";
            KLS::core::KLS_AssetId mesh = level->getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "sphere.obj");
            KLS::core::KLS_AssetId mat = level->getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, assetDir / "Materials" / "HelloWorld.kmat");

            // Move the camera to look at the new focus point
            for (const auto& entity : world->getEntities())
            {
                KLS::core::KLSC_CameraControl_FreeMove camControl;
                if (world->getComponent(entity, camControl))
                {
                    KLS::core::KLSC_Transform camTransform;
                    if (world->getComponent(entity, camTransform))
                    {
                        // Position camera above and behind the new focus
                        camTransform.m_Translation = { 1000.0f, 250.0f, 1250.0f };
                        camTransform.m_Rotation = { -0.6f, 0.0f, 0.0f, 0.8f }; // Angled down
                        world->setComponent(entity, camTransform);

                        // Update CameraControl to match
                        camControl.m_Pitch = -0.6f;
                        camControl.m_Yaw = 0.0f;
                        world->setComponent(entity, camControl);
                    }
                }
            }

            // Spawn a marker at (0,0) to show where we came from
            KLS::core::KLS_Entity originMarker = world->createEntity("origin_marker");
            if (originMarker.isValid())
            {
                g_markers.push_back(originMarker);
                KLS::core::KLSC_Transform t;
                t.m_Translation = { 0.0f, 100.0f, 0.0f };
                t.m_Scale = { 50.0f, 50.0f, 50.0f };
                KLS::core::KLSC_Mesh m;
                m.m_MeshAsset = mesh;
                m.m_MaterialAsset = mat;
                world->setComponent(originMarker, t);
                world->setComponent(originMarker, m);
            }

            KLS::KLS_RegionCoord center_reg = KLS::KLS_WorldPosToRegion(focus);

            // Iterate a 5x5 grid around the new focus
            for (int dz = -2; dz <= 2; ++dz)
            {
                for (int dx = -2; dx <= 2; ++dx)
                {
                    KLS::KLS_RegionCoord r(center_reg.m_x + dx, center_reg.m_z + dz);

                    if (g_region_dir->GetState(r) == KLS::KLS_RegionState::Resident)
                    {
                        float world_x = (r.m_x + 0.5f) * 256.0f;
                        float world_z = (r.m_z + 0.5f) * 256.0f;

                        std::string name = "region_marker_" + std::to_string(dx) + "_" + std::to_string(dz);
                        KLS::core::KLS_Entity e = world->createEntity(name);
                        if (e.isValid())
                        {
                            g_markers.push_back(e);
                            KLS::core::KLSC_Transform t;
                            t.m_Translation = { world_x, 10.0f, world_z };
                            t.m_Scale = { 10.0f, 10.0f, 10.0f };

                            KLS::core::KLSC_Mesh m;
                            m.m_MeshAsset = mesh;
                            m.m_MaterialAsset = mat;

                            world->setComponent(e, t);
                            world->setComponent(e, m);
                        }
                    }
                }
            }
        }

        KLS_INFO("--- Finished KLS_AOE Foundation Test 5 ---");
    }

    void CleanupTest5(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Cleaning up KLS_AOE Foundation Test 5 ---");
        if (level && level->getECSWorld())
        {
            auto* world = level->getECSWorld();
            for (auto& e : g_markers)
            {
                if (e.isValid()) world->destroyEntity(e);
            }

            // Reset the camera back to the default test position
            for (const auto& entity : world->getEntities())
            {
                KLS::core::KLSC_CameraControl_FreeMove camControl;
                if (world->getComponent(entity, camControl))
                {
                    KLS::core::KLSC_Transform camTransform;
                    if (world->getComponent(entity, camTransform))
                    {
                        camTransform.m_Translation = { 100.0f, 50.0f, 150.0f };
                        camTransform.m_Rotation = { -0.3f, 0.0f, 0.0f, 0.95f };
                        world->setComponent(entity, camTransform);

                        camControl.m_Pitch = -0.6f;
                        camControl.m_Yaw = 0.0f;
                        world->setComponent(entity, camControl);
                    }
                }
            }
        }
        g_markers.clear();

        if (g_region_mgr) { delete g_region_mgr; g_region_mgr = nullptr; }
        if (g_terrain_mgr) { delete g_terrain_mgr; g_terrain_mgr = nullptr; }
        if (g_region_dir) { delete g_region_dir; g_region_dir = nullptr; }
        if (g_mod_mgr) { delete g_mod_mgr; g_mod_mgr = nullptr; }
    }
}