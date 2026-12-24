#include "Level_Game.h"

#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

#include "KLS_AOE_ECS.h"
#include "KLS_AOE_GameHud.h"
#include "KLS_AOE_GameDebugOverlay.h"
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
            m_Assets.m_SoldierMesh = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "cone.obj");
            m_Assets.m_EnemySoldierMesh = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "cube.obj");
            m_Assets.m_SoldierMaterial = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, assetDir / "Materials" / "HelloWorld.kmat");
            m_Assets.m_BuildingMesh = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "FBX" / "Barn.fbx");
            m_Assets.m_TreeMesh1 = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "Trees" / "Tree1.obj");
            m_Assets.m_TreeMesh2 = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "Trees" / "Tree2.obj");
            m_Assets.m_TreeMesh3 = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "Trees" / "Tree3.obj");
            m_Assets.m_TreeMesh4 = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "Trees" / "Tree4.obj");
            m_Assets.m_TreeMesh5 = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "Trees" / "Tree5.obj");
            m_Assets.m_TreeMesh6 = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "Trees" / "Tree6.obj");
            m_Assets.m_TreeMesh7 = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "Trees" / "Tree7.obj");
            m_Assets.m_TreeMesh8 = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "Trees" / "Tree8.obj");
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
                &m_Players,
                [this](const std::string& unitName, float x, float z, uint8_t ownerId) -> KLS::core::KLS_Entity
                {
                    return spawnUnitAt(unitName, x, z, ownerId);
                });
            m_CmdSys->SetOccupancyManager(m_OccupancyMgr);

            // Player 0 = the local human.
            m_LocalPlayerId = 0;
            m_Players.Clear();
            m_Players.AddPlayer(m_LocalPlayerId, KLS_AOE_PlayerKind::Human, 500, 500, 500);

            for (int tx = -1; tx <= 1; ++tx)
            {
                for (int tz = -1; tz <= 1; ++tz)
                {
                    m_TerrainMgr->GetOrGenerateTile(KLS::KLS_TerrainTileCoord(tx, tz), 12345);
                }
            }

            m_Hud = std::make_unique<KLS_AOE_GameHud>(
                getECSWorld(),
                m_Db,
                &m_SelectedUnits,
                &m_Players,
                m_LocalPlayerId,
                getApplication()->getAssetManager(),
                getApplication()->getDerivedAssets(),
                getApplication()->getImGui(),
                &m_GuiResources,
                [this](const KLS::core::KLS_CommandDef& cmd) { OnCommandButtonClicked(cmd); });

            m_DebugOverlay = std::make_unique<KLS_AOE_GameDebugOverlay>(
                getECSWorld(),
                m_TerrainMgr,
                m_NavMgr,
                m_OccupancyMgr,
                m_Db,
                m_CameraEntity,
                &m_Input,
                &m_BuildingPlacement,
                &m_SelectedUnits,
                &m_PatrolPlacement);

            return KLS_SUCCESS;
        }

        void Level_Game::load()
        {
            KLS_Level::load();

            spawnTerrainVisuals();
            setupDefaultMap();
        }

        void Level_Game::setupDefaultMap()
        {
            spawnDefaultUnits();
            spawnDefaultTrees();
            spawnDefaultGoldVeins();
        }

        void Level_Game::spawnDefaultUnits()
        {
            for (int i = 0; i < 3; ++i) spawnUnit("Worker");
            spawnUnit("Soldier");   // one player soldier so you can test attacking too

            // Enemy soldiers — cube mesh, owner 1.
            spawnUnitAt("Soldier", 25.0f, 25.0f, 1);
            spawnUnitAt("Soldier", 28.0f, 25.0f, 1);
            spawnUnitAt("Soldier", 25.0f, 28.0f, 1);
        }

        void Level_Game::spawnDefaultTrees()
        {
            for (int i = 0; i < 5; ++i)
                spawnResourceNode("Tree", static_cast<float>(rand() % 30) + 10, static_cast<float>(rand() % 30) + 10);
        }

        void Level_Game::spawnDefaultGoldVeins()
        {
            for (int i = 0; i < 2; ++i)
                spawnResourceNode("GoldVein", static_cast<float>(rand() % 30) - 20, static_cast<float>(rand() % 30) - 20);
        }

        void Level_Game::unload()
        {
            auto* world = getECSWorld();
            auto* assetMgr = getApplication() ? getApplication()->getAssetManager() : nullptr;

            // Unregister runtime terrain mesh assets (per-tile, created in load()).
            if (world && assetMgr)
            {
                for (const auto& [coord, e] : m_TerrainVisualEntities)
                {
                    if (!e.isValid()) continue;
                    KLSC_Mesh mesh;
                    if (world->getComponent(e, mesh) && mesh.m_MeshAsset.isValid())
                        assetMgr->unregisterRuntimeAsset(mesh.m_MeshAsset);
                }
            }
            m_TerrainVisualEntities.clear();

            // Unregister ImGui texture tokens for command icons.
            if (auto* imgui = getApplication() ? getApplication()->getImGui() : nullptr)
            {
                for (auto& [assetId, token] : m_GuiResources.m_IconTextureTokens)
                    imgui->unregisterTextureResource(token);
            }
            m_GuiResources.m_IconTextureTokens.clear();

            if (world)
            {
                for (const auto& e : m_OwnedEntities)
                {
                    if (!e.isValid()) continue;

                    if (m_OccupancyMgr)
                    {
                        KLSC_Building b;
                        if (world->getComponent(e, b) && b.m_OccupancyReservation != 0)
                            m_OccupancyMgr->Release(b.m_OccupancyReservation);

                        KLSC_ResourceNode r;
                        if (world->getComponent(e, r) && r.m_OccupancyReservation != 0)
                            m_OccupancyMgr->Release(r.m_OccupancyReservation);
                    }

                    world->destroyEntity(e);
                }
            }
            m_OwnedEntities.clear();
            m_SelectedUnits.clear();

            if (m_BuildingPlacement.m_GhostEntity.isValid() && world)
            {
                world->destroyEntity(m_BuildingPlacement.m_GhostEntity);
                m_BuildingPlacement.m_GhostEntity = {};
            }

            // Reset per-level interaction state.
            m_BuildingPlacement.m_IsActive = false;
            m_BuildingPlacement.m_BuildingDefId = 0;
            m_BuildingPlacement.m_GhostValidity = 0.0f;

            m_PatrolPlacement.m_IsActive = false;
            m_PatrolPlacement.m_HasA = false;
            m_PatrolPlacement.m_A = {};
            m_PatrolPlacement.m_HasPreview = false;

            m_Input.m_IsDraggingBox = false;
            m_Input.m_IsDraggingView = false;
            m_Input.m_HasHoveredCell = false;
            m_Input.m_CommandPings.clear();

            m_AttackTargeting = false;
            m_AttackMoveTargeting = false;

            m_TimeAccumulator = 0.0f;

            KLS_Level::unload();
        }

        bool Level_Game::cleanup()
        {
            m_Hud.reset();
            m_DebugOverlay.reset();

            if (m_CmdSys) { delete m_CmdSys; m_CmdSys = nullptr; }
            if (m_OccupancyMgr) { delete m_OccupancyMgr; m_OccupancyMgr = nullptr; }
            if (m_NavMgr) { delete m_NavMgr; m_NavMgr = nullptr; }
            if (m_TerrainMgr) { delete m_TerrainMgr; m_TerrainMgr = nullptr; }
            if (m_ModMgr) { delete m_ModMgr; m_ModMgr = nullptr; }

            m_Players.Clear();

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

            // Advance command pings (visual; frame-dt is fine).
            for (auto& ping : m_Input.m_CommandPings) ping.m_Age += static_cast<float>(context.m_DeltaSeconds);
            m_Input.m_CommandPings.erase(
                std::remove_if(m_Input.m_CommandPings.begin(), m_Input.m_CommandPings.end(),
                    [](const KLS_AOE_CommandPing& p) { return p.m_Age >= p.m_Duration; }),
                m_Input.m_CommandPings.end());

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

        void Level_Game::ImGuiPreFrame(const double& elapsedtime)
        {
            KLS_Level::ImGuiPreFrame(elapsedtime);

            ImGuiViewport* vp = ImGui::GetMainViewport();
            if (auto* world = getECSWorld(); world && vp)
            {
                world->forEach<KLSC_CameraControl_RTS>(
                    [vp](KLS_Entity, KLSC_CameraControl_RTS& c)
                    {
                        c.m_ViewportW = static_cast<int>(vp->Size.x);
                        c.m_ViewportH = static_cast<int>(vp->Size.y);
                    });
            }

            if (m_Hud) m_Hud->Draw();
            if (m_DebugOverlay)
            {
                m_DebugOverlay->Draw();
                m_DebugOverlay->DrawToggleWindow();
            }
        }

        void Level_Game::OnCommandButtonClicked(const KLS::core::KLS_CommandDef& cmd)
        {
            // All targeting/placement modes are mutually exclusive — entering
            // one disarms the others.
            auto disarm_modes = [this]()
                {
                    m_BuildingPlacement.m_IsActive = false;
                    m_PatrolPlacement.m_IsActive = false;
                    m_PatrolPlacement.m_HasA = false;
                    m_PatrolPlacement.m_HasPreview = false;
                    m_AttackTargeting = false;
                    m_AttackMoveTargeting = false;
                };

            if (cmd.m_Type == KLS::core::KLS_CommandType::Build)
            {
                disarm_modes();
                const uint32_t buildingDefId = m_Db->HashString(cmd.m_TargetBuildingName);
                if (m_BuildingPlacement.m_GhostEntity.isValid() &&
                    m_BuildingPlacement.m_BuildingDefId != buildingDefId)
                {
                    if (auto* world = getECSWorld())
                        world->destroyEntity(m_BuildingPlacement.m_GhostEntity);
                    m_BuildingPlacement.m_GhostEntity = {};
                    m_BuildingPlacement.m_HasGhostPosition = false;
                }
                m_BuildingPlacement.m_IsActive = true;
                m_BuildingPlacement.m_BuildingDefId = buildingDefId;
                m_BuildingPlacement.m_HasGhostPosition = false;
                KLS_INFO("Entering Build Mode for {0}", cmd.m_TargetBuildingName);
            }
            else if (cmd.m_Type == KLS::core::KLS_CommandType::Stop)
            {
                m_CmdSys->QueueStopCommand(m_SelectedUnits);
            }
            else if (cmd.m_Type == KLS::core::KLS_CommandType::Train)
            {
                uint32_t unitDefId = m_Db->HashString(cmd.m_TargetUnitName);
                m_CmdSys->QueueTrainCommand(m_SelectedUnits, unitDefId);
            }
            else if (cmd.m_Type == KLS::core::KLS_CommandType::Patrol)
            {
                disarm_modes();
                m_PatrolPlacement.m_IsActive = true;
                m_PatrolPlacement.m_HasA = false;
                m_PatrolPlacement.m_A = {};
                m_PatrolPlacement.m_HasPreview = false;
                KLS_INFO("Entering Patrol Mode");
            }
            else if (cmd.m_Type == KLS::core::KLS_CommandType::Attack)
            {
                disarm_modes();
                m_AttackTargeting = true;
                KLS_INFO("Entering Attack-Target Mode");
            }
            else if (cmd.m_Type == KLS::core::KLS_CommandType::AttackMove)
            {
                disarm_modes();
                m_AttackMoveTargeting = true;
                KLS_INFO("Entering Attack-Move Mode");
            }
        }

        void Level_Game::SpawnCommandPing(const KLS::KLS_WorldPos& pos, ImU32 color)
        {
            KLS_AOE_CommandPing ping;
            ping.m_Pos = pos;
            ping.m_Age = 0.0f;
            ping.m_Duration = 0.5f;
            ping.m_Color = color;
            m_Input.m_CommandPings.push_back(ping);
        }

        

    }
}
