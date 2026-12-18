#include "tests.h"

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Persistence.h>

#include <filesystem>

namespace KLS_AOE_Test
{
    static std::vector<KLS::core::KLS_Entity> g_terrain_entities;

    void RunTest2(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Starting KLS_AOE Foundation Test 2 (Terrain Noise Visualization) ---");

        if (!level || !level->getECSWorld())
        {
            KLS_WARN("Test 2 requires an active level with an ECS world.");
            return;
        }

        auto* world = level->getECSWorld();

        std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";
        KLS::core::KLS_AssetId sphereMesh = level->getApplication()->getAssetManager()->getPersistentAssetId(
            KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "sphere.obj");
        KLS::core::KLS_AssetId material = level->getApplication()->getAssetManager()->getPersistentAssetId(
            KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, assetDir / "Materials" / "HelloWorld.kmat");

        KLS::KLS_WorldDefinition world_def;
        world_def.m_world_seed = 12345;

        KLS::KLS_TerrainManager terrain;
        KLS::KLS_TerrainTileCoord tile_coord(0, 0);
        terrain.GetOrGenerateTile(tile_coord, world_def.m_world_seed);

        const float spacing_m = 4.0f;
        const int steps = 16;
        const int half = steps / 2;

        for (int iz = -half; iz < half; ++iz)
        {
            for (int ix = -half; ix < half; ++ix)
            {
                float world_x_m = static_cast<float>(ix) * spacing_m;
                float world_z_m = static_cast<float>(iz) * spacing_m;

                KLS::KLS_WorldPos pos(
                    static_cast<int64_t>(world_x_m * KLS::COORD_SCALE),
                    0,
                    static_cast<int64_t>(world_z_m * KLS::COORD_SCALE)
                );

                int32_t elevation_mm;
                if (terrain.GetElevation(pos, elevation_mm) != KLS::KLS_TerrainQueryStatus::Available)
                    continue;

                float elevation_m = static_cast<float>(elevation_mm) / 1000.0f;

                std::string markerName = "terrain_marker_" + std::to_string(ix) + "_" + std::to_string(iz);
                KLS::core::KLS_Entity marker = world->createEntity(markerName);
                if (marker.isValid())
                {
                    g_terrain_entities.push_back(marker);

                    KLS::core::KLSC_Transform transform;
                    transform.m_Translation = { world_x_m, elevation_m, world_z_m };
                    transform.m_Scale = { 1.0f, 1.0f, 1.0f };

                    KLS::core::KLSC_Mesh mesh;
                    mesh.m_MeshAsset = sphereMesh;
                    mesh.m_MaterialAsset = material;

                    world->setComponent(marker, transform);
                    world->setComponent(marker, mesh);
                }
            }
        }

        KLS_INFO("Test 2 spawned {0} terrain markers.", g_terrain_entities.size());
        KLS_INFO("--- Finished KLS_AOE Foundation Test 2 ---");
    }

    void CleanupTest2(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Cleaning up KLS_AOE Foundation Test 2 ---");
        if (level && level->getECSWorld())
        {
            auto* world = level->getECSWorld();
            for (auto& entity : g_terrain_entities)
            {
                if (entity.isValid())
                {
                    world->destroyEntity(entity);
                }
            }
        }
        g_terrain_entities.clear();
    }
}