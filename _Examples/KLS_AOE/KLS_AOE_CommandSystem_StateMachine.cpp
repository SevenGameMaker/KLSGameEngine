#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_WorldQuery.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace KLS::core
{
    KLS_CommandSystem::KLS_CommandSystem() = default;
    KLS_CommandSystem::~KLS_CommandSystem() = default;

    void KLS_CommandSystem::Initialize(KLS_ECSWorld* world, KLS::KLS_NavigationManager* nav_mgr,
        KLS::KLS_TerrainManager* terrain_mgr, KLS_GameDatabase* db,
        KLS_AOE_PlayerManager* players, SpawnUnitCallback spawnUnitCallback)
    {
        m_World = world; m_NavMgr = nav_mgr; m_TerrainMgr = terrain_mgr;
        m_Db = db; m_Players = players; m_SpawnUnitCallback = std::move(spawnUnitCallback);
    }

    bool KLS_CommandSystem::PushStack(KLS_Entity e, const KLS_UnitOrder& order, bool clearFirst)
    {
        if (!m_World) return false;
        KLSC_UnitCommandStack stack;
        if (!m_World->getComponent(e, stack)) return false;
        if (clearFirst)
        {
            stack.m_Count = 0;
            KLSC_UnitCommand active;
            if (m_World->getComponent(e, active))
            {
                FinishOrder(active);
                m_World->setComponent(e, active);
            }
        }
        if (stack.m_Count >= KLSC_UnitCommandStack::MAX_DEPTH)
        {
            KLS_WARN("PushStack: order queue full for entity {}", e.getWorldId());
            return false;
        }
        stack.m_Pending[stack.m_Count++] = order;
        return m_World->setComponent(e, stack);
    }

    bool KLS_CommandSystem::PopStack(KLS_Entity e, KLS_UnitOrder* out)
    {
        if (!m_World) return false;
        KLSC_UnitCommandStack stack;
        if (!m_World->getComponent(e, stack) || stack.m_Count == 0) return false;
        const KLS_UnitOrder order = stack.m_Pending[0];
        for (uint8_t i = 1; i < stack.m_Count; ++i) stack.m_Pending[i - 1] = stack.m_Pending[i];
        --stack.m_Count;
        m_World->setComponent(e, stack);
        if (out) *out = order;
        return true;
    }

    void KLS_CommandSystem::ClearStack(KLS_Entity e)
    {
        if (!m_World) return;
        KLSC_UnitCommandStack stack;
        if (m_World->getComponent(e, stack)) { stack.m_Count = 0; m_World->setComponent(e, stack); }
    }

    void KLS_CommandSystem::InterruptCurrent(KLS_Entity e)
    {
        if (!m_World) return;
        KLSC_UnitCommand cmd;
        if (m_World->getComponent(e, cmd)) { FinishOrder(cmd); m_World->setComponent(e, cmd); }
    }

    void KLS_CommandSystem::Tick(float delta_time)
    {
        if (!m_World) return;
        const float dt = std::max(0.0f, delta_time);
        ProcessCommands();
        AdvanceCommandStacks();
        UpdateUnits(dt);
        UpdateProduction(dt);
        SweepDeadEntities();
    }

    void KLS_CommandSystem::ProcessCommands()
    {
        for (const auto& cmd : m_CommandQueue)
            std::visit([this](const auto& payload) { HandleCommand(payload); }, cmd.m_Payload);
        m_CommandQueue.clear();
    }

    void KLS_CommandSystem::AdvanceCommandStacks()
    {
        if (!m_World) return;
        m_World->forEach<KLSC_Unit, KLSC_UnitCommand, KLSC_UnitCommandStack>(
            [this](KLS_Entity e, KLSC_Unit&, KLSC_UnitCommand& cmd, KLSC_UnitCommandStack& stack)
            {
                if (cmd.m_HasOrder || stack.m_Count == 0) return;
                const KLS_UnitOrder order = stack.m_Pending[0];
                for (uint8_t i = 1; i < stack.m_Count; ++i) stack.m_Pending[i - 1] = stack.m_Pending[i];
                --stack.m_Count;
                m_World->setComponent(e, stack);
                BeginOrder(e, cmd, order);
                m_World->setComponent(e, cmd);
            });
    }

    void KLS_CommandSystem::BeginOrder(KLS_Entity, KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        cmd.m_CurrentOrder = order;
        cmd.m_HasOrder = true;
        cmd.m_AutoAttack = false;
        cmd.m_IsMoving = false;
        cmd.m_PathLength = 0;
        cmd.m_CurrentPathIndex = 0;
        cmd.m_TargetDropOffEntity = {};
        cmd.m_Timer = 0.0f;
        cmd.m_RetryTimer = 0.0f;
        cmd.m_TargetEntity = order.m_TargetEntity;
        switch (order.m_Type)
        {
        case KLS_UnitOrder::Type::Move: cmd.m_State = KLS_UnitState::Move; break;
        case KLS_UnitOrder::Type::Attack: cmd.m_State = KLS_UnitState::Attack; break;
        case KLS_UnitOrder::Type::Gather: cmd.m_State = KLS_UnitState::Gather; break;
        case KLS_UnitOrder::Type::Build: cmd.m_State = KLS_UnitState::Build; break;
        case KLS_UnitOrder::Type::Patrol: cmd.m_State = KLS_UnitState::Patrol; break;
        case KLS_UnitOrder::Type::AttackMove: cmd.m_State = KLS_UnitState::AttackMove; break;
        case KLS_UnitOrder::Type::Stop: FinishOrder(cmd); break;
        }
    }

    void KLS_CommandSystem::UpdateUnits(float delta_time)
    {
        if (!m_World) return;
        m_World->forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand>(
            [this, delta_time](KLS_Entity e, KLSC_Unit& unit, KLSC_Transform& transform, KLSC_UnitCommand& cmd)
            {
                if (!cmd.m_HasOrder) UpdateIdle(e, cmd);
                else UpdateOrder(e, cmd, delta_time);
                m_World->setComponent(e, cmd);
            });
    }

    void KLS_CommandSystem::UpdateIdle(KLS_Entity e, KLSC_UnitCommand& cmd)
    {
        if (!m_World || !m_Db) return;
        KLSC_Unit unit;
        if (!m_World->getComponent(e, unit)) return;
        const KLS_UnitDef* def = m_Db->GetUnitDef(unit.m_DefId);
        if (!def || def->m_AttackRange <= 0.0f) return;
        KLS_UnitStance stance = KLS_UnitStance::Defensive;
        if (KLSC_Stance s; m_World->getComponent(e, s)) stance = s.m_Stance;
        if (stance == KLS_UnitStance::NoAttack || stance == KLS_UnitStance::StandGround) return;
        const float radius = stance == KLS_UnitStance::Defensive ? def->m_AttackRange : def->EffectiveAggroRadius();
        const KLS_Entity target = FindNearestHostile(e, GetOwnerId(e), radius);
        if (!target.isValid()) return;
        cmd.m_CurrentOrder = {};
        cmd.m_CurrentOrder.m_Type = KLS_UnitOrder::Type::Attack;
        cmd.m_CurrentOrder.m_TargetEntity = target;
        cmd.m_TargetEntity = target;
        cmd.m_HasOrder = true;
        cmd.m_AutoAttack = true;
        cmd.m_State = KLS_UnitState::Attack;
        cmd.m_Timer = 0.0f;
    }

    void KLS_CommandSystem::UpdateOrder(KLS_Entity e, KLSC_UnitCommand& cmd, float dt)
    {
        KLSC_Unit unit; KLSC_Transform transform;
        if (!m_World->getComponent(e, unit) || !m_World->getComponent(e, transform)) { FinishOrder(cmd); return; }
        switch (cmd.m_CurrentOrder.m_Type)
        {
        case KLS_UnitOrder::Type::Move: UpdateMove(e, cmd, unit, transform, dt); break;
        case KLS_UnitOrder::Type::Attack: UpdateAttack(e, cmd, unit, transform, dt); break;
        case KLS_UnitOrder::Type::Gather: UpdateGather(e, cmd, unit, transform, dt); break;
        case KLS_UnitOrder::Type::Build: UpdateBuild(e, cmd, unit, transform, dt); break;
        case KLS_UnitOrder::Type::Patrol: UpdatePatrol(e, cmd, unit, transform, dt); break;
        case KLS_UnitOrder::Type::AttackMove: UpdateAttackMove(e, cmd, unit, transform, dt); break;
        case KLS_UnitOrder::Type::Stop: FinishOrder(cmd); break;
        }
    }

    void KLS_CommandSystem::UpdateMove(KLS_Entity e, KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
        const KLSC_Transform& transform, float dt)
    {
        const MoveResult result = MoveToward(e, cmd, unit, transform, cmd.m_CurrentOrder.m_TargetPos, dt);
        if (result == MoveResult::Arrived || result == MoveResult::Failed) FinishOrder(cmd);
    }

    void KLS_CommandSystem::UpdateAttack(KLS_Entity e, KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
        const KLSC_Transform& transform, float dt)
    {
        KLSC_Transform targetT; KLSC_Health targetH;
        if (!cmd.m_TargetEntity.isValid() || !m_World->getComponent(cmd.m_TargetEntity, targetT) ||
            !m_World->getComponent(cmd.m_TargetEntity, targetH) || targetH.m_Current <= 0.0f ||
            (!cmd.m_AutoAttack && !IsHostile(e, cmd.m_TargetEntity)))
        {
            if (cmd.m_CurrentOrder.m_Type == KLS_UnitOrder::Type::AttackMove)
            { cmd.m_TargetEntity = {}; cmd.m_IsMoving = false; cmd.m_PathLength = 0; cmd.m_State = KLS_UnitState::AttackMove; }
            else FinishOrder(cmd);
            return;
        }
        const KLS_UnitDef* def = m_Db ? m_Db->GetUnitDef(unit.m_DefId) : nullptr;
        if (!def || def->m_AttackRange <= 0.0f) { FinishOrder(cmd); return; }
        const float edgeDistance = std::max(0.0f, DistanceMeters(transform, targetT) - TargetHalfExtent(cmd.m_TargetEntity));
        if (edgeDistance > def->m_AttackRange)
        {
            if (cmd.m_IsMoving)
            {
                const MoveResult result = AdvanceMove(e, cmd, unit, transform, dt);
                if (result == MoveResult::Arrived) { cmd.m_IsMoving = false; cmd.m_State = KLS_UnitState::Attack; }
                else if (result == MoveResult::Failed)
                {
                    if (cmd.m_CurrentOrder.m_Type == KLS_UnitOrder::Type::AttackMove)
                    { cmd.m_IsMoving = false; cmd.m_State = KLS_UnitState::AttackMove; }
                    else FinishOrder(cmd);
                }
                return;
            }
            const KLS::KLS_WorldPos targetPos(static_cast<int64_t>(targetT.m_Translation[0] * KLS::COORD_SCALE), 0,
                static_cast<int64_t>(targetT.m_Translation[2] * KLS::COORD_SCALE));
            const auto desired = ComputeApproachPoint(targetPos, TargetHalfExtent(cmd.m_TargetEntity), transform,
                std::max(0.25f, def->m_AttackRange * 0.75f));
            const MoveResult result = MoveToward(e, cmd, unit, transform, FindNearestFreeApproach(desired, 6, e), dt);
            if (result == MoveResult::Failed)
            {
                if (cmd.m_CurrentOrder.m_Type == KLS_UnitOrder::Type::AttackMove) cmd.m_State = KLS_UnitState::AttackMove;
                else FinishOrder(cmd);
            }
            return;
        }
        cmd.m_IsMoving = false; cmd.m_PathLength = 0; cmd.m_State = KLS_UnitState::Attack;
        cmd.m_Timer += dt;
        const float interval = def->m_AttackRate > 0.0f ? 1.0f / def->m_AttackRate : 1.0f;
        if (cmd.m_Timer >= interval) { cmd.m_Timer -= interval; targetH.m_Current -= def->m_AttackDamage; m_World->setComponent(cmd.m_TargetEntity, targetH); }
    }

    void KLS_CommandSystem::UpdateAttackMove(KLS_Entity e, KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
        const KLSC_Transform& transform, float dt)
    {
        const KLS_UnitDef* def = m_Db ? m_Db->GetUnitDef(unit.m_DefId) : nullptr;
        if (cmd.m_TargetEntity.isValid())
        {
            UpdateAttack(e, cmd, unit, transform, dt);
            return;
        }
        if (def && def->m_AttackRange > 0.0f)
        {
            const KLS_Entity target = FindNearestHostile(e, GetOwnerId(e), def->EffectiveAggroRadius());
            if (target.isValid())
            {
                cmd.m_TargetEntity = target; cmd.m_Timer = 0.0f; cmd.m_IsMoving = false;
                cmd.m_PathLength = 0; cmd.m_State = KLS_UnitState::Attack;
                UpdateAttack(e, cmd, unit, transform, dt);
                return;
            }
        }
        const MoveResult result = MoveToward(e, cmd, unit, transform, cmd.m_CurrentOrder.m_TargetPos, dt);
        if (result == MoveResult::Arrived || result == MoveResult::Failed) FinishOrder(cmd);
        else if (cmd.m_IsMoving) cmd.m_State = KLS_UnitState::AttackMove;
    }

    void KLS_CommandSystem::UpdateGather(KLS_Entity e, KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
        const KLSC_Transform& transform, float dt)
    {
        KLSC_Gatherer gatherer;
        if (!m_World->getComponent(e, gatherer)) { FinishOrder(cmd); return; }
        KLSC_ResourceNode node; KLSC_Transform resourceT;
        const bool hasNode = cmd.m_TargetEntity.isValid() && m_World->getComponent(cmd.m_TargetEntity, node) &&
            m_World->getComponent(cmd.m_TargetEntity, resourceT);
        if (cmd.m_CarriedAmount > 0.01f)
        {
            const KLS::KLS_WorldPos here(static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
                static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));
            if (!cmd.m_TargetDropOffEntity.isValid())
                cmd.m_TargetDropOffEntity = KLS_WorldQuery::FindNearestDropOff(m_World, m_Db, here, cmd.m_CarriedType, 200.0f);
            KLSC_Transform dropT; KLSC_Building dropB;
            if (!cmd.m_TargetDropOffEntity.isValid() || !m_World->getComponent(cmd.m_TargetDropOffEntity, dropT) ||
                !m_World->getComponent(cmd.m_TargetDropOffEntity, dropB) || dropB.m_BuildState != KLS_BuildingState::Constructed)
            { cmd.m_TargetDropOffEntity = {}; FinishOrder(cmd); return; }
            const KLS_BuildingDef* bdef = m_Db ? m_Db->GetBuildingDef(dropB.m_DefId) : nullptr;
            const float half = bdef ? std::max(bdef->m_SizeX, bdef->m_SizeZ) * 0.5f : 2.0f;
            if (DistanceMeters(transform, dropT) > half + unit.m_Radius + 1.5f)
            {
                const auto dropPos = KLS::KLS_WorldPos(static_cast<int64_t>(dropT.m_Translation[0] * KLS::COORD_SCALE), 0,
                    static_cast<int64_t>(dropT.m_Translation[2] * KLS::COORD_SCALE));
                const auto desired = ComputeApproachPoint(dropPos, half, transform, unit.m_Radius + 1.0f);
                const MoveResult result = MoveToward(e, cmd, unit, transform, FindNearestFreeApproach(desired, 8, e), dt);
                if (result == MoveResult::Failed) { cmd.m_TargetDropOffEntity = {}; FinishOrder(cmd); }
                return;
            }
            cmd.m_IsMoving = false; cmd.m_State = KLS_UnitState::Deposit;
            if (auto* player = m_Players ? m_Players->GetPlayer(GetOwnerId(e)) : nullptr)
            {
                const int32_t amount = static_cast<int32_t>(cmd.m_CarriedAmount + 0.5f);
                switch (cmd.m_CarriedType)
                {
                case KLS_ResourceType::Gold: player->m_Resources.m_Gold += amount; break;
                case KLS_ResourceType::Wood: player->m_Resources.m_Wood += amount; break;
                case KLS_ResourceType::Food: player->m_Resources.m_Food += amount; break;
                default: break;
                }
            }
            cmd.m_CarriedAmount = 0.0f; cmd.m_CarriedType = KLS_ResourceType::None; cmd.m_TargetDropOffEntity = {};
            if (!hasNode || (!node.m_Infinite && node.m_RemainingAmount <= 0.0f)) FinishOrder(cmd);
            else { cmd.m_State = KLS_UnitState::Gather; cmd.m_IsMoving = false; }
            return;
        }
        if (!hasNode || (!node.m_Infinite && node.m_RemainingAmount <= 0.0f)) { FinishOrder(cmd); return; }
        const KLS_ResourceDef* rdef = m_Db ? m_Db->GetResourceDef(node.m_DefId) : nullptr;
        const float half = rdef ? std::max(rdef->m_SizeX, rdef->m_SizeZ) * 0.5f : 0.5f;
        if (DistanceMeters(transform, resourceT) > half + unit.m_Radius + 1.5f)
        {
            const auto resourcePos = KLS::KLS_WorldPos(static_cast<int64_t>(resourceT.m_Translation[0] * KLS::COORD_SCALE), 0,
                static_cast<int64_t>(resourceT.m_Translation[2] * KLS::COORD_SCALE));
            const auto desired = ComputeApproachPoint(resourcePos, half, transform, unit.m_Radius + 1.0f);
            const MoveResult result = MoveToward(e, cmd, unit, transform, FindNearestFreeApproach(desired, 6, e), dt);
            if (result == MoveResult::Failed) FinishOrder(cmd);
            return;
        }
        cmd.m_IsMoving = false;
        UpdateHarvest(e, cmd, dt);
    }

    void KLS_CommandSystem::UpdateHarvest(KLS_Entity e, KLSC_UnitCommand& cmd, float dt)
    {
        KLSC_Gatherer gatherer; KLSC_ResourceNode node;
        if (!m_World->getComponent(e, gatherer) || !m_World->getComponent(cmd.m_TargetEntity, node)) { FinishOrder(cmd); return; }
        if (!node.m_Infinite && node.m_RemainingAmount <= 0.0f)
        { if (cmd.m_CarriedAmount <= 0.01f) FinishOrder(cmd); else cmd.m_State = KLS_UnitState::Gather; return; }
        const float room = gatherer.m_CarryCapacity - cmd.m_CarriedAmount;
        if (room <= 0.001f) { cmd.m_State = KLS_UnitState::Gather; return; }
        const float take = node.m_Infinite ? std::min(gatherer.m_GatherRate * dt, room) :
            std::min({ gatherer.m_GatherRate * dt, room, node.m_RemainingAmount });
        if (take > 0.0f)
        {
            cmd.m_CarriedType = node.m_Type; cmd.m_CarriedAmount += take;
            if (!node.m_Infinite) { node.m_RemainingAmount -= take; m_World->setComponent(cmd.m_TargetEntity, node); }
        }
        cmd.m_State = KLS_UnitState::Harvest;
        if (cmd.m_CarriedAmount >= gatherer.m_CarryCapacity - 0.01f || (!node.m_Infinite && node.m_RemainingAmount <= 0.0f))
            cmd.m_State = KLS_UnitState::Gather;
    }

    void KLS_CommandSystem::UpdateBuild(KLS_Entity e, KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
        const KLSC_Transform& transform, float dt)
    {
        KLSC_Transform buildingT; KLSC_TransformOffset buildingOffset; KLSC_Building building;
        if (!cmd.m_TargetEntity.isValid() || !m_World->getComponent(cmd.m_TargetEntity, buildingT) ||
            !m_World->getComponent(cmd.m_TargetEntity, building)) { FinishOrder(cmd); return; }
        const KLS_BuildingDef* def = m_Db ? m_Db->GetBuildingDef(building.m_DefId) : nullptr;
        if (!def || building.m_BuildState == KLS_BuildingState::Constructed) { FinishOrder(cmd); return; }
        const float half = std::max(def->m_SizeX, def->m_SizeZ) * 0.5f;
        if (DistanceMeters(transform, buildingT) > half + unit.m_Radius + 1.5f)
        {
            const auto buildingPos = KLS::KLS_WorldPos(static_cast<int64_t>(buildingT.m_Translation[0] * KLS::COORD_SCALE), 0,
                static_cast<int64_t>(buildingT.m_Translation[2] * KLS::COORD_SCALE));
            const auto desired = ComputeApproachPoint(buildingPos, half, transform, unit.m_Radius + 1.0f);
            const MoveResult result = MoveToward(e, cmd, unit, transform, FindNearestFreeApproach(desired, 8, e), dt);
            if (result == MoveResult::Failed) FinishOrder(cmd);
            return;
        }
        cmd.m_IsMoving = false; cmd.m_State = KLS_UnitState::Build;
        if (building.m_BuildState == KLS_BuildingState::Site) building.m_BuildState = KLS_BuildingState::UnderConstruction;
        building.m_BuildProgress += dt / std::max(building.m_BuildTime, 0.001f);
        if (building.m_BuildProgress >= 1.0f) { building.m_BuildProgress = 1.0f; building.m_BuildState = KLS_BuildingState::Constructed; }
        const bool hasBuildingOffset = m_World->getComponent(cmd.m_TargetEntity, buildingOffset);
        WriteBuildingVisualScale(building, buildingT, buildingOffset, *def);
        if (hasBuildingOffset)
            m_World->setComponent(cmd.m_TargetEntity, buildingOffset);

        m_World->setComponent(cmd.m_TargetEntity, building); m_World->setComponent(cmd.m_TargetEntity, buildingT);
        if (building.m_BuildState == KLS_BuildingState::Constructed) FinishOrder(cmd);
    }

    void KLS_CommandSystem::UpdatePatrol(KLS_Entity e, KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
        const KLSC_Transform& transform, float dt)
    {
        KLS_UnitOrder& order = cmd.m_CurrentOrder;
        const auto target = order.m_PatrolHeadingToB ? order.m_TargetPos2 : order.m_TargetPos;
        if (cmd.m_IsMoving)
        {
            const MoveResult result = AdvanceMove(e, cmd, unit, transform, dt);
            if (result == MoveResult::Arrived) { cmd.m_IsMoving = false; order.m_PatrolHeadingToB = !order.m_PatrolHeadingToB; cmd.m_State = KLS_UnitState::Patrol; }
            else if (result == MoveResult::Failed) FinishOrder(cmd);
            return;
        }
        if (MoveToward(e, cmd, unit, transform, target, dt) == MoveResult::Failed) FinishOrder(cmd);
    }

    KLS_CommandSystem::MoveResult KLS_CommandSystem::MoveToward(KLS_Entity e, KLSC_UnitCommand& cmd,
        const KLSC_Unit& unit, const KLSC_Transform& transform, const KLS::KLS_WorldPos& destination, float dt)
    {
        if (!cmd.m_IsMoving)
        {
            if (DistanceMeters(transform, destination) <= 0.25f) return MoveResult::Arrived;
            if (!PathTo(cmd, unit, transform, destination)) return MoveResult::Failed;
            if (cmd.m_PathLength == 0) return MoveResult::Arrived;
            cmd.m_IsMoving = true;
        }
        return AdvanceMove(e, cmd, unit, transform, dt);
    }

    KLS_CommandSystem::MoveResult KLS_CommandSystem::AdvanceMove(KLS_Entity e, KLSC_UnitCommand& cmd,
        const KLSC_Unit& unit, const KLSC_Transform&, float dt)
    {
        if (cmd.m_PathLength == 0 || cmd.m_CurrentPathIndex >= cmd.m_PathLength)
        { cmd.m_IsMoving = false; return MoveResult::Arrived; }
        KLSC_Transform transform;
        if (!m_World->getComponent(e, transform)) return MoveResult::Failed;
        float remaining = std::max(0.0f, unit.m_MoveSpeed) * dt;
        while (remaining > 0.0f && cmd.m_CurrentPathIndex < cmd.m_PathLength)
        {
            const auto& wp = cmd.m_Path[cmd.m_CurrentPathIndex];
            const float tx = static_cast<float>(wp.m_x) / KLS::COORD_SCALE, tz = static_cast<float>(wp.m_z) / KLS::COORD_SCALE;
            const float dx = tx - transform.m_Translation[0], dz = tz - transform.m_Translation[2];
            const float dist = std::sqrt(dx * dx + dz * dz);
            if (dist <= remaining || dist < 0.001f)
            { transform.m_Translation[0] = tx; transform.m_Translation[2] = tz; remaining -= std::min(remaining, dist); ++cmd.m_CurrentPathIndex; }
            else { transform.m_Translation[0] += dx * (remaining / dist); transform.m_Translation[2] += dz * (remaining / dist); remaining = 0.0f; }
        }
        transform.m_Translation[1] = SampleTerrainHeight(transform.m_Translation[0], transform.m_Translation[2]);
        m_World->setComponent(e, transform);
        if (cmd.m_CurrentPathIndex >= cmd.m_PathLength)
        { cmd.m_IsMoving = false; cmd.m_PathLength = 0; cmd.m_CurrentPathIndex = 0; return MoveResult::Arrived; }
        cmd.m_State = KLS_UnitState::Move;
        return MoveResult::Moving;
    }

    void KLS_CommandSystem::FinishOrder(KLSC_UnitCommand& cmd)
    {
        cmd.m_HasOrder = false; cmd.m_IsMoving = false; cmd.m_AutoAttack = false;
        cmd.m_CurrentOrder = {}; cmd.m_State = KLS_UnitState::Idle;
        cmd.m_PathLength = 0; cmd.m_CurrentPathIndex = 0;
        cmd.m_TargetEntity = {}; cmd.m_TargetDropOffEntity = {};
        cmd.m_Timer = 0.0f; cmd.m_RetryTimer = 0.0f;
    }

    float KLS_CommandSystem::TargetHalfExtent(KLS_Entity target) const
    {
        if (!m_World) return 0.5f;
        KLSC_Unit unit;
        if (m_World->getComponent(target, unit)) return std::max(0.25f, unit.m_Radius);
        KLSC_Building building;
        if (m_World->getComponent(target, building) && m_Db)
            if (const auto* def = m_Db->GetBuildingDef(building.m_DefId)) return std::max(def->m_SizeX, def->m_SizeZ) * 0.5f;
        return 0.5f;
    }

    float KLS_CommandSystem::SampleTerrainHeight(float x, float z) const
    {
        if (!m_TerrainMgr) return 0.0f;
        const KLS::KLS_WorldPos wp(static_cast<int64_t>(x * KLS::COORD_SCALE), 0, static_cast<int64_t>(z * KLS::COORD_SCALE));
        int32_t elevation_mm = 0;
        if (m_TerrainMgr->GetElevation(wp, elevation_mm) == KLS::KLS_TerrainQueryStatus::Available) return static_cast<float>(elevation_mm) / 1000.0f;
        return 0.0f;
    }

    bool KLS_CommandSystem::IsSpawnCellBlocked(const KLS::KLS_AABB& box, KLS_Entity ignore_entity) const
    {
        if (!m_World) return false;
        const float min_x = static_cast<float>(box.m_min.m_x) / KLS::COORD_SCALE, max_x = static_cast<float>(box.m_max.m_x) / KLS::COORD_SCALE;
        const float min_z = static_cast<float>(box.m_min.m_z) / KLS::COORD_SCALE, max_z = static_cast<float>(box.m_max.m_z) / KLS::COORD_SCALE;
        bool blocked = false;
        m_World->forEach<KLSC_Transform, KLSC_Unit>([&](KLS_Entity e, KLSC_Transform& t, KLSC_Unit&)
        { if (!blocked && e != ignore_entity && t.m_Translation[0] >= min_x && t.m_Translation[0] <= max_x && t.m_Translation[2] >= min_z && t.m_Translation[2] <= max_z) blocked = true; });
        return blocked;
    }

    KLS::KLS_WorldPos KLS_CommandSystem::FindNearestFreeApproach(const KLS::KLS_WorldPos& desired, int32_t radius, KLS_Entity ignore_entity) const
    {
        if (!m_OccupancyMgr) return desired;
        const int64_t half = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
        KLS::KLS_AABB footprint;
        footprint.m_min = KLS::KLS_WorldPos(desired.m_x - half, 0, desired.m_z - half);
        footprint.m_max = KLS::KLS_WorldPos(desired.m_x + half, 0, desired.m_z + half);
        KLS::KLS_WorldPos found;
        const auto blocked = [this, ignore_entity](const KLS::KLS_AABB& box) { return IsSpawnCellBlocked(box, ignore_entity); };
        if (!m_OccupancyMgr->FindNearestFreeCell(footprint, radius, found, blocked)) return desired;
        const int64_t maxOffset = static_cast<int64_t>(radius + 2) * KLS::NAV_GRID_CELL_SIZE_UNITS;
        if (std::abs(found.m_x - desired.m_x) > maxOffset || std::abs(found.m_z - desired.m_z) > maxOffset) return desired;
        return found;
    }

    float KLS_CommandSystem::DistanceMeters(const KLSC_Transform& a, const KLS::KLS_WorldPos& b) const
    {
        const float dx = a.m_Translation[0] - static_cast<float>(b.m_x) / KLS::COORD_SCALE;
        const float dz = a.m_Translation[2] - static_cast<float>(b.m_z) / KLS::COORD_SCALE;
        return std::sqrt(dx * dx + dz * dz);
    }
    float KLS_CommandSystem::DistanceMeters(const KLSC_Transform& a, const KLSC_Transform& b) const
    {
        const float dx = a.m_Translation[0] - b.m_Translation[0], dz = a.m_Translation[2] - b.m_Translation[2];
        return std::sqrt(dx * dx + dz * dz);
    }
    KLS::KLS_WorldPos KLS_CommandSystem::ComputeApproachPoint(const KLS::KLS_WorldPos& target_pos, float extent,
        const KLSC_Transform& transform, float desired_distance) const
    {
        const float tx = static_cast<float>(target_pos.m_x) / KLS::COORD_SCALE, tz = static_cast<float>(target_pos.m_z) / KLS::COORD_SCALE;
        float dx = transform.m_Translation[0] - tx, dz = transform.m_Translation[2] - tz;
        float len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.001f) { dx = 1.0f; dz = 0.0f; len = 1.0f; }
        const float distance = extent + desired_distance;
        return KLS::KLS_WorldPos(static_cast<int64_t>((tx + dx / len * distance) * KLS::COORD_SCALE), 0,
            static_cast<int64_t>((tz + dz / len * distance) * KLS::COORD_SCALE));
    }

    bool KLS_CommandSystem::PathTo(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
        const KLS::KLS_WorldPos& destination)
    {
        if (!m_NavMgr) { KLS_WARN("PathTo: no navigation manager"); return false; }
        const KLS::KLS_WorldPos start(static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));
        std::vector<KLS::KLS_WorldPos> path;
        const auto status = m_NavMgr->FindPath(start, destination, unit.m_MoveProfile, path);
        if (status != KLS::KLS_PathStatus::Success || path.empty()) { KLS_WARN("PathTo: no path (status={})", static_cast<int>(status)); return false; }
        if (path.size() > MAX_PATH_WAYPOINTS) { KLS_WARN("PathTo: {} waypoints exceeds capacity {}", path.size(), MAX_PATH_WAYPOINTS); return false; }
        cmd.m_Destination = destination;
        cmd.m_PathLength = static_cast<uint32_t>(path.size());
        for (uint32_t i = 0; i < cmd.m_PathLength; ++i) cmd.m_Path[i] = path[i];
        cmd.m_CurrentPathIndex = cmd.m_PathLength > 1 ? 1 : cmd.m_PathLength;
        if (cmd.m_PathLength <= 1) { cmd.m_PathLength = 0; cmd.m_CurrentPathIndex = 0; }
        return true;
    }

    uint8_t KLS_CommandSystem::GetOwnerId(KLS_Entity e) const
    { KLSC_PlayerOwner owner; return m_World && m_World->getComponent(e, owner) ? owner.m_PlayerId : 0; }
    bool KLS_CommandSystem::IsHostile(KLS_Entity a, KLS_Entity b) const
    { return a.isValid() && b.isValid() && a != b && GetOwnerId(a) != GetOwnerId(b); }
    KLS_Entity KLS_CommandSystem::FindNearestHostile(KLS_Entity self, uint8_t owner, float radius) const
    {
        if (!m_World) return {};
        KLSC_Transform selfT; if (!m_World->getComponent(self, selfT)) return {};
        KLS_Entity best{}; float bestD2 = radius * radius;
        m_World->forEach<KLSC_Transform, KLSC_Health>([&](KLS_Entity e, KLSC_Transform& t, KLSC_Health& h)
        {
            if (e == self || h.m_Current <= 0.0f || GetOwnerId(e) == owner) return;
            if (!m_World->hasComponent<KLSC_Unit>(e) && !m_World->hasComponent<KLSC_Building>(e)) return;
            const float dx = t.m_Translation[0] - selfT.m_Translation[0], dz = t.m_Translation[2] - selfT.m_Translation[2];
            const float d2 = dx * dx + dz * dz;
            if (d2 < bestD2) { bestD2 = d2; best = e; }
        });
        return best;
    }
    void KLS_CommandSystem::WriteBuildingVisualScale(KLSC_Building& b, KLSC_Transform& t, KLSC_TransformOffset& off, const KLS_BuildingDef& def)
    {
        float fraction = 1.0f;
        if (b.m_BuildState == KLS_BuildingState::Site) fraction = k_SiteScaleFraction;
        else if (b.m_BuildState == KLS_BuildingState::UnderConstruction)
            fraction = k_ConstructStartFraction + (1.0f - k_ConstructStartFraction) * std::clamp(b.m_BuildProgress, 0.0f, 1.0f);
        t.m_Scale[0] = def.m_ModelScale.x * fraction;
        t.m_Scale[1] = def.m_ModelScale.y * fraction;
        t.m_Scale[2] = def.m_ModelScale.z * fraction;
        off.m_ScaleOffset[0] = def.m_ModelScaleOffset.x * fraction;
        off.m_ScaleOffset[1] = def.m_ModelScaleOffset.y * fraction;
        off.m_ScaleOffset[2] = def.m_ModelScaleOffset.z * fraction;
    }
}
