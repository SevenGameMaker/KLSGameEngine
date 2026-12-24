#include "Level_Game.h"
#include <KLS_Core/KLS_Map2D/_Include/KLS_TerrainMeshBuilder.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_Application.h>

#include "KLS_AOE_ECS.h"
#include "KLS_AOE_IDs.h"

#include <cmath>
#include <filesystem>
#include <string>

namespace KLS
{
    namespace core
    {
        bool Level_Game::createCamera()
        {
            auto* world = getECSWorld();
            if (!world) return KLS_FAILURE;

            m_CameraEntity = world->createEntity("camera_main");
            if (!m_CameraEntity.isValid()) return KLS_FAILURE;

            KLSC_Transform transform;
            transform.m_Translation[0] = 0.0f;
            transform.m_Translation[1] = 50.0f;
            transform.m_Translation[2] = 50.0f;
            transform.m_Scale[0] = 1.0f; transform.m_Scale[1] = 1.0f; transform.m_Scale[2] = 1.0f;

            const float yaw = 0.0f;
            const float pitch = -0.9f;
            const float cy = std::cos(yaw * 0.5f), sy = std::sin(yaw * 0.5f);
            const float cp = std::cos(pitch * 0.5f), sp = std::sin(pitch * 0.5f);
            transform.m_Rotation[0] = cy * sp; transform.m_Rotation[1] = -sy * cp; transform.m_Rotation[2] = sy * sp; transform.m_Rotation[3] = cy * cp;

            KLSC_Camera camera;
            camera.m_VerticalFovRadians = 0.785398163f;
            camera.m_NearPlane = 0.1f;
            camera.m_FarPlane = 2000.0f;
            camera.m_Enabled = 1;

#if(0)
            KLSC_CameraControl_FreeMove control;
            control.m_Enabled = 1;
            control.m_Yaw = 0.0f;
            control.m_Pitch = -0.6f;
            control.m_MouseSensitivity = 0.0025f;
            control.m_MoveSpeed = 40.0f;
            control.m_FastMoveSpeed = 160.0f;
#else
            KLSC_CameraControl_RTS control;
            control.m_Enabled = 1;
            control.m_InputMask = 0;

            control.m_TargetX = 0.0f;
            control.m_TargetY = 0.0f;
            control.m_TargetZ = 0.0f;

            control.m_Yaw = 0.0f;
            control.m_Pitch = -0.7f;
            control.m_Distance = 60.0f;

            control.m_MinDistance = 15.0f;
            control.m_MaxDistance = 160.0f;

            control.m_PanSpeed = 40.0f;
            control.m_FastFactor = 3.0f;
            control.m_ZoomSpeed = 12.0f;
            control.m_YawSpeed = 1.6f;

            control.m_EdgeScrollMargin = 8.0f;
            control.m_EdgeScrollSpeed = 40.0f;
            control.m_EdgeScrollEnabled = true;
            control.m_PanWithCursor = true;

            control.m_MouseDeltaX = 0.0f;
            control.m_MouseDeltaY = 0.0f;
            control.m_WheelDelta = 0.0f;
            control.m_CursorX = 0;
            control.m_CursorY = 0;
            control.m_ViewportW = 1440;
            control.m_ViewportH = 900;
#endif

            world->setComponent(m_CameraEntity, transform);
            world->setComponent(m_CameraEntity, camera);
            world->setComponent(m_CameraEntity, control);

            getApplication()->setActiveCameraForView(k_GameViewId, m_CameraEntity);
            return KLS_SUCCESS;
        }

        KLS::core::KLS_Entity Level_Game::spawnUnitAt(const std::string& typeName, float x, float z, uint8_t ownerId)
        {
            auto* world = getECSWorld();
            if (!world) return {};

            std::string entityName = typeName + "_" + std::to_string(m_NextEntityId++);
            KLS_Entity e = world->createEntity(entityName);
            if (!e.isValid()) return {};

            const KLS_UnitDef* def = m_Db->GetUnitDefByName(typeName);
            if (!def) { world->destroyEntity(e); return {}; }

            float y = GetTerrainHeight(x, z);

            KLSC_Transform t;
            t.m_Translation[0] = x;
            t.m_Translation[1] = y;
            t.m_Translation[2] = z;
            t.m_Scale[0] = def->m_ModelScale.x;
            t.m_Scale[1] = def->m_ModelScale.y;
            t.m_Scale[2] = def->m_ModelScale.z;

            KLSC_Mesh m;
            // Enemy soldiers use cube.obj so they're visually distinct in testing.
            if (ownerId != m_LocalPlayerId && typeName == "Soldier")
                m.m_MeshAsset = m_Assets.m_EnemySoldierMesh;
            else
                m.m_MeshAsset = GetMeshAsset(def->m_MeshPath);
            m.m_MaterialAsset = m_Assets.m_SoldierMaterial;

            KLSC_Unit u;
            u.m_MoveSpeed = def->m_MoveSpeed;
            u.m_Radius = def->m_Radius;
            u.m_MoveProfile = def->m_MoveProfile;
            u.m_DefId = def->m_Id;

            KLSC_Health health;
            health.m_Max = static_cast<float>(def->m_MaxHealth);
            health.m_Current = health.m_Max;
            world->setComponent(e, health);

            KLSC_UnitCommand cmd;
            cmd.m_State = KLS_UnitState::Idle;

            KLSC_TransformOffset off;
            off.m_PositionOffset[0] = def->m_ModelPositionOffset.x;
            off.m_PositionOffset[1] = def->m_ModelPositionOffset.y;
            off.m_PositionOffset[2] = def->m_ModelPositionOffset.z;
            off.m_RotationOffset[0] = def->m_ModelRotationOffset.x;
            off.m_RotationOffset[1] = def->m_ModelRotationOffset.y;
            off.m_RotationOffset[2] = def->m_ModelRotationOffset.z;
            off.m_ScaleOffset[0] = def->m_ModelScaleOffset.x;
            off.m_ScaleOffset[1] = def->m_ModelScaleOffset.y;
            off.m_ScaleOffset[2] = def->m_ModelScaleOffset.z;

            KLSC_PickBounds pb;
            const float pick_r = std::max(def->m_Radius, 0.3f);
            pb.m_HalfExtent[0] = pick_r;
            pb.m_HalfExtent[1] = pick_r;
            pb.m_HalfExtent[2] = pick_r;

            KLSC_Stance stance;
            stance.m_Stance = KLS_UnitStance::Aggressive;

            world->setComponent(e, t);
            world->setComponent(e, m);
            world->setComponent(e, u);
            world->setComponent(e, cmd);
            world->setComponent(e, off);
            world->setComponent(e, pb);
            world->setComponent(e, KLSC_PlayerOwner{ ownerId });
            world->setComponent(e, KLSC_UnitCommandStack{});
            world->setComponent(e, KLSC_Selectable{});
            world->setComponent(e, stance);

            if (def->m_GatherRate > 0.0f)
            {
                KLSC_Gatherer g;
                g.m_GatherRate = def->m_GatherRate;
                g.m_CarryCapacity = def->m_CarryCapacity;

                std::string markerName = entityName + "_carry";
                KLS_Entity marker = world->createEntity(markerName);
                if (marker.isValid())
                {
                    KLSC_Transform mt;
                    mt.m_Translation[0] = x;
                    mt.m_Translation[1] = y + 1.5f;
                    mt.m_Translation[2] = z;
                    mt.m_Scale[0] = 0.0f; mt.m_Scale[1] = 0.0f; mt.m_Scale[2] = 0.0f;

                    KLSC_Mesh mm;
                    mm.m_MeshAsset = GetMeshAsset("Meshes/sphere.obj");
                    mm.m_MaterialAsset = m_Assets.m_SoldierMaterial;

                    world->setComponent(marker, mt);
                    world->setComponent(marker, mm);
                    TrackEntity(marker);
                    g.m_CarryVisual = marker;
                }

                world->setComponent(e, g);
            }
			KLS_ERROR("added unit '{}' at ({}, {}) m, owner={}", typeName, x, z, ownerId);
            TrackEntity(e);
            return e;
        }

        bool Level_Game::spawnUnit(const std::string& typeName)
        {
            float x = static_cast<float>(rand() % 20);
            float z = static_cast<float>(rand() % 20);
            return spawnUnitAt(typeName, x, z, m_LocalPlayerId).isValid();
        }

        void Level_Game::spawnResourceNode(const std::string& typeName, float x, float z)
        {
            const KLS_ResourceDef* def = m_Db->GetResourceDefByName(typeName);
            if (!def) return;

            auto* world = getECSWorld();
            if (!world) return;

            float y = GetTerrainHeight(x, z);

            std::string name = typeName + "_" + std::to_string(m_NextEntityId++);
            KLS_Entity e = world->createEntity(name);
            if (!e.isValid()) return;

            KLSC_Transform t;
            t.m_Translation[0] = x;
            t.m_Translation[1] = y;
            t.m_Translation[2] = z;
            t.m_Scale[0] = def->m_ModelScale.x;
            t.m_Scale[1] = def->m_ModelScale.y;
            t.m_Scale[2] = def->m_ModelScale.z;

            KLSC_TransformOffset off;
            off.m_PositionOffset[0] = def->m_ModelPositionOffset.x;
            off.m_PositionOffset[1] = def->m_ModelPositionOffset.y;
            off.m_PositionOffset[2] = def->m_ModelPositionOffset.z;
            off.m_RotationOffset[0] = def->m_ModelRotationOffset.x;
            off.m_RotationOffset[1] = def->m_ModelRotationOffset.y;
            off.m_RotationOffset[2] = def->m_ModelRotationOffset.z;
            off.m_ScaleOffset[0] = def->m_ModelScaleOffset.x;
            off.m_ScaleOffset[1] = def->m_ModelScaleOffset.y;
            off.m_ScaleOffset[2] = def->m_ModelScaleOffset.z;

            KLSC_Mesh m;
            std::string meshPath = def->m_MeshPath;
            if (!def->m_MeshPaths.empty())
            {
                const size_t idx = static_cast<size_t>(rand()) % def->m_MeshPaths.size();
                meshPath = def->m_MeshPaths[idx];
            }
            m.m_MeshAsset = GetMeshAsset(meshPath);
            m.m_MaterialAsset = m_Assets.m_SoldierMaterial;

            KLSC_ResourceNode node;
            node.m_DefId = def->m_Id;
            node.m_Type = def->m_ResourceType;
            node.m_RemainingAmount = static_cast<float>(def->m_MaxAmount);

            {
                const KLS::KLS_WorldPos resourcePos(
                    static_cast<int64_t>(std::llround(static_cast<double>(x) * KLS::COORD_SCALE)), 0,
                    static_cast<int64_t>(std::llround(static_cast<double>(z) * KLS::COORD_SCALE)));
                const KLS::KLS_AABB occ = m_OccupancyMgr->MakeFootprintBounds(
                    resourcePos, def->m_FootprintCellsX, def->m_FootprintCellsZ);

                node.m_OccupancyReservation = m_OccupancyMgr->Reserve(
                    KLS::KLS_EntityHandle(m_NextEntityId++, 1), occ, 0, 0,
                    KLS::KLS_OccupancyCategory::NavigationObstacle);
            }

            KLSC_PickBounds pb;
            pb.m_HalfExtent[0] = 1.5f;
            pb.m_HalfExtent[1] = 1.0f;
            pb.m_HalfExtent[2] = 1.5f;

            world->setComponent(e, t);
            world->setComponent(e, off);
            world->setComponent(e, m);
            world->setComponent(e, node);
            world->setComponent(e, pb);
            world->setComponent(e, KLSC_Selectable{});
            TrackEntity(e);
        }

        KLS::core::KLS_Entity Level_Game::placeBuilding(const std::string& typeName,
            const KLS::KLS_WorldPos& buildPos, uint8_t ownerId)
        {
            auto* world = getECSWorld();
            if (!world) return {};

            const KLS_BuildingDef* bdef = m_Db->GetBuildingDefByName(typeName);
            if (!bdef) return {};

            const float x = static_cast<float>(buildPos.m_x) / KLS::COORD_SCALE;
            const float z = static_cast<float>(buildPos.m_z) / KLS::COORD_SCALE;

            const KLS::KLS_AABB bounds = m_OccupancyMgr->MakeFootprintBounds(
                buildPos, bdef->m_FootprintCellsX, bdef->m_FootprintCellsZ);
            const int64_t half_x = (static_cast<int64_t>(bdef->m_SizeX) * KLS::COORD_SCALE) / 2;
            const int64_t half_z = (static_cast<int64_t>(bdef->m_SizeZ) * KLS::COORD_SCALE) / 2;

            {
                const KLS::KLS_PlacementQuery placement = MakePlacementQuery();
                const KLS::KLS_PlacementResult placementResult = placement.TestFootprint(bounds);
                if (placementResult.m_Block != KLS::KLS_PlaceBlock::None)
                {
                    KLS_WARN("placeBuilding: refusing '{}' at ({}, {}) m — blocked ({})",
                        typeName, x, z, static_cast<int>(placementResult.m_Block));
                    return {};
                }
            }

            // Charge the placing player's cost. Refund on any later failure.
            if (!m_Players.Spend(ownerId, bdef->m_Cost))
            {
                KLS_WARN("placeBuilding: player {} cannot afford '{}'", ownerId, typeName);
                return {};
            }

            float y = GetTerrainHeight(x, z);
            m_TerrainMgr->ModifyElevation(buildPos, static_cast<int32_t>(y * 1000.0f), 8.0f);

            {
                constexpr int64_t kFlattenRadiusUnits = 8 * KLS::COORD_SCALE;
                const int64_t min_tx = KLS::KLS_FloorDiv(buildPos.m_x - kFlattenRadiusUnits, KLS::TERRAIN_TILE_SIZE_UNITS);
                const int64_t max_tx = KLS::KLS_FloorDiv(buildPos.m_x + kFlattenRadiusUnits, KLS::TERRAIN_TILE_SIZE_UNITS);
                const int64_t min_tz = KLS::KLS_FloorDiv(buildPos.m_z - kFlattenRadiusUnits, KLS::TERRAIN_TILE_SIZE_UNITS);
                const int64_t max_tz = KLS::KLS_FloorDiv(buildPos.m_z + kFlattenRadiusUnits, KLS::TERRAIN_TILE_SIZE_UNITS);

                for (int64_t tz = min_tz; tz <= max_tz; ++tz)
                {
                    for (int64_t tx = min_tx; tx <= max_tx; ++tx)
                    {
                        RefreshTerrainVisual(KLS::KLS_TerrainTileCoord(
                            static_cast<int32_t>(tx), static_cast<int32_t>(tz)));
                    }
                }
            }

            std::string buildingName = typeName + "_" + std::to_string(m_NextEntityId++);
            KLS_Entity building = world->createEntity(buildingName);
            if (!building.isValid())
            {
                m_Players.Refund(ownerId, bdef->m_Cost);
                return {};
            }

            KLSC_Transform t;
            t.m_Translation[0] = x;
            t.m_Translation[1] = y;
            t.m_Translation[2] = z;
            t.m_Scale[0] = bdef->m_ModelScale.x;
            t.m_Scale[1] = bdef->m_ModelScale.y;
            t.m_Scale[2] = bdef->m_ModelScale.z;
            t.m_Rotation[0] = 0.0f;
            t.m_Rotation[1] = 0.0f;
            t.m_Rotation[2] = 0.0f;
            t.m_Rotation[3] = 1.0f;

            KLSC_Mesh m;
            m.m_MeshAsset = GetMeshAsset(bdef->m_MeshPath);
            m.m_MaterialAsset = m_Assets.m_SoldierMaterial;

            KLSC_TransformOffset off;
            off.m_PositionOffset[0] = bdef->m_ModelPositionOffset.x;
            off.m_PositionOffset[1] = bdef->m_ModelPositionOffset.y;
            off.m_PositionOffset[2] = bdef->m_ModelPositionOffset.z;
            off.m_RotationOffset[0] = bdef->m_ModelRotationOffset.x;
            off.m_RotationOffset[1] = bdef->m_ModelRotationOffset.y;
            off.m_RotationOffset[2] = bdef->m_ModelRotationOffset.z;
            off.m_ScaleOffset[0] = bdef->m_ModelScaleOffset.x;
            off.m_ScaleOffset[1] = bdef->m_ModelScaleOffset.y;
            off.m_ScaleOffset[2] = bdef->m_ModelScaleOffset.z;

            KLSC_Building b;
            b.m_DefId = bdef->m_Id;
            b.m_BuildState = (bdef->m_BuildTime > 0.0f) ? KLS_BuildingState::Site : KLS_BuildingState::Constructed;
            b.m_BuildProgress = 0.0f;
            b.m_BuildTime = bdef->m_BuildTime;

            KLSC_Health health;
            health.m_Max = static_cast<float>(bdef->m_MaxHealth);
            health.m_Current = health.m_Max;
            world->setComponent(building, health);

            KLS_CommandSystem::WriteBuildingVisualScale(b, t, off, *bdef);

            world->setComponent(building, t);
            world->setComponent(building, m);
            world->setComponent(building, off);

            b.m_OccupancyReservation = m_OccupancyMgr->Reserve(
                KLS::KLS_EntityHandle(m_NextEntityId++, 1), bounds, 0, 0,
                KLS::KLS_OccupancyCategory::NavigationObstacle);

            KLSC_PickBounds pb;
            pb.m_HalfExtent[0] = 2.0f;
            pb.m_HalfExtent[1] = 2.0f;
            pb.m_HalfExtent[2] = 2.0f;

            world->setComponent(building, b);
            world->setComponent(building, pb);
            world->setComponent(building, KLSC_PlayerOwner{ ownerId });
            world->setComponent(building, KLSC_Selectable{});

            // A "produces resource" building (Farm) is also an infinite resource node so
            // gatherers can harvest from it.
            if (bdef->m_ProducesResource != KLS_ResourceType::None)
            {
                KLSC_ResourceNode farmNode;
                farmNode.m_DefId = bdef->m_Id;
                farmNode.m_Type = bdef->m_ProducesResource;
                farmNode.m_RemainingAmount = 1e9f;
                farmNode.m_Infinite = true;
                world->setComponent(building, farmNode);
            }

            KLSC_ProductionQueue pq;
            pq.m_HasRallyPoint = true;
            pq.m_RallyPoint.m_x = buildPos.m_x + half_x + 4 * KLS::COORD_SCALE;
            pq.m_RallyPoint.m_z = buildPos.m_z + half_z + 4 * KLS::COORD_SCALE;
            world->setComponent(building, pq);

            KLS_INFO("placeBuilding: '{}' by player {} at ({}, {}) m, y={} m, rally=({}, {}) m, state={} buildTime={}",
                typeName, ownerId, x, z, y,
                static_cast<float>(pq.m_RallyPoint.m_x) / KLS::COORD_SCALE,
                static_cast<float>(pq.m_RallyPoint.m_z) / KLS::COORD_SCALE,
                static_cast<int>(b.m_BuildState), b.m_BuildTime);

            TrackEntity(building);
            return building;
        }

        void Level_Game::spawnTerrainVisuals()
        {
            auto* world = getECSWorld();
            if (!world) return;
            auto* assetMgr = getApplication()->getAssetManager();

            for (const auto& [coord, tile] : m_TerrainMgr->GetAllTiles())
            {
                if (!tile) continue;

                std::string assetName = "terrain_" + std::to_string(coord.m_x) + "_" + std::to_string(coord.m_z);
                KLS_AssetId meshAssetId = KLS::core::KLS_TerrainMeshBuilder::CreateRuntimeMeshAsset(
                    assetMgr, *tile, assetName);

                if (!meshAssetId.isValid())
                {
                    KLS_WARN("Failed to build terrain mesh for tile {0},{1}", coord.m_x, coord.m_z);
                    continue;
                }

                std::string entityName = "terrain_visual_" + std::to_string(m_NextEntityId++);
                KLS_Entity e = world->createEntity(entityName);
                if (!e.isValid()) continue;

                KLSC_Transform t;
                t.m_Translation[0] = 0.0f;
                t.m_Translation[1] = 0.0f;
                t.m_Translation[2] = 0.0f;
                t.m_Scale[0] = 1.0f; t.m_Scale[1] = 1.0f; t.m_Scale[2] = 1.0f;
                t.m_Rotation[0] = 0.0f; t.m_Rotation[1] = 0.0f; t.m_Rotation[2] = 0.0f; t.m_Rotation[3] = 1.0f;

                KLSC_Mesh m;
                m.m_MeshAsset = meshAssetId;
                m.m_MaterialAsset = m_Assets.m_SoldierMaterial;

                world->setComponent(e, t);
                world->setComponent(e, m);

                m_TerrainVisualEntities[coord] = e;
                TrackEntity(e);
            }
        }

        void Level_Game::RefreshTerrainVisual(const KLS::KLS_TerrainTileCoord& coord)
        {
            auto it = m_TerrainVisualEntities.find(coord);
            if (it == m_TerrainVisualEntities.end()) return;
            KLS_Entity entity = it->second;
            if (!entity.isValid()) return;

            auto* world = getECSWorld();
            auto* assetMgr = getApplication()->getAssetManager();
            if (!world || !assetMgr) return;

            const auto& allTiles = m_TerrainMgr->GetAllTiles();
            auto tileIt = allTiles.find(coord);
            if (tileIt == allTiles.end() || !tileIt->second) return;
            const KLS_TerrainTile* tile = tileIt->second;

            std::string assetName = "terrain_" + std::to_string(coord.m_x) + "_" + std::to_string(coord.m_z);
            KLS_AssetId newMeshAssetId = KLS::core::KLS_TerrainMeshBuilder::CreateRuntimeMeshAsset(
                assetMgr, *tile, assetName);

            if (!newMeshAssetId.isValid())
            {
                KLS_WARN("RefreshTerrainVisual: failed to rebuild mesh for tile {0},{1}", coord.m_x, coord.m_z);
                return;
            }

            KLSC_Mesh m;
            if (world->getComponent(entity, m))
            {
                const KLS_AssetId oldId = m.m_MeshAsset;
                m.m_MeshAsset = newMeshAssetId;
                world->setComponent(entity, m);
                if (oldId.isValid() && oldId != newMeshAssetId)
                {
                    assetMgr->unregisterRuntimeAsset(oldId);
                }
            }
        }

    }
}
