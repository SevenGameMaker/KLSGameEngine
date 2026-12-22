#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_Formation.h"
#include "KLS_AOE_WorldQuery.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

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

    // ---------------------------------------------------------------------
    // Queue*Command — construct a payload and push it onto the issued queue.
    // ---------------------------------------------------------------------

    void KLS_CommandSystem::QueueMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target_pos, bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdMove{ entities, target_pos, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::QueueGatherCommand(const std::vector<KLS_Entity>& entities, KLS_Entity resource_entity, bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdGather{ entities, resource_entity, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::QueueStopCommand(const std::vector<KLS_Entity>& entities)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdStop{ entities };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::QueueTrainCommand(const std::vector<KLS_Entity>& entities, uint32_t unitDefId)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdTrain{ entities, unitDefId };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::QueueBuildCommand(const std::vector<KLS_Entity>& entities, KLS_Entity building_entity, bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdBuild{ entities, building_entity, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::QueuePatrolCommand(const std::vector<KLS_Entity>& entities,
        const KLS::KLS_WorldPos& point_a,
        const KLS::KLS_WorldPos& point_b,
        bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdPatrol{ entities, point_a, point_b, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::Tick(float delta_time)
    {
        ProcessCommands();
        AdvanceCommandQueues();
        UpdateMovement(delta_time);
        UpdateGathering(delta_time);
        UpdateBuilding(delta_time);
        UpdateProduction(delta_time);
    }

    // ---------------------------------------------------------------------
    // Issued-command dispatch — std::visit over the variant → per-payload
    // handler.
    // ---------------------------------------------------------------------

    void KLS_CommandSystem::ProcessCommands()
    {
        for (const auto& cmd : m_CommandQueue)
        {
            std::visit([this](const auto& payload) { HandleCommand(payload); }, cmd.m_Payload);
        }
        m_CommandQueue.clear();
    }

    // ---------------------------------------------------------------------
    // Per-payload handlers.
    // ---------------------------------------------------------------------

    void KLS_CommandSystem::HandleCommand(const KLS_CmdMove& cmd)
    {
        auto formation_positions = KLS_Formation::GenerateGridFormation(cmd.m_TargetPos, cmd.m_Entities.size(), 2.0f);
        for (size_t i = 0; i < cmd.m_Entities.size(); ++i)
        {
            KLS_Entity entity = cmd.m_Entities[i];
            KLSC_Unit unit;
            KLSC_Transform transform;
            if (!m_World->getComponent(entity, unit) || !m_World->getComponent(entity, transform))
                continue;

            if (cmd.m_Append)
            {
                KLSC_UnitCommandQueue queue;
                if (m_World->getComponent(entity, queue))
                {
                    if (queue.m_Count < KLSC_UnitCommandQueue::MAX_PENDING)
                    {
                        KLS_UnitOrder order;
                        order.m_Type = KLS_UnitOrder::Type::Move;
                        order.m_TargetPos = formation_positions[i];
                        queue.m_Pending[queue.m_Count++] = order;
                        m_World->setComponent(entity, queue);
                    }
                    else
                    {
                        KLS_WARN("Command queue full ({}), dropping Move order.", KLSC_UnitCommandQueue::MAX_PENDING);
                    }
                }
            }
            else
            {
                KLSC_UnitCommandQueue queue;
                if (m_World->getComponent(entity, queue))
                {
                    queue.m_Count = 0;
                    m_World->setComponent(entity, queue);
                }

                KLS_UnitOrder order;
                order.m_Type = KLS_UnitOrder::Type::Move;
                order.m_TargetPos = formation_positions[i];
                StartOrder(entity, order);
            }
        }
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdStop& cmd)
    {
        for (KLS_Entity entity : cmd.m_Entities)
        {
            // Stop always replaces: clear the queue, abort current (drop carried), Idle.
            KLSC_UnitCommandQueue queue;
            if (m_World->getComponent(entity, queue))
            {
                queue.m_Count = 0;
                m_World->setComponent(entity, queue);
            }

            KLSC_UnitCommand unitCmd;
            if (m_World->getComponent(entity, unitCmd))
            {
                unitCmd = KLSC_UnitCommand{};
                unitCmd.m_State = KLS_UnitState::Idle;
                m_World->setComponent(entity, unitCmd);
            }
        }
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdGather& cmd)
    {
        if (!cmd.m_TargetResourceEntity.isValid()) return;

        for (KLS_Entity entity : cmd.m_Entities)
        {
            if (cmd.m_Append)
            {
                KLSC_UnitCommandQueue queue;
                if (m_World->getComponent(entity, queue))
                {
                    if (queue.m_Count < KLSC_UnitCommandQueue::MAX_PENDING)
                    {
                        KLS_UnitOrder order;
                        order.m_Type = KLS_UnitOrder::Type::Gather;
                        order.m_TargetEntity = cmd.m_TargetResourceEntity;
                        queue.m_Pending[queue.m_Count++] = order;
                        m_World->setComponent(entity, queue);
                    }
                    else
                    {
                        KLS_WARN("Command queue full ({}), dropping Gather order.", KLSC_UnitCommandQueue::MAX_PENDING);
                    }
                }
            }
            else
            {
                KLSC_UnitCommandQueue queue;
                if (m_World->getComponent(entity, queue))
                {
                    queue.m_Count = 0;
                    m_World->setComponent(entity, queue);
                }

                KLS_UnitOrder order;
                order.m_Type = KLS_UnitOrder::Type::Gather;
                order.m_TargetEntity = cmd.m_TargetResourceEntity;
                StartOrder(entity, order);
            }
        }
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdTrain& cmd)
    {
        // Train stays a building-production queue operation — no unit order.
        for (KLS_Entity entity : cmd.m_Entities)
        {
            KLSC_ProductionQueue pq;
            KLSC_Building building;
            if (m_World->getComponent(entity, pq) && m_World->getComponent(entity, building))
            {
                if (building.m_BuildState != KLS_BuildingState::Constructed)
                {
                    KLS_WARN("Train command: building is not constructed yet.");
                    continue;
                }

                if (pq.m_QueuedCount < KLSC_ProductionQueue::MAX_QUEUED)
                {
                    pq.m_UnitDefIds[pq.m_QueuedCount++] = cmd.m_TrainUnitDefId;
                    m_World->setComponent(entity, pq);
                }
                else
                {
                    KLS_WARN("Production queue full.");
                }
            }
        }
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdBuild& cmd)
    {
        if (!cmd.m_TargetBuildingEntity.isValid()) return;

        for (KLS_Entity entity : cmd.m_Entities)
        {
            if (cmd.m_Append)
            {
                KLSC_UnitCommandQueue queue;
                if (m_World->getComponent(entity, queue))
                {
                    if (queue.m_Count < KLSC_UnitCommandQueue::MAX_PENDING)
                    {
                        KLS_UnitOrder order;
                        order.m_Type = KLS_UnitOrder::Type::Build;
                        order.m_TargetEntity = cmd.m_TargetBuildingEntity;
                        queue.m_Pending[queue.m_Count++] = order;
                        m_World->setComponent(entity, queue);
                    }
                    else
                    {
                        KLS_WARN("Command queue full ({}), dropping Build order.", KLSC_UnitCommandQueue::MAX_PENDING);
                    }
                }
            }
            else
            {
                KLSC_UnitCommandQueue queue;
                if (m_World->getComponent(entity, queue))
                {
                    queue.m_Count = 0;
                    m_World->setComponent(entity, queue);
                }

                KLS_UnitOrder order;
                order.m_Type = KLS_UnitOrder::Type::Build;
                order.m_TargetEntity = cmd.m_TargetBuildingEntity;
                StartOrder(entity, order);
            }
        }
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdPatrol& cmd)
    {
        for (KLS_Entity entity : cmd.m_Entities)
        {
            if (cmd.m_Append)
            {
                KLSC_UnitCommandQueue queue;
                if (m_World->getComponent(entity, queue))
                {
                    if (queue.m_Count < KLSC_UnitCommandQueue::MAX_PENDING)
                    {
                        KLS_UnitOrder order;
                        order.m_Type = KLS_UnitOrder::Type::Patrol;
                        order.m_TargetPos = cmd.m_PointA;
                        order.m_TargetPos2 = cmd.m_PointB;
                        queue.m_Pending[queue.m_Count++] = order;
                        m_World->setComponent(entity, queue);
                    }
                    else
                    {
                        KLS_WARN("Command queue full ({}), dropping Patrol order.", KLSC_UnitCommandQueue::MAX_PENDING);
                    }
                }
            }
            else
            {
                KLSC_UnitCommandQueue queue;
                if (m_World->getComponent(entity, queue))
                {
                    queue.m_Count = 0;
                    m_World->setComponent(entity, queue);
                }

                KLS_UnitOrder order;
                order.m_Type = KLS_UnitOrder::Type::Patrol;
                order.m_TargetPos = cmd.m_PointA;
                order.m_TargetPos2 = cmd.m_PointB;
                StartOrder(entity, order);
            }
        }
    }

    // ---------------------------------------------------------------------
    // Order starters — shared by ProcessCommands (replace) and
    // AdvanceCommandQueues (pop).
    // ---------------------------------------------------------------------

    void KLS_CommandSystem::StartOrder(KLS_Entity entity, KLS_UnitOrder& order)
    {
        KLSC_Unit unit;
        KLSC_Transform transform;
        KLSC_UnitCommand cmd;
        if (!m_World->getComponent(entity, unit) || !m_World->getComponent(entity, transform))
            return;

        // Reset the current command so the new order starts clean (drop carried, clear
        // gather/build/path state).
        cmd = KLSC_UnitCommand{};
        cmd.m_State = KLS_UnitState::Idle;

        bool started = false;
        switch (order.m_Type)
        {
        case KLS_UnitOrder::Type::Move:
            started = StartMove(cmd, unit, transform, order.m_TargetPos);
            break;
        case KLS_UnitOrder::Type::Gather:
            started = StartGoingToResource(cmd, unit, transform, order.m_TargetEntity);
            break;
        case KLS_UnitOrder::Type::Build:
            started = StartBuildOrder(cmd, unit, transform, order.m_TargetEntity);
            break;
        case KLS_UnitOrder::Type::Patrol:
            started = StartPatrol(cmd, unit, transform, order.m_TargetPos, order.m_TargetPos2);
            break;
        case KLS_UnitOrder::Type::Stop:
        default:
            started = true;
            break;
        }

        m_World->setComponent(entity, cmd);
    }

    void KLS_CommandSystem::AdvanceCommandQueues()
    {
        if (!m_World) return;

        m_World->forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand, KLSC_UnitCommandQueue>(
            [this](KLS_Entity entity, KLSC_Unit& unit, KLSC_Transform& transform, KLSC_UnitCommand& cmd, KLSC_UnitCommandQueue& queue)
            {
                if (cmd.m_State != KLS_UnitState::Idle) return;
                if (queue.m_Count == 0) return;

                KLS_UnitOrder order = queue.m_Pending[0];
                for (uint8_t i = 1; i < queue.m_Count; ++i)
                    queue.m_Pending[i - 1] = queue.m_Pending[i];
                queue.m_Count--;

                m_World->setComponent(entity, queue);

                StartOrder(entity, order);
            });
    }

    bool KLS_CommandSystem::StartMove(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
        const KLS::KLS_WorldPos& destination)
    {
        if (!m_World || !m_NavMgr) return false;

        const KLS::KLS_WorldPos start(
            static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));

        std::vector<KLS::KLS_WorldPos> path;
        if (m_NavMgr->FindPath(start, destination, unit.m_MoveProfile, path) != KLS::KLS_PathStatus::Success)
            return false;

        if (path.size() > MAX_PATH_WAYPOINTS)
            KLS_WARN("StartMove: path has {} waypoints, exceeding MAX_PATH_WAYPOINTS ({}); truncating.", path.size(), MAX_PATH_WAYPOINTS);

        cmd.m_State = KLS_UnitState::Moving;
        cmd.m_Destination = destination;
        cmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
        for (uint32_t j = 0; j < cmd.m_PathLength; ++j) cmd.m_Path[j] = path[j];
        cmd.m_CurrentPathIndex = (cmd.m_PathLength > 1) ? 1 : cmd.m_PathLength;
        return true;
    }

    bool KLS_CommandSystem::StartBuildOrder(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
        KLS_Entity buildingEntity)
    {
        if (!m_World || !m_NavMgr || !buildingEntity.isValid()) return false;

        KLSC_Transform buildingT;
        KLSC_Building building;
        if (!m_World->getComponent(buildingEntity, buildingT) ||
            !m_World->getComponent(buildingEntity, building))
            return false;

        const KLS::core::KLS_BuildingDef* bdef = m_Db ? m_Db->GetBuildingDef(building.m_DefId) : nullptr;
        if (!bdef) return false;

        const float half_x_m = bdef->m_SizeX * 0.5f;
        const float half_z_m = bdef->m_SizeZ * 0.5f;
        const float building_x = buildingT.m_Translation[0];
        const float building_z = buildingT.m_Translation[2];

        KLS::KLS_WorldPos search_center(
            static_cast<int64_t>((building_x + half_x_m + 1.5f) * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(building_z * KLS::COORD_SCALE));

        KLS::KLS_WorldPos approach = search_center;
        if (m_OccupancyMgr)
        {
            const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
            KLS::KLS_AABB footprint;
            footprint.m_min = KLS::KLS_WorldPos(search_center.m_x - wr, 0, search_center.m_z - wr);
            footprint.m_max = KLS::KLS_WorldPos(search_center.m_x + wr, 0, search_center.m_z + wr);

            const auto blocked = [this](const KLS::KLS_AABB& box) -> bool
                {
                    return IsSpawnCellBlocked(box, KLS_Entity{});
                };

            KLS::KLS_WorldPos found;
            if (m_OccupancyMgr->FindNearestFreeCell(footprint, 8, found, blocked))
                approach = found;
        }

        const KLS::KLS_WorldPos start(
            static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));

        std::vector<KLS::KLS_WorldPos> path;
        if (m_NavMgr->FindPath(start, approach, unit.m_MoveProfile, path) != KLS::KLS_PathStatus::Success)
        {
            KLS_WARN("StartBuildOrder: no path to building approach ({}, {}) m",
                static_cast<float>(approach.m_x) / KLS::COORD_SCALE,
                static_cast<float>(approach.m_z) / KLS::COORD_SCALE);
            return false;
        }

        cmd.m_State = KLS_UnitState::Building;
        cmd.m_TargetBuildingEntity = buildingEntity;
        cmd.m_Destination = approach;
        cmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
        for (uint32_t j = 0; j < cmd.m_PathLength; ++j) cmd.m_Path[j] = path[j];
        cmd.m_CurrentPathIndex = (cmd.m_PathLength > 1) ? 1 : cmd.m_PathLength;
        return true;
    }

    bool KLS_CommandSystem::StartPatrol(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
        const KLS::KLS_WorldPos& point_a, const KLS::KLS_WorldPos& point_b)
    {
        if (!m_World || !m_NavMgr) return false;

        // Start heading to A (the first click), then B, then A, ...
        if (!StartMove(cmd, unit, transform, point_a))
            return false;

        cmd.m_State = KLS_UnitState::Patrolling;
        cmd.m_PatrolPointA = point_a;
        cmd.m_PatrolPointB = point_b;
        cmd.m_PatrolHeadingToB = false;
        return true;
    }

    // ---------------------------------------------------------------------
    // Per-tick state machines.
    // ---------------------------------------------------------------------

    void KLS_CommandSystem::UpdateMovement(float delta_time)
    {
        m_World->forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand>(
            [this, delta_time](KLS_Entity entity, KLSC_Unit& unit, KLSC_Transform& transform, KLSC_UnitCommand& cmd)
            {
                if (cmd.m_State != KLS_UnitState::Moving && cmd.m_State != KLS_UnitState::Gathering
                    && cmd.m_State != KLS_UnitState::Building && cmd.m_State != KLS_UnitState::Patrolling) return;

                if (cmd.m_PathLength == 0 || cmd.m_CurrentPathIndex >= cmd.m_PathLength)
                {
                    if (cmd.m_State == KLS_UnitState::Moving)
                    {
                        KLS_INFO("Unit arrived at ({}, {})", transform.m_Translation[0], transform.m_Translation[2]);
                        cmd.m_State = KLS_UnitState::Idle;
                    }
                    else if (cmd.m_State == KLS_UnitState::Patrolling)
                    {
                        // Reached the current patrol endpoint — head to the other one.
                        const KLS::KLS_WorldPos next_point = cmd.m_PatrolHeadingToB ? cmd.m_PatrolPointA : cmd.m_PatrolPointB;
                        cmd.m_PatrolHeadingToB = !cmd.m_PatrolHeadingToB;

                        KLSC_UnitCommand nextCmd = cmd;
                        if (StartMove(nextCmd, unit, transform, next_point))
                        {
                            nextCmd.m_State = KLS_UnitState::Patrolling;
                            nextCmd.m_PatrolPointA = cmd.m_PatrolPointA;
                            nextCmd.m_PatrolPointB = cmd.m_PatrolPointB;
                            nextCmd.m_PatrolHeadingToB = cmd.m_PatrolHeadingToB;
                            m_World->setComponent(entity, nextCmd);
                        }
                        else
                        {
                            cmd.m_State = KLS_UnitState::Idle;
                            cmd.m_PatrolPointA = {};
                            cmd.m_PatrolPointB = {};
                            m_World->setComponent(entity, cmd);
                        }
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
                    }
                }

                switch (cmd.m_GatherPhase)
                {
                case KLS_GatherPhase::GoingToResource:
                {
                    KLSC_Transform resT;
                    const bool have_res =
                        cmd.m_TargetResourceEntity.isValid() &&
                        m_World->getComponent(cmd.m_TargetResourceEntity, resT);

                    float dist_to_res = std::numeric_limits<float>::max();
                    if (have_res)
                    {
                        const float dx = transform.m_Translation[0] - resT.m_Translation[0];
                        const float dz = transform.m_Translation[2] - resT.m_Translation[2];
                        dist_to_res = std::sqrt(dx * dx + dz * dz);
                    }

                    float arrive_radius = unit.m_Radius + 0.5f;
                    if (have_res)
                    {
                        KLSC_ResourceNode node;
                        if (m_World->getComponent(cmd.m_TargetResourceEntity, node))
                        {
                            const KLS::core::KLS_ResourceDef* rdef =
                                m_Db ? m_Db->GetResourceDef(node.m_DefId) : nullptr;
                            if (rdef)
                            {
                                const float half_x = rdef->m_SizeX * 0.5f;
                                const float half_z = rdef->m_SizeZ * 0.5f;
                                arrive_radius += std::max(half_x, half_z);
                            }
                        }
                    }

                    const bool path_done = (cmd.m_PathLength == 0) || (cmd.m_CurrentPathIndex >= cmd.m_PathLength);
                    if (!path_done && dist_to_res > arrive_radius)
                        return;

                    if (dist_to_res > arrive_radius)
                    {
                        KLS_WARN("Gather: path ended {:.2f} m from resource (radius {:.2f} m) — not harvesting",
                            dist_to_res, arrive_radius);
                        cmd.m_State = KLS_UnitState::Idle;
                        cmd.m_GatherPhase = KLS_GatherPhase::None;
                        return;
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
                        if (cmd.m_TargetResourceEntity.isValid())
                        {
                            KLSC_Transform resTransform;
                            KLS::KLS_WorldPos nodePos = {};
                            if (m_World->getComponent(cmd.m_TargetResourceEntity, resTransform))
                            {
                                nodePos.m_x = static_cast<int64_t>(resTransform.m_Translation[0] * KLS::COORD_SCALE);
                                nodePos.m_z = static_cast<int64_t>(resTransform.m_Translation[2] * KLS::COORD_SCALE);
                            }
                            const KLS_ResourceType nodeType = node.m_Type;

                            if (node.m_OccupancyReservation != 0 && m_OccupancyMgr)
                                m_OccupancyMgr->Release(node.m_OccupancyReservation);
                            m_World->destroyEntity(cmd.m_TargetResourceEntity);
                            cmd.m_TargetResourceEntity = {};

                            constexpr float k_GatherRetargetRadius = 15.0f;
                            KLS_Entity next = KLS_WorldQuery::FindNearestResource(m_World, nodePos, nodeType, k_GatherRetargetRadius);
                            if (next.isValid() && StartGoingToResource(cmd, unit, transform, next))
                                return;
                        }

                        if (cmd.m_CarriedAmount > 0.0f)
                        {
                            KLS_INFO("Gather: node depleted, returning to drop-off with {}", cmd.m_CarriedAmount);
                            cmd.m_GatherPhase = KLS_GatherPhase::ReturningToDropOff;
                        }
                        else
                        {
                            cmd.m_State = KLS_UnitState::Idle;
                            cmd.m_GatherPhase = KLS_GatherPhase::None;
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
                            KLS_INFO("Gather: node depleted");

                            KLSC_Transform resTransform;
                            KLS::KLS_WorldPos nodePos = {};
                            if (m_World->getComponent(cmd.m_TargetResourceEntity, resTransform))
                            {
                                nodePos.m_x = static_cast<int64_t>(resTransform.m_Translation[0] * KLS::COORD_SCALE);
                                nodePos.m_z = static_cast<int64_t>(resTransform.m_Translation[2] * KLS::COORD_SCALE);
                            }
                            const KLS_ResourceType nodeType = node.m_Type;

                            if (node.m_OccupancyReservation != 0 && m_OccupancyMgr)
                                m_OccupancyMgr->Release(node.m_OccupancyReservation);
                            m_World->destroyEntity(cmd.m_TargetResourceEntity);
                            cmd.m_TargetResourceEntity = {};

                            constexpr float k_GatherRetargetRadius = 15.0f;
                            KLS_Entity next = KLS_WorldQuery::FindNearestResource(m_World, nodePos, nodeType, k_GatherRetargetRadius);
                            if (next.isValid())
                            {
                                KLS_INFO("Gather: node depleted, retargeting to nearby node");
                                if (StartGoingToResource(cmd, unit, transform, next))
                                    return;
                            }

                            if (cmd.m_CarriedAmount > 0.0f)
                            {
                                KLS_INFO("Gather: node depleted, returning to drop-off with {}", cmd.m_CarriedAmount);
                                cmd.m_GatherPhase = KLS_GatherPhase::ReturningToDropOff;
                                return;
                            }

                            cmd.m_State = KLS_UnitState::Idle;
                            cmd.m_GatherPhase = KLS_GatherPhase::None;
                            return;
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

                    if (!dropOff.isValid())
                    {
                        KLS_WARN("ReturningToDropOff: no drop-off found for type {} near ({}, {})",
                            static_cast<int>(cmd.m_CarriedType),
                            transform.m_Translation[0], transform.m_Translation[2]);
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

                    const KLS::core::KLS_BuildingDef* bdef = m_Db ? m_Db->GetBuildingDef(dropBuilding.m_DefId) : nullptr;
                    const float drop_half_x_m = bdef ? (bdef->m_SizeX * 0.5f) : 2.0f;
                    const float drop_half_z_m = bdef ? (bdef->m_SizeZ * 0.5f) : 2.0f;

                    KLS::KLS_WorldPos search_center = dropPos;
                    search_center.m_x += static_cast<int64_t>((drop_half_x_m + 1.5f) * KLS::COORD_SCALE);

                    KLS::KLS_WorldPos approach;
                    bool have_approach = false;
                    if (m_OccupancyMgr)
                    {
                        const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                        KLS::KLS_AABB footprint;
                        footprint.m_min = KLS::KLS_WorldPos(search_center.m_x - wr, 0, search_center.m_z - wr);
                        footprint.m_max = KLS::KLS_WorldPos(search_center.m_x + wr, 0, search_center.m_z + wr);

                        const auto blocked = [this](const KLS::KLS_AABB& box) -> bool
                            {
                                return IsSpawnCellBlocked(box, KLS_Entity{});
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
                        if (StartGoingToResource(cmd, unit, transform, cmd.m_TargetResourceEntity))
                            return;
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

    void KLS_CommandSystem::UpdateBuilding(float delta_time)
    {
        if (!m_World || !m_Db) return;

        m_World->forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand>(
            [this, delta_time](KLS_Entity entity, KLSC_Unit& unit, KLSC_Transform& transform, KLSC_UnitCommand& cmd)
            {
                if (cmd.m_State != KLS_UnitState::Building) return;
                if (!cmd.m_TargetBuildingEntity.isValid())
                {
                    cmd.m_State = KLS_UnitState::Idle;
                    return;
                }

                KLSC_Transform buildingT;
                KLSC_Building building;
                if (!m_World->getComponent(cmd.m_TargetBuildingEntity, buildingT) ||
                    !m_World->getComponent(cmd.m_TargetBuildingEntity, building))
                {
                    cmd.m_State = KLS_UnitState::Idle;
                    cmd.m_TargetBuildingEntity = {};
                    return;
                }

                const KLS::core::KLS_BuildingDef* bdef = m_Db->GetBuildingDef(building.m_DefId);
                if (!bdef)
                {
                    cmd.m_State = KLS_UnitState::Idle;
                    cmd.m_TargetBuildingEntity = {};
                    return;
                }

                const bool path_done = (cmd.m_PathLength == 0) || (cmd.m_CurrentPathIndex >= cmd.m_PathLength);
                if (!path_done)
                    return;

                const float half_x_m = bdef->m_SizeX * 0.5f;
                const float half_z_m = bdef->m_SizeZ * 0.5f;
                const float reach = std::max(half_x_m, half_z_m) + unit.m_Radius + 1.5f;

                const float dx = transform.m_Translation[0] - buildingT.m_Translation[0];
                const float dz = transform.m_Translation[2] - buildingT.m_Translation[2];
                const float dist_to_building = std::sqrt(dx * dx + dz * dz);

                if (dist_to_building > reach)
                {
                    KLS::KLS_WorldPos search_center(
                        static_cast<int64_t>((buildingT.m_Translation[0] + half_x_m + 1.5f) * KLS::COORD_SCALE), 0,
                        static_cast<int64_t>(buildingT.m_Translation[2] * KLS::COORD_SCALE));

                    KLS::KLS_WorldPos approach = search_center;
                    if (m_OccupancyMgr)
                    {
                        const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                        KLS::KLS_AABB footprint;
                        footprint.m_min = KLS::KLS_WorldPos(search_center.m_x - wr, 0, search_center.m_z - wr);
                        footprint.m_max = KLS::KLS_WorldPos(search_center.m_x + wr, 0, search_center.m_z + wr);
                        KLS::KLS_WorldPos found;
                        if (m_OccupancyMgr->FindNearestFreeCell(footprint, 8, found))
                            approach = found;
                    }

                    KLS::KLS_WorldPos start(
                        static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
                        static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));

                    std::vector<KLS::KLS_WorldPos> path;
                    if (m_NavMgr->FindPath(start, approach, unit.m_MoveProfile, path) == KLS::KLS_PathStatus::Success)
                    {
                        cmd.m_Destination = approach;
                        cmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
                        for (uint32_t j = 0; j < cmd.m_PathLength; ++j) cmd.m_Path[j] = path[j];
                        cmd.m_CurrentPathIndex = (cmd.m_PathLength > 1) ? 1 : cmd.m_PathLength;
                        m_World->setComponent(entity, cmd);
                        return;
                    }

                    cmd.m_State = KLS_UnitState::Idle;
                    cmd.m_TargetBuildingEntity = {};
                    m_World->setComponent(entity, cmd);
                    return;
                }

                if (building.m_BuildState == KLS_BuildingState::Site)
                    building.m_BuildState = KLS_BuildingState::UnderConstruction;

                if (building.m_BuildState == KLS_BuildingState::UnderConstruction)
                {
                    const float build_time = std::max(building.m_BuildTime, 0.001f);
                    building.m_BuildProgress += delta_time / build_time;

                    if (building.m_BuildProgress >= 1.0f)
                    {
                        building.m_BuildProgress = 1.0f;
                        building.m_BuildState = KLS_BuildingState::Constructed;
                    }

                    WriteBuildingVisualScale(building, buildingT, *bdef);
                    m_World->setComponent(cmd.m_TargetBuildingEntity, building);
                    m_World->setComponent(cmd.m_TargetBuildingEntity, buildingT);
                }

                if (building.m_BuildState == KLS_BuildingState::Constructed)
                {
                    cmd.m_State = KLS_UnitState::Idle;
                    cmd.m_TargetBuildingEntity = {};
                    m_World->setComponent(entity, cmd);
                }
            });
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

                struct ExitSide { float m_x; float m_z; };
                const ExitSide sides[4] = {
                    { bx + half_x_m + exit_margin, bz },
                    { bx - half_x_m - exit_margin, bz },
                    { bx, bz + half_z_m + exit_margin },
                    { bx, bz - half_z_m - exit_margin }
                };

                const float rally_dx = rally_x_m - bx;
                const float rally_dz = rally_z_m - bz;
                const int preferred_side = (std::abs(rally_dx) >= std::abs(rally_dz))
                    ? (rally_dx >= 0.0f ? 0 : 1)
                    : (rally_dz >= 0.0f ? 2 : 3);

                float spawn_x = sides[preferred_side].m_x;
                float spawn_z = sides[preferred_side].m_z;
                bool have_spawn = false;
                float best_score = std::numeric_limits<float>::max();

                if (m_OccupancyMgr)
                {
                    for (int s = 0; s < 4; ++s)
                    {
                        const int64_t cx = static_cast<int64_t>(sides[s].m_x * KLS::COORD_SCALE);
                        const int64_t cz = static_cast<int64_t>(sides[s].m_z * KLS::COORD_SCALE);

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

                KLS::KLS_WorldPos free_center;
                free_center.m_x = static_cast<int64_t>(rally_x_m * KLS::COORD_SCALE);
                free_center.m_y = 0;
                free_center.m_z = static_cast<int64_t>(rally_z_m * KLS::COORD_SCALE);

                if (m_OccupancyMgr)
                {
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
                QueueGatherCommand({ ps.m_Entity }, ps.m_GatherResource, false);
            }
            else
            {
                QueueMoveCommand({ ps.m_Entity }, ps.m_MoveTarget, false);
            }
        }
    }

    void KLS_CommandSystem::WriteBuildingVisualScale(KLSC_Building& b, KLSC_Transform& t, const KLS_BuildingDef& bdef)
    {
        float fraction = 1.0f;
        switch (b.m_BuildState)
        {
        case KLS_BuildingState::Site:
            fraction = k_SiteScaleFraction;
            break;
        case KLS_BuildingState::UnderConstruction:
            fraction = k_ConstructStartFraction
                + (1.0f - k_ConstructStartFraction) * std::clamp(b.m_BuildProgress, 0.0f, 1.0f);
            break;
        case KLS_BuildingState::Constructed:
        default:
            fraction = 1.0f;
            break;
        }

        const float s = bdef.m_ModelScale * fraction;
        t.m_Scale[0] = s;
        t.m_Scale[1] = s;
        t.m_Scale[2] = s;
    }

    bool KLS_CommandSystem::IsSpawnCellBlocked(const KLS::KLS_AABB& box, KLS_Entity ignore_entity) const
    {
        if (!m_World) return false;

        const float min_x = static_cast<float>(box.m_min.m_x) / KLS::COORD_SCALE;
        const float max_x = static_cast<float>(box.m_max.m_x) / KLS::COORD_SCALE;
        const float min_z = static_cast<float>(box.m_min.m_z) / KLS::COORD_SCALE;
        const float max_z = static_cast<float>(box.m_max.m_z) / KLS::COORD_SCALE;

        bool blocked = false;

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

    bool KLS_CommandSystem::StartGoingToResource(KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
        const KLSC_Transform& transform, KLS_Entity resourceEntity)
    {
        if (!m_World || !m_NavMgr || !resourceEntity.isValid()) return false;

        KLSC_Transform resTransform;
        if (!m_World->getComponent(resourceEntity, resTransform)) return false;

        const KLS::KLS_WorldPos resPos(
            static_cast<int64_t>(resTransform.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(resTransform.m_Translation[2] * KLS::COORD_SCALE));

        KLS::KLS_WorldPos approach = resPos;
        if (m_OccupancyMgr)
        {
            const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
            KLS::KLS_AABB search;
            search.m_min = KLS::KLS_WorldPos(resPos.m_x - wr, 0, resPos.m_z - wr);
            search.m_max = KLS::KLS_WorldPos(resPos.m_x + wr, 0, resPos.m_z + wr);

            const auto blocked = [this](const KLS::KLS_AABB& box) -> bool
                {
                    return IsSpawnCellBlocked(box, KLS_Entity{});
                };

            KLS::KLS_WorldPos found;
            if (m_OccupancyMgr->FindNearestFreeCell(search, 6, found, blocked))
                approach = found;
        }

        KLS::KLS_WorldPos start(
            static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));

        std::vector<KLS::KLS_WorldPos> path;
        if (m_NavMgr->FindPath(start, approach, unit.m_MoveProfile, path) != KLS::KLS_PathStatus::Success)
            return false;

        cmd.m_State = KLS_UnitState::Gathering;
        cmd.m_GatherPhase = KLS_GatherPhase::GoingToResource;
        cmd.m_TargetResourceEntity = resourceEntity;
        cmd.m_TargetDropOffEntity = {};
        cmd.m_Destination = approach;
        cmd.m_GatherTimer = 0.0f;
        cmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
        for (uint32_t j = 0; j < cmd.m_PathLength; ++j) cmd.m_Path[j] = path[j];
        cmd.m_CurrentPathIndex = (cmd.m_PathLength > 1) ? 1 : cmd.m_PathLength;
        return true;
    }
}