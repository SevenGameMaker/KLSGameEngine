#include "Level_Game.h"

#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

#include "KLS_AOE_ECS.h"
#include "KLS_AOE_Interaction.h"
#include "KLS_AOE_IDs.h"
#include "tests.h"

#include <cmath>
#include <filesystem>
#include <string>
#include <algorithm>

namespace KLS
{
    namespace core
    {
        void Level_Game::preloadAssets()
        {
            std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";
            m_Assets.m_SoldierMesh = getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "cone.obj");
            m_Assets.m_BuildingMesh = getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "hut5.obj");
            m_Assets.m_SoldierMaterial = getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, assetDir / "Materials" / "HelloWorld.kmat");
            // m_Assets.m_GuiMove = getApplication()->getAssetManager()->getPersistentAssetId(
            //     KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, assetDir / "Textures" / "gui" / "move.png");
        }

        Level_Game::Level_Game() = default;
        Level_Game::~Level_Game()
        {
            cleanup();
        }

        KLS::core::KLS_Entity Level_Game::TrackEntity(KLS::core::KLS_Entity e)
        {
            if (e.isValid())
            {
                m_OwnedEntities.push_back(e);
            }
            return e;
        }

        bool Level_Game::create(KLS_Application* app, int id, std::string name)
        {
            KLS_CHECK(KLS_Level::create(app, id, std::move(name)), "Failed to create base level", KLS_FAILURE);

            preloadAssets();

            if (!createCamera()) return KLS_FAILURE;

            m_Db = static_cast<KLS::core::KLS_GameDatabase*>(getApplication()->GetGameDatabase());
            if (!m_Db)
            {
                KLS_ERROR("Level_Game::create: game database not registered with application");
                return KLS_FAILURE;
            }

            m_ModMgr = new KLS::KLS_ModificationManager();
            m_TerrainMgr = new KLS::KLS_TerrainManager();
            m_NavMgr = new KLS::KLS_NavigationManager();

            KLS::KLS_Grid occ_grid(4, 1 * KLS::COORD_SCALE, 1 * KLS::COORD_SCALE);
            m_OccupancyMgr = new KLS::KLS_OccupancyManager(occ_grid);

            m_CmdSys = new KLS::core::KLS_CommandSystem();

            m_TerrainMgr->Initialize(m_ModMgr);
            m_NavMgr->Initialize(getApplication(), m_TerrainMgr, m_ModMgr);
            m_NavMgr->SetOccupancyManager(m_OccupancyMgr);
            m_CmdSys->Initialize(
                getECSWorld(),
                m_NavMgr,
                m_TerrainMgr,
                m_Db,
                &m_PlayerResources,
                [this](const std::string& unitName, float x, float z) -> KLS::core::KLS_Entity
                {
                    return spawnUnitAt(unitName, x, z);
                });
            m_CmdSys->SetOccupancyManager(m_OccupancyMgr);

            m_PlayerResources.m_Gold = 500;
            m_PlayerResources.m_Wood = 500;
            m_PlayerResources.m_Food = 500;

            for (int tx = -1; tx <= 1; ++tx)
            {
                for (int tz = -1; tz <= 1; ++tz)
                {
                    m_TerrainMgr->GetOrGenerateTile(KLS::KLS_TerrainTileCoord(tx, tz), 12345);
                }
            }

            return KLS_SUCCESS;
        }

        void Level_Game::load()
        {
            KLS_Level::load();

            spawnTerrainVisuals();

            for (int i = 0; i < 3; ++i)
            {
                spawnUnit("Worker");
            }

            for (int i = 0; i < 5; ++i)
            {
                spawnResourceNode("Tree", static_cast<float>(rand() % 30) + 10, static_cast<float>(rand() % 30) + 10);
            }

            for (int i = 0; i < 2; ++i)
            {
                spawnResourceNode("GoldMine", static_cast<float>(rand() % 30) - 20, static_cast<float>(rand() % 30) - 20);
            }
        }

        void Level_Game::unload()
        {
            m_TerrainVisualEntities.clear();

            if (auto* imgui = getApplication() ? getApplication()->getImGui() : nullptr)
            {
                for (auto& [assetId, token] : m_GuiResources.m_IconTextureTokens)
                {
                    imgui->unregisterTextureResource(token);
                }
            }
            m_GuiResources.m_IconTextureTokens.clear();

            // Destroy every entity we spawned/tracked. Do NOT destroy the camera or other base-level entities.
            if (getECSWorld())
            {
                auto* world = getECSWorld();
                for (const auto& e : m_OwnedEntities)
                {
                    if (!e.isValid()) continue;

                    // Release any occupancy reservation this entity owns so a reload doesn't
                    // inherit stale blockers.
                    if (m_OccupancyMgr)
                    {
                        KLSC_Building b;
                        if (world->getComponent(e, b) && b.m_OccupancyReservation != 0)
                        {
                            m_OccupancyMgr->Release(b.m_OccupancyReservation);
                        }

                        KLSC_ResourceNode r;
                        if (world->getComponent(e, r) && r.m_OccupancyReservation != 0)
                        {
                            m_OccupancyMgr->Release(r.m_OccupancyReservation);
                        }
                    }

                    world->destroyEntity(e);
                }
            }
            m_OwnedEntities.clear();
            m_SelectedUnits.clear();

            // Ghost is also owned, but tracked via a different path (spawned mid-move).
            if (m_BuildingPlacement.m_GhostEntity.isValid() && getECSWorld())
            {
                getECSWorld()->destroyEntity(m_BuildingPlacement.m_GhostEntity);
                m_BuildingPlacement.m_GhostEntity = {};
            }

            KLS_Level::unload();
        }

        bool Level_Game::cleanup()
        {
            if (m_CmdSys) { delete m_CmdSys; m_CmdSys = nullptr; }
            if (m_OccupancyMgr) { delete m_OccupancyMgr; m_OccupancyMgr = nullptr; }
            if (m_NavMgr) { delete m_NavMgr; m_NavMgr = nullptr; }
            if (m_TerrainMgr) { delete m_TerrainMgr; m_TerrainMgr = nullptr; }
            if (m_ModMgr) { delete m_ModMgr; m_ModMgr = nullptr; }

            return KLS_Level::cleanup();
        }

        bool Level_Game::preFrame(const KLS_SystemUpdateContext& context, std::string& error)
        {
            if (!KLS_Level::preFrame(context, error)) return false;

            m_TimeAccumulator += static_cast<float>(context.m_DeltaSeconds);
            const float TICK_RATE = 0.05f;

            while (m_TimeAccumulator >= TICK_RATE)
            {
                m_CmdSys->Tick(TICK_RATE);
                m_TimeAccumulator -= TICK_RATE;
            }

            return true;
        }

        KLS::core::KLS_AssetId Level_Game::GetMeshAsset(const std::string& meshPath)
        {
            if (meshPath.empty()) return {};

            auto it = m_Assets.m_MeshCache.find(meshPath);
            if (it != m_Assets.m_MeshCache.end()) return it->second;

            std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";
            KLS::core::KLS_AssetId id = getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / meshPath);
            m_Assets.m_MeshCache[meshPath] = id;
            return id;
        }

        float Level_Game::GetTerrainHeight(float x, float z) const
        {
            if (!m_TerrainMgr) return 0.0f;

            KLS::KLS_WorldPos wp(
                static_cast<int64_t>(x * KLS::COORD_SCALE), 0,
                static_cast<int64_t>(z * KLS::COORD_SCALE));

            int32_t elevation_mm = 0;
            if (m_TerrainMgr->GetElevation(wp, elevation_mm) == KLS::KLS_TerrainQueryStatus::Available)
            {
                return static_cast<float>(elevation_mm) / 1000.0f;
            }

            return 0.0f;
        }
    }
}
