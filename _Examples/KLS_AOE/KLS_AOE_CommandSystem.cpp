#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_Formation.h"
#include "KLS_AOE_WorldQuery.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

// When no drop-off exists on the map, deposit to the global resource counters
// instead of stalling. For testing only — remove once a Town Center is always placed.
#define KLS_AOE_DEBUG_DEPOSIT_WITHOUT_DROPOFF 0

namespace KLS::core
{
    KLS_CommandSystem::KLS_CommandSystem() {}
    KLS_CommandSystem::~KLS_CommandSystem() {}

    void KLS_CommandSystem::Initialize(
        KLS_ECSWorld* world,
        KLS::KLS_NavigationManager* nav_mgr,
        KLS::KLS_TerrainManager* terrain_mgr,
        KLS_GameDatabase* db,
        KLS_PlayerResources* resources,
        std::function<KLS_Entity(const std::string&, float, float)> spawnUnitCallback)
    {
        m_World = world;
        m_NavMgr = nav_mgr;
        m_TerrainMgr = terrain_mgr;
        m_Db = db;
        m_Resources = resources;
        m_SpawnUnitCallback = spawnUnitCallback;
    }

    float KLS_CommandSystem::SampleTerrainHeight(float x, float z) const
    {
        if (!m_TerrainMgr) return 0.0f;
        KLS::KLS_WorldPos wp(static_cast<int64_t>(x * KLS::COORD_SCALE), 0, static_cast<int64_t>(z * KLS::COORD_SCALE));
        int32_t elevation_mm = 0;
        if (m_TerrainMgr->GetElevation(wp, elevation_mm) == KLS::KLS_TerrainQueryStatus::Available)
            return static_cast<float>(elevation_mm) / 1000.0f;
        return 0.0f;
    }

    void KLS_CommandSystem::QueueMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target_pos)
    {
        KLS_Command cmd;
        cmd.m_Type = KLS_Command::Type::Move;
        cmd.m_Entities = entities;
        cmd.m_TargetPos = target_pos;
        m_CommandQueue.push_back(cmd);
    }

    void KLS_CommandSystem::QueueGatherCommand(const std::vector<KLS_Entity>& entities, KLS_Entity resource_entity)
    {
        KLS_Command cmd;
        cmd.m_Type = KLS_Command::Type::Gather;
        cmd.m_Entities = entities;
        cmd.m_TargetResourceEntity = resource_entity;
        m_CommandQueue.push_back(cmd);
    }

    void KLS_CommandSystem::QueueStopCommand(const std::vector<KLS_Entity>& entities)
    {
        KLS_Command cmd;
        cmd.m_Type = KLS_Command::Type::Stop;
        cmd.m_Entities = entities;
        m_CommandQueue.push_back(cmd);
    }

    void KLS_CommandSystem::QueueTrainCommand(const std::vector<KLS_Entity>& entities, uint32_t unitDefId)
    {
        KLS_Command cmd;
        cmd.m_Type = KLS_Command::Type::Train;
        cmd.m_Entities = entities;
        cmd.m_TrainUnitDefId = unitDefId;
        m_CommandQueue.push_back(cmd);
    }

    void KLS_CommandSystem::Tick(float delta_time)
    {
        ProcessCommands();
        UpdateMovement(delta_time);
        UpdateGathering(delta_time);
        UpdateProduction(delta_time);
    }

    void KLS_CommandSystem::ProcessCommands()
    {
        for (const auto& cmd : m_CommandQueue)
        {
            if (cmd.m_Type == KLS_Command::Type::Move)
            {
                auto formation_positions = KLS_Formation::GenerateGridFormation(cmd.m_TargetPos, cmd.m_Entities.size(), 2.0f);
                for (size_t i = 0; i < cmd.m_Entities.size(); ++i)
                {
                    KLS_Entity entity = cmd.m_Entities[i];
                    KLSC_Unit unit;
                    KLSC_Transform transform;
                    KLSC_UnitCommand unitCmd;
                    if (m_World->getComponent(entity, unit) && m_World->getComponent(entity, transform))
                    {
                        KLS::KLS_WorldPos start(static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0, static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));
                        KLS::KLS_WorldPos destination = formation_positions[i];
                        std::vector<KLS::KLS_WorldPos> path;
                        if (m_NavMgr->FindPath(start, destination, unit.m_MoveProfile, path) == KLS::KLS_PathStatus::Success)
                        {
                            const float dest_x = static_cast<float>(destination.m_x) / KLS::COORD_SCALE;
                            const float dest_z = static_cast<float>(destination.m_z) / KLS::COORD_SCALE;
                            KLS_INFO("Move command: {} entities, {} waypoints, dest ({}, {})",cmd.m_Entities.size(), path.size(), dest_x, dest_z);

                            if (path.size() > MAX_PATH_WAYPOINTS) { KLS_WARN("Move command: path has {} waypoints, exceeding MAX_PATH_WAYPOINTS ({}); truncating.", path.size(), MAX_PATH_WAYPOINTS); }

                            unitCmd.m_State = KLS_UnitState::Moving;
                            unitCmd.m_Destination = destination;
                            unitCmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
                            for (uint32_t j = 0; j < unitCmd.m_PathLength; ++j) unitCmd.m_Path[j] = path[j];
                            // path[0] is the unit's own cell. If that is the only waypoint we are already there.
                            unitCmd.m_CurrentPathIndex = (unitCmd.m_PathLength > 1) ? 1 : unitCmd.m_PathLength;
                            m_World->setComponent(entity, unitCmd);
                        }
                        else
                        {
                            KLS_WARN("Move command: no path from ({}, {}) m to ({}, {}) m",
                                transform.m_Translation[0], transform.m_Translation[2],
                                static_cast<float>(destination.m_x) / KLS::COORD_SCALE,
                                static_cast<float>(destination.m_z) / KLS::COORD_SCALE);
                        }
                    }
                }
            }
            else if (cmd.m_Type == KLS_Command::Type::Gather)
            {
                if (!cmd.m_TargetResourceEntity.isValid()) continue;
                KLSC_Transform resTransform;
                if (!m_World->getComponent(cmd.m_TargetResourceEntity, resTransform)) continue;
                KLS::KLS_WorldPos resPos(static_cast<int64_t>(resTransform.m_Translation[0] * KLS::COORD_SCALE), 0, static_cast<int64_t>(resTransform.m_Translation[2] * KLS::COORD_SCALE));
                for (KLS_Entity entity : cmd.m_Entities)
                {
                    KLSC_Unit unit;
                    KLSC_Transform transform;
                    KLSC_UnitCommand unitCmd;
                    if (m_World->getComponent(entity, unit) && m_World->getComponent(entity, transform))
                    {
                        KLS::KLS_WorldPos start(static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0, static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));

                        // The resource node reserves its own footprint as a NavigationObstacle, so the
                        // node's centre cell is not walkable. Path to a free cell adjacent to the node instead.
                        KLS::KLS_WorldPos approach = resPos;
                        if (m_OccupancyMgr)
                        {
                            // Full nav-cell footprint (not unit radius) so the free-cell search agrees
                            // with the navigator's per-cell walkability test.
                            const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                            KLS::KLS_AABB search;
                            search.m_min = KLS::KLS_WorldPos(resPos.m_x - wr, 0, resPos.m_z - wr);
                            search.m_max = KLS::KLS_WorldPos(resPos.m_x + wr, 0, resPos.m_z + wr);

                            const auto blocked = [this](const KLS::KLS_AABB& box) -> bool
                                {
                                    if (!m_World) return false;
                                    const float min_x = static_cast<float>(box.m_min.m_x) / KLS::COORD_SCALE;
                                    const float max_x = static_cast<float>(box.m_max.m_x) / KLS::COORD_SCALE;
                                    const float min_z = static_cast<float>(box.m_min.m_z) / KLS::COORD_SCALE;
                                    const float max_z = static_cast<float>(box.m_max.m_z) / KLS::COORD_SCALE;
                                    bool b = false;
                                    m_World->forEach<KLSC_Transform, KLSC_Unit>(
                                        [&](KLS_Entity, KLSC_Transform& t, KLSC_Unit&)
                                        {
                                            if (b) return;
                                            const float x = t.m_Translation[0];
                                            const float z = t.m_Translation[2];
                                            if (x >= min_x && x <= max_x && z >= min_z && z <= max_z) b = true;
                                        });
                                    return b;
                                };

                            KLS::KLS_WorldPos found;
                            if (m_OccupancyMgr->FindNearestFreeCell(search, 6, found, blocked))
                                approach = found;
                        }

                        std::vector<KLS::KLS_WorldPos> path;
                        if (m_NavMgr->FindPath(start, approach, unit.m_MoveProfile, path) != KLS::KLS_PathStatus::Success)
                        {
                            KLS_WARN("Gather command: no path to resource approach ({}, {}) m",
                                static_cast<float>(approach.m_x) / KLS::COORD_SCALE,
                                static_cast<float>(approach.m_z) / KLS::COORD_SCALE);
                            continue;
                        }

                        if (path.size() > MAX_PATH_WAYPOINTS)
                        {
                            KLS_WARN("Gather command: path has {} waypoints, exceeding MAX_PATH_WAYPOINTS ({}); truncating.",
                                path.size(), MAX_PATH_WAYPOINTS);
                        }

                        unitCmd.m_State = KLS_UnitState::Gathering;
                        unitCmd.m_GatherPhase = KLS_GatherPhase::GoingToResource;
                        unitCmd.m_TargetResourceEntity = cmd.m_TargetResourceEntity;
                        unitCmd.m_TargetDropOffEntity = {};
                        unitCmd.m_Destination = approach;
                        unitCmd.m_GatherTimer = 0.0f;
                        unitCmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
                        for (uint32_t j = 0; j < unitCmd.m_PathLength; ++j) unitCmd.m_Path[j] = path[j];
                        unitCmd.m_CurrentPathIndex = (unitCmd.m_PathLength > 1) ? 1 : unitCmd.m_PathLength;
                        m_World->setComponent(entity, unitCmd);

						KLS_WARN("Gather command: {} waypoints to resource approach ({}, {})",
							path.size(),
							static_cast<float>(approach.m_x) / KLS::COORD_SCALE,
							static_cast<float>(approach.m_z) / KLS::COORD_SCALE);
                    }
                }
            }
            else if (cmd.m_Type == KLS_Command::Type::Stop)
            {
                for (KLS_Entity entity : cmd.m_Entities)
                {
                    KLSC_UnitCommand unitCmd;
                    if (m_World->getComponent(entity, unitCmd))
                    {
                        unitCmd.m_State = KLS_UnitState::Idle;
                        unitCmd.m_GatherPhase = KLS_GatherPhase::None;
                        unitCmd.m_PathLength = 0;
                        m_World->setComponent(entity, unitCmd);
						KLS_WARN("Stop command: entity {} stopped", static_cast<uint32_t>(entity.getWorldId()));
                    }
                }
            }
            else if (cmd.m_Type == KLS_Command::Type::Train)
            {
                for (KLS_Entity entity : cmd.m_Entities)
                {
                    KLSC_ProductionQueue pq;
                    if (m_World->getComponent(entity, pq))
                    {
                        if (pq.m_QueuedCount < KLSC_ProductionQueue::MAX_QUEUED)
                        {
                            pq.m_UnitDefIds[pq.m_QueuedCount++] = cmd.m_TrainUnitDefId;
                            m_World->setComponent(entity, pq);
							KLS_WARN("Train command: entity {} queued unit def {}", static_cast<uint32_t>(entity.getWorldId()), cmd.m_TrainUnitDefId); 
                        }
                        else
                        {
                            KLS_WARN("Production queue full.");
                        }
                    }
                }
            }
        }
        m_CommandQueue.clear();
    }

    void KLS_CommandSystem::UpdateMovement(float delta_time)
    {
        m_World->forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand>(
            [this, delta_time](KLS_Entity entity, KLSC_Unit& unit, KLSC_Transform& transform, KLSC_UnitCommand& cmd)
            {
                if (cmd.m_State != KLS_UnitState::Moving && cmd.m_State != KLS_UnitState::Gathering) return;
                if (cmd.m_PathLength == 0 || cmd.m_CurrentPathIndex >= cmd.m_PathLength)
                {
                    KLS_WARN("UpdateMovement: entity {} state {}", static_cast<uint32_t>(entity.getWorldId()), static_cast<int>(cmd.m_State));
                    if (cmd.m_State == KLS_UnitState::Moving)
                    {
                        KLS_INFO("Unit arrived at ({}, {})", transform.m_Translation[0], transform.m_Translation[2]);
                        cmd.m_State = KLS_UnitState::Idle;
                    }
                    return;
                }
                const KLS::KLS_WorldPos& targetWaypoint = cmd.m_Path[cmd.m_CurrentPathIndex];
                float targetX = static_cast<float>(targetWaypoint.m_x) / KLS::COORD_SCALE;
                float targetZ = static_cast<float>(targetWaypoint.m_z) / KLS::COORD_SCALE;
                float dx = targetX - transform.m_Translation[0];
                float dz = targetZ - transform.m_Translation[2];
                float dist = std::sqrt(dx * dx + dz * dz);
                float moveStep = unit.m_MoveSpeed * delta_time;
                if (dist <= moveStep)
                {
                    transform.m_Translation[0] = targetX;
                    transform.m_Translation[2] = targetZ;
                    cmd.m_CurrentPathIndex++;
                    if (cmd.m_CurrentPathIndex >= cmd.m_PathLength && cmd.m_State == KLS_UnitState::Moving)
                    {
                        KLS_INFO("Unit arrived at ({}, {})", transform.m_Translation[0], transform.m_Translation[2]);
                        cmd.m_State = KLS_UnitState::Idle;
                    }
                }
                else
                {
                    float ratio = moveStep / dist;
                    transform.m_Translation[0] += dx * ratio;
                    transform.m_Translation[2] += dz * ratio;
                }
                transform.m_Translation[1] = SampleTerrainHeight(transform.m_Translation[0], transform.m_Translation[2]);
                m_World->setComponent(entity, transform);
                m_World->setComponent(entity, cmd);
                KLS_WARN("moving to {} {}, {} {}", targetX, targetZ, transform.m_Translation[0], transform.m_Translation[2]);
            });
    }

    void KLS_CommandSystem::UpdateGathering(float delta_time)
    {
        if (!m_World) return;

        m_World->forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand>(
            [this, delta_time](KLS_Entity entity, KLSC_Unit& unit, KLSC_Transform& transform, KLSC_UnitCommand& cmd)
            {
                if (cmd.m_State != KLS_UnitState::Gathering) return;

                KLSC_Gatherer gatherer;
                if (!m_World->getComponent(entity, gatherer))
                {
                    cmd.m_State = KLS_UnitState::Idle;
                    cmd.m_GatherPhase = KLS_GatherPhase::None;
                    KLS_WARN("Gather command: entity {} has no gatherer component, setting state to Idle", static_cast<uint32_t>(entity.getWorldId()));
                    return;
                }

                // Sync the carry marker: visible above the unit when carrying, hidden otherwise.
                if (gatherer.m_CarryVisual.isValid())
                {
                    KLSC_Transform mt;
                    if (m_World->getComponent(gatherer.m_CarryVisual, mt))
                    {
                        const bool carrying = cmd.m_CarriedAmount > 0.01f;
                        const float s = carrying ? 0.35f : 0.0f;
                        mt.m_Translation[0] = transform.m_Translation[0];
                        mt.m_Translation[1] = transform.m_Translation[1] + 1.5f;
                        mt.m_Translation[2] = transform.m_Translation[2];
                        mt.m_Scale[0] = s; mt.m_Scale[1] = s; mt.m_Scale[2] = s;
                        m_World->setComponent(gatherer.m_CarryVisual, mt);
						KLS_WARN("Gather command: entity {} carry visual scale set to {}", static_cast<uint32_t>(entity.getWorldId()), s);
                    }
                }

                switch (cmd.m_GatherPhase)
                {
                case KLS_GatherPhase::GoingToResource:
                {
                    // Did we reach the approach cell we were given?
                    const float approach_x = static_cast<float>(cmd.m_Destination.m_x) / KLS::COORD_SCALE;
                    const float approach_z = static_cast<float>(cmd.m_Destination.m_z) / KLS::COORD_SCALE;
                    const float adx = transform.m_Translation[0] - approach_x;
                    const float adz = transform.m_Translation[2] - approach_z;
                    const float dist_to_approach = std::sqrt(adx * adx + adz * adz);

                    const bool path_done = (cmd.m_PathLength == 0) || (cmd.m_CurrentPathIndex >= cmd.m_PathLength);

                    // Still walking: path not done and not yet at the approach cell.
                    if (!path_done && dist_to_approach > 0.5f)
                        return;

                    // Sanity guard: if the path ended but we're wildly far from the resource,
                    // something went wrong — don't harvest from across the map.
                    if (cmd.m_TargetResourceEntity.isValid())
                    {
                        KLSC_Transform resT;
                        if (m_World->getComponent(cmd.m_TargetResourceEntity, resT))
                        {
                            const float rdx = transform.m_Translation[0] - resT.m_Translation[0];
                            const float rdz = transform.m_Translation[2] - resT.m_Translation[2];
                            const float dist_to_res = std::sqrt(rdx * rdx + rdz * rdz);
                            if (dist_to_res > 10.0f)
                            {
                                KLS_WARN("Gather: path ended {:.2f} m from resource — not harvesting", dist_to_res);
                                cmd.m_State = KLS_UnitState::Idle;
                                cmd.m_GatherPhase = KLS_GatherPhase::None;
                                return;
                            }
                        }
                    }

                    KLSC_ResourceNode node;
                    if (!cmd.m_TargetResourceEntity.isValid() ||
                        !m_World->getComponent(cmd.m_TargetResourceEntity, node) ||
                        node.m_RemainingAmount <= 0.0f)
                    {
                        cmd.m_State = KLS_UnitState::Idle;
                        cmd.m_GatherPhase = KLS_GatherPhase::None;
                        return;
                    }

                    cmd.m_GatherPhase = KLS_GatherPhase::Harvesting;
                    cmd.m_GatherTimer = 0.0f;
                    break;
                }
                case KLS_GatherPhase::Harvesting:
                {
                    KLSC_ResourceNode node;
                    if (!m_World->getComponent(cmd.m_TargetResourceEntity, node) || node.m_RemainingAmount <= 0.0f)
                    {
                        if (cmd.m_CarriedAmount > 0.0f)
                        {
                            KLS_INFO("Gather: node depleted, returning to drop-off with {}", cmd.m_CarriedAmount);
                            cmd.m_GatherPhase = KLS_GatherPhase::ReturningToDropOff;
                        }
                        else
                        {
                            cmd.m_State = KLS_UnitState::Idle;
                            cmd.m_GatherPhase = KLS_GatherPhase::None;
							KLS_WARN("Gather: node depleted and no resources carried, setting state to Idle");
                        }
                        return;
                    }

                    const float remaining_space = gatherer.m_CarryCapacity - cmd.m_CarriedAmount;
                    if (remaining_space <= 0.0f)
                    {
                        KLS_INFO("Gather: carry full ({}), returning to drop-off", cmd.m_CarriedAmount);
                        cmd.m_GatherPhase = KLS_GatherPhase::ReturningToDropOff;
                        return;
                    }

                    const float want = gatherer.m_GatherRate * delta_time;
                    const float take = std::min({ want, remaining_space, node.m_RemainingAmount });

                    if (take > 0.0f)
                    {
                        cmd.m_CarriedType = node.m_Type;
                        cmd.m_CarriedAmount += take;
                        node.m_RemainingAmount -= take;
                        m_World->setComponent(cmd.m_TargetResourceEntity, node);

                        cmd.m_GatherTimer += delta_time;
                        if (cmd.m_GatherTimer >= 1.0f)
                        {
                            cmd.m_GatherTimer = 0.0f;
                            KLS_INFO("Gather: carried={} nodeRemaining={}", cmd.m_CarriedAmount, node.m_RemainingAmount);
                        }

                        if (node.m_RemainingAmount <= 0.0f)
                        {
                            KLS_INFO("Gather: node depleted and destroyed");
                            if (node.m_OccupancyReservation != 0 && m_OccupancyMgr) m_OccupancyMgr->Release(node.m_OccupancyReservation);
                            m_World->destroyEntity(cmd.m_TargetResourceEntity);
                            cmd.m_TargetResourceEntity = {};
                        }
                    }

                    if (cmd.m_CarriedAmount >= gatherer.m_CarryCapacity - 0.01f ||
                        !cmd.m_TargetResourceEntity.isValid())
                    {
                        KLS_INFO("Gather: carry full or node gone ({}), returning to drop-off", cmd.m_CarriedAmount);
                        cmd.m_GatherPhase = KLS_GatherPhase::ReturningToDropOff;
                    }
                    break;
                }
                case KLS_GatherPhase::ReturningToDropOff:
                {

                    if (cmd.m_CarriedAmount <= 0.0f)
                    {
                        KLS_WARN("Gather command: entity {} has no resources to drop off, setting state to Idle", static_cast<uint32_t>(entity.getWorldId()));
                        cmd.m_State = KLS_UnitState::Idle;
                        cmd.m_GatherPhase = KLS_GatherPhase::None;
                        return;
                    }

                    KLS::KLS_WorldPos pos(
                        static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
                        static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE)
                    );

                    KLS_Entity dropOff = KLS_WorldQuery::FindNearestDropOff(
                        m_World, m_Db, pos, cmd.m_CarriedType, 200.0f);

					KLS_WARN("ReturningToDropOff: entity {} carrying {} x{} looking for drop-off near ({}, {})",
						static_cast<uint32_t>(entity.getWorldId()),
						static_cast<int>(cmd.m_CarriedType), cmd.m_CarriedAmount,
						transform.m_Translation[0], transform.m_Translation[2]);

                    if (!dropOff.isValid())
                    {
                        KLS_WARN("ReturningToDropOff: no drop-off found for type {} near ({}, {})",
                            static_cast<int>(cmd.m_CarriedType),
                            transform.m_Translation[0], transform.m_Translation[2]);

#ifdef KLS_AOE_DEBUG_DEPOSIT_WITHOUT_DROPOFF
                        if (m_Resources)
                        {
                            const int32_t amount = static_cast<int32_t>(cmd.m_CarriedAmount + 0.5f);
                            switch (cmd.m_CarriedType)
                            {
                            case KLS_ResourceType::Gold: m_Resources->m_Gold += amount; break;
                            case KLS_ResourceType::Wood: m_Resources->m_Wood += amount; break;
                            case KLS_ResourceType::Food: m_Resources->m_Food += amount; break;
                            default: break;
                            }
                            KLS_INFO("DEBUG deposit {} → Gold={} Wood={} Food={}", amount,
                                m_Resources->m_Gold, m_Resources->m_Wood, m_Resources->m_Food);
                        }
                        cmd.m_CarriedAmount = 0.0f;
                        cmd.m_CarriedType = KLS_ResourceType::None;

                        KLSC_ResourceNode node;
                        if (cmd.m_TargetResourceEntity.isValid() &&
                            m_World->getComponent(cmd.m_TargetResourceEntity, node) &&
                            node.m_RemainingAmount > 0.0f)
                        {
                            KLSC_Transform resTransform;
                            if (m_World->getComponent(cmd.m_TargetResourceEntity, resTransform))
                            {
                                KLS::KLS_WorldPos resPos(
                                    static_cast<int64_t>(resTransform.m_Translation[0] * KLS::COORD_SCALE), 0,
                                    static_cast<int64_t>(resTransform.m_Translation[2] * KLS::COORD_SCALE)
                                );
                                std::vector<KLS::KLS_WorldPos> path;
                                if (m_NavMgr->FindPath(pos, resPos, unit.m_MoveProfile, path) == KLS::KLS_PathStatus::Success)
                                {
                                    cmd.m_Destination = resPos;
                                    cmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
                                    for (uint32_t j = 0; j < cmd.m_PathLength; ++j) cmd.m_Path[j] = path[j];
                                    cmd.m_CurrentPathIndex = (cmd.m_PathLength > 1) ? 1 : cmd.m_PathLength;
                                    cmd.m_GatherPhase = KLS_GatherPhase::GoingToResource;
                                    return;
                                }
                            }
                        }
                        cmd.m_State = KLS_UnitState::Idle;
                        cmd.m_GatherPhase = KLS_GatherPhase::None;
                        return;
#endif

                        cmd.m_State = KLS_UnitState::Idle;
                        cmd.m_GatherPhase = KLS_GatherPhase::None;
                        return;
                    }

                    cmd.m_TargetDropOffEntity = dropOff;

                    KLSC_Transform dropTransform;
                    KLSC_Building dropBuilding;
                    if (!m_World->getComponent(dropOff, dropTransform) ||
                        !m_World->getComponent(dropOff, dropBuilding))
                    {
                        cmd.m_State = KLS_UnitState::Idle;
                        cmd.m_GatherPhase = KLS_GatherPhase::None;
                        return;
                    }

                    KLS::KLS_WorldPos dropPos(
                        static_cast<int64_t>(dropTransform.m_Translation[0] * KLS::COORD_SCALE), 0,
                        static_cast<int64_t>(dropTransform.m_Translation[2] * KLS::COORD_SCALE)
                    );

                    // The drop-off's origin is inside its NavigationObstacle reservation —
                    // pathing straight there fails IsWalkable. Find a free cell adjacent
                    // to the drop-off footprint and path to that.
                    const KLS::core::KLS_BuildingDef* bdef = m_Db ? m_Db->GetBuildingDef(dropBuilding.m_DefId) : nullptr;
                    const float drop_half_x_m = bdef ? (bdef->m_SizeX * 0.5f) : 2.0f;
                    const float drop_half_z_m = bdef ? (bdef->m_SizeZ * 0.5f) : 2.0f;

                    KLS::KLS_WorldPos search_center = dropPos;
                    search_center.m_x += static_cast<int64_t>((drop_half_x_m + 1.5f) * KLS::COORD_SCALE);

                    KLS::KLS_WorldPos approach;
                    bool have_approach = false;
                    if (m_OccupancyMgr)
                    {
                        // Full nav-cell footprint so the search agrees with per-cell walkability.
                        const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                        KLS::KLS_AABB footprint;
                        footprint.m_min = KLS::KLS_WorldPos(search_center.m_x - wr, 0, search_center.m_z - wr);
                        footprint.m_max = KLS::KLS_WorldPos(search_center.m_x + wr, 0, search_center.m_z + wr);

                        const auto blocked = [this](const KLS::KLS_AABB& box) -> bool
                            {
                                if (!m_World) return false;
                                const float min_x = static_cast<float>(box.m_min.m_x) / KLS::COORD_SCALE;
                                const float max_x = static_cast<float>(box.m_max.m_x) / KLS::COORD_SCALE;
                                const float min_z = static_cast<float>(box.m_min.m_z) / KLS::COORD_SCALE;
                                const float max_z = static_cast<float>(box.m_max.m_z) / KLS::COORD_SCALE;
                                bool b = false;
                                m_World->forEach<KLSC_Transform, KLSC_Unit>(
                                    [&](KLS_Entity, KLSC_Transform& t, KLSC_Unit&)
                                    {
                                        if (b) return;
                                        const float x = t.m_Translation[0];
                                        const float z = t.m_Translation[2];
                                        if (x >= min_x && x <= max_x && z >= min_z && z <= max_z) b = true;
                                    });
                                return b;
                            };

                        if (m_OccupancyMgr->FindNearestFreeCell(footprint, 8, approach, blocked))
                            have_approach = true;
                    }

                    if (!have_approach)
                    {
                        approach = search_center;
                    }

                    KLS::KLS_WorldPos start(
                        static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
                        static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE)
                    );
                    std::vector<KLS::KLS_WorldPos> path;
                    if (m_NavMgr->FindPath(start, approach, unit.m_MoveProfile, path) != KLS::KLS_PathStatus::Success)
                    {
                        KLS_WARN("ReturningToDropOff: path to drop-off approach failed");
                        cmd.m_State = KLS_UnitState::Idle;
                        cmd.m_GatherPhase = KLS_GatherPhase::None;
                        return;
                    }

                    KLS_INFO("Returning to drop-off approach ({}, {}) m (carried {} x{})",
                        static_cast<float>(approach.m_x) / KLS::COORD_SCALE,
                        static_cast<float>(approach.m_z) / KLS::COORD_SCALE,
                        static_cast<int>(cmd.m_CarriedType), cmd.m_CarriedAmount);

                    cmd.m_Destination = approach;
                    cmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
                    for (uint32_t j = 0; j < cmd.m_PathLength; ++j) cmd.m_Path[j] = path[j];
                    cmd.m_CurrentPathIndex = (cmd.m_PathLength > 1) ? 1 : cmd.m_PathLength;
                    cmd.m_GatherPhase = KLS_GatherPhase::Depositing;
                    break;
                }
                case KLS_GatherPhase::Depositing:
                {
                    if (cmd.m_PathLength == 0 || cmd.m_CurrentPathIndex < cmd.m_PathLength) return;

                    if (m_Resources)
                    {
                        const int32_t amount = static_cast<int32_t>(cmd.m_CarriedAmount + 0.5f);
                        switch (cmd.m_CarriedType)
                        {
                        case KLS_ResourceType::Gold: m_Resources->m_Gold += amount; break;
                        case KLS_ResourceType::Wood: m_Resources->m_Wood += amount; break;
                        case KLS_ResourceType::Food: m_Resources->m_Food += amount; break;
                        default: break;
                        }
                        KLS_INFO("Deposited {} → Gold={} Wood={} Food={}", amount,
                            m_Resources->m_Gold, m_Resources->m_Wood, m_Resources->m_Food);
                    }

                    cmd.m_CarriedAmount = 0.0f;
                    cmd.m_CarriedType = KLS_ResourceType::None;
                    cmd.m_TargetDropOffEntity = {};

                    KLSC_ResourceNode node;
                    if (cmd.m_TargetResourceEntity.isValid() &&
                        m_World->getComponent(cmd.m_TargetResourceEntity, node) &&
                        node.m_RemainingAmount > 0.0f)
                    {
                        KLSC_Transform resTransform;
                        if (m_World->getComponent(cmd.m_TargetResourceEntity, resTransform))
                        {
                            KLS::KLS_WorldPos resPos(
                                static_cast<int64_t>(resTransform.m_Translation[0] * KLS::COORD_SCALE), 0,
                                static_cast<int64_t>(resTransform.m_Translation[2] * KLS::COORD_SCALE)
                            );
                            KLS::KLS_WorldPos start(
                                static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
                                static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE)
                            );

                            // Path to a free cell adjacent to the node, not to the node centre
                            // (which is inside its own NavigationObstacle reservation).
                            KLS::KLS_WorldPos approach = resPos;
                            if (m_OccupancyMgr)
                            {
                                const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                                KLS::KLS_AABB search;
                                search.m_min = KLS::KLS_WorldPos(resPos.m_x - wr, 0, resPos.m_z - wr);
                                search.m_max = KLS::KLS_WorldPos(resPos.m_x + wr, 0, resPos.m_z + wr);
                                KLS::KLS_WorldPos found;
                                if (m_OccupancyMgr->FindNearestFreeCell(search, 6, found))
                                    approach = found;
                            }

                            std::vector<KLS::KLS_WorldPos> path;
                            if (m_NavMgr->FindPath(start, approach, unit.m_MoveProfile, path) == KLS::KLS_PathStatus::Success)
                            {
                                cmd.m_Destination = approach;
                                cmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
                                for (uint32_t j = 0; j < cmd.m_PathLength; ++j) cmd.m_Path[j] = path[j];
                                cmd.m_CurrentPathIndex = (cmd.m_PathLength > 1) ? 1 : cmd.m_PathLength;
                                cmd.m_GatherPhase = KLS_GatherPhase::GoingToResource;
                                return;
                            }
                        }
                    }

                    cmd.m_State = KLS_UnitState::Idle;
                    cmd.m_GatherPhase = KLS_GatherPhase::None;
                    break;
                }
                default:
                    break;
                }
            });
    }

    // Blocked-cell callback for the free-cell searches: a candidate footprint is blocked if
//  - another unit is currently standing inside it, or
//  - another unit is Moving and its destination lies inside it (so two units spawned
//    in quick succession don't both get the same rally cell as their destination).
    bool KLS_CommandSystem::IsSpawnCellBlocked(const KLS::KLS_AABB& box, KLS_Entity ignore_entity) const
    {
        if (!m_World) return false;

        const float min_x = static_cast<float>(box.m_min.m_x) / KLS::COORD_SCALE;
        const float max_x = static_cast<float>(box.m_max.m_x) / KLS::COORD_SCALE;
        const float min_z = static_cast<float>(box.m_min.m_z) / KLS::COORD_SCALE;
        const float max_z = static_cast<float>(box.m_max.m_z) / KLS::COORD_SCALE;

        bool blocked = false;

        // Units currently standing in the box.
        m_World->forEach<KLSC_Transform, KLSC_Unit>(
            [&](KLS_Entity e, KLSC_Transform& t, KLSC_Unit&)
            {
                if (blocked || e == ignore_entity) return;
                const float x = t.m_Translation[0];
                const float z = t.m_Translation[2];
                if (x >= min_x && x <= max_x && z >= min_z && z <= max_z)
                    blocked = true;
            });

        if (blocked) return true;

        // Cells that are another unit's current Move destination.
        m_World->forEach<KLSC_Transform, KLSC_UnitCommand>(
            [&](KLS_Entity e, KLSC_Transform&, KLSC_UnitCommand& c)
            {
                if (blocked || e == ignore_entity) return;
                if (c.m_State != KLS_UnitState::Moving) return;

                const float dx = static_cast<float>(c.m_Destination.m_x) / KLS::COORD_SCALE;
                const float dz = static_cast<float>(c.m_Destination.m_z) / KLS::COORD_SCALE;
                if (dx >= min_x && dx <= max_x && dz >= min_z && dz <= max_z)
                    blocked = true;
            });

        return blocked;
    }

    void KLS_CommandSystem::UpdateProduction(float delta_time)
    {
        if (!m_Db || !m_SpawnUnitCallback) return;

        struct PendingSpawn
        {
            KLS_Entity m_Entity;
            bool m_Gather = false;
            KLS_Entity m_GatherResource = {};
            KLS::KLS_WorldPos m_MoveTarget;
        };
        std::vector<PendingSpawn> pendingSpawns;

        m_World->forEach<KLSC_ProductionQueue, KLSC_Transform, KLSC_Building>(
            [this, delta_time, &pendingSpawns](KLS_Entity entity, KLSC_ProductionQueue& pq, KLSC_Transform& buildingTransform, KLSC_Building& building)
            {
                if (building.m_BuildState != KLS_BuildingState::Constructed) return;

                if (pq.m_CurrentUnitDefId == 0)
                {
                    if (pq.m_QueuedCount == 0) return;
                    pq.m_CurrentUnitDefId = pq.m_UnitDefIds[0];
                    pq.m_Progress = 0.0f;
                    for (uint8_t i = 1; i < pq.m_QueuedCount; ++i) pq.m_UnitDefIds[i - 1] = pq.m_UnitDefIds[i];
                    pq.m_QueuedCount--;
                }

                const KLS::core::KLS_UnitDef* udef = m_Db->GetUnitDef(pq.m_CurrentUnitDefId);
                if (!udef)
                {
                    pq.m_CurrentUnitDefId = 0;
                    pq.m_Progress = 0.0f;
                    return;
                }

                pq.m_Progress += delta_time;
                if (pq.m_Progress < udef->m_BuildTime) return;

                const KLS::core::KLS_BuildingDef* bdef = m_Db->GetBuildingDef(building.m_DefId);
                const float half_x_m = bdef ? (bdef->m_SizeX * 0.5f) : 2.0f;
                const float half_z_m = bdef ? (bdef->m_SizeZ * 0.5f) : 2.0f;

                // Rally point in metres (fall back to the building centre + offset if none).
                float rally_x_m, rally_z_m;
                if (pq.m_HasRallyPoint)
                {
                    rally_x_m = static_cast<float>(pq.m_RallyPoint.m_x) / KLS::COORD_SCALE;
                    rally_z_m = static_cast<float>(pq.m_RallyPoint.m_z) / KLS::COORD_SCALE;
                }
                else
                {
                    rally_x_m = buildingTransform.m_Translation[0] + half_x_m + 4.0f;
                    rally_z_m = buildingTransform.m_Translation[2] + half_z_m + 4.0f;
                }

                const float bx = buildingTransform.m_Translation[0];
                const float bz = buildingTransform.m_Translation[2];
                const float exit_margin = 1.0f;

                // Candidate exit points: one just outside each side of the footprint.
                struct ExitSide { float m_x; float m_z; };
                const ExitSide sides[4] = {
                    { bx + half_x_m + exit_margin, bz },   // east
                    { bx - half_x_m - exit_margin, bz },   // west
                    { bx, bz + half_z_m + exit_margin },   // north (+Z)
                    { bx, bz - half_z_m - exit_margin }    // south (-Z)
                };

                // The rally-facing side is the preferred one; scoring picks whichever side
                // ends up closest to the rally once the free-cell snap is applied.
                const float rally_dx = rally_x_m - bx;
                const float rally_dz = rally_z_m - bz;
                const int preferred_side = (std::abs(rally_dx) >= std::abs(rally_dz))
                    ? (rally_dx >= 0.0f ? 0 : 1)   // east / west
                    : (rally_dz >= 0.0f ? 2 : 3);  // north / south

                float spawn_x = sides[preferred_side].m_x;
                float spawn_z = sides[preferred_side].m_z;
                bool have_spawn = false;
                float best_score = std::numeric_limits<float>::max();

                if (m_OccupancyMgr)
                {
                    // Search each side for a free cell near the exit point and pick the
                    // candidate whose free cell is closest to the rally. The preferred
                    // (rally-facing) side wins ties.
                    for (int s = 0; s < 4; ++s)
                    {
                        const int64_t cx = static_cast<int64_t>(sides[s].m_x * KLS::COORD_SCALE);
                        const int64_t cz = static_cast<int64_t>(sides[s].m_z * KLS::COORD_SCALE);

                        // Full nav-cell footprint so the search agrees with per-cell walkability.
                        const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                        KLS::KLS_AABB footprint;
                        footprint.m_min = KLS::KLS_WorldPos(cx - wr, 0, cz - wr);
                        footprint.m_max = KLS::KLS_WorldPos(cx + wr, 0, cz + wr);

                        const auto isBlocked = [this](const KLS::KLS_AABB& box) -> bool
                            {
                                return IsSpawnCellBlocked(box, KLS_Entity{});
                            };

                        KLS::KLS_WorldPos found;
                        if (!m_OccupancyMgr->FindNearestFreeCell(footprint, 4, found, isBlocked))
                            continue;

                        const float fx = static_cast<float>(found.m_x) / KLS::COORD_SCALE;
                        const float fz = static_cast<float>(found.m_z) / KLS::COORD_SCALE;
                        const float dx = fx - rally_x_m;
                        const float dz = fz - rally_z_m;
                        float score = std::sqrt(dx * dx + dz * dz);
                        // Slight preference for the rally-facing side on ties.
                        if (s == preferred_side) score -= 0.5f;

                        if (score < best_score)
                        {
                            best_score = score;
                            spawn_x = fx;
                            spawn_z = fz;
                            have_spawn = true;
                        }
                    }
                }

                // If no free cell was found on any side, fall back to the raw exit point of
                // the rally-facing side. The unit is still outside the footprint, so it can
                // path out on its own.
                if (!have_spawn)
                {
                    spawn_x = sides[preferred_side].m_x;
                    spawn_z = sides[preferred_side].m_z;
                }

                KLS_Entity spawned = m_SpawnUnitCallback(udef->m_Name, spawn_x, spawn_z);
                if (!spawned.isValid())
                {
                    pq.m_CurrentUnitDefId = 0;
                    pq.m_Progress = 0.0f;
                    return;
                }

                // Destination free-cell search: nudge the rally point to the nearest cell
                // that is neither occupied nor another unit's Move destination.
                KLS::KLS_WorldPos free_center;
                free_center.m_x = static_cast<int64_t>(rally_x_m * KLS::COORD_SCALE);
                free_center.m_y = 0;
                free_center.m_z = static_cast<int64_t>(rally_z_m * KLS::COORD_SCALE);

                if (m_OccupancyMgr)
                {
                    // Full nav-cell footprint so the search agrees with per-cell walkability.
                    const int64_t r_units = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                    KLS::KLS_AABB footprint;
                    footprint.m_min = KLS::KLS_WorldPos(free_center.m_x - r_units, 0, free_center.m_z - r_units);
                    footprint.m_max = KLS::KLS_WorldPos(free_center.m_x + r_units, 0, free_center.m_z + r_units);

                    KLS::KLS_WorldPos found_center;
                    const auto isBlocked = [this, spawned](const KLS::KLS_AABB& box) -> bool
                        {
                            return IsSpawnCellBlocked(box, spawned);
                        };

                    if (m_OccupancyMgr->FindNearestFreeCell(footprint, 6, found_center, isBlocked))
                    {
                        free_center = found_center;
                    }
                }

                bool gather = false;
                KLS_Entity gatherResource = {};
                if (pq.m_RallyResourceEntity.isValid())
                {
                    KLSC_ResourceNode node;
                    if (m_World->getComponent(pq.m_RallyResourceEntity, node) && node.m_RemainingAmount > 0.0f)
                    {
                        gather = true;
                        gatherResource = pq.m_RallyResourceEntity;
                    }
                }

                pendingSpawns.push_back({ spawned, gather, gatherResource, free_center });

                pq.m_CurrentUnitDefId = 0;
                pq.m_Progress = 0.0f;
            });

        for (const auto& ps : pendingSpawns)
        {
            if (ps.m_Gather && ps.m_GatherResource.isValid())
            {
                KLS_Command gatherCmd;
                gatherCmd.m_Type = KLS_Command::Type::Gather;
                gatherCmd.m_Entities.push_back(ps.m_Entity);
                gatherCmd.m_TargetResourceEntity = ps.m_GatherResource;
                m_CommandQueue.push_back(gatherCmd);
            }
            else
            {
                KLS_Command moveCmd;
                moveCmd.m_Type = KLS_Command::Type::Move;
                moveCmd.m_Entities.push_back(ps.m_Entity);
                moveCmd.m_TargetPos = ps.m_MoveTarget;
                m_CommandQueue.push_back(moveCmd);
            }
        }
    }

}