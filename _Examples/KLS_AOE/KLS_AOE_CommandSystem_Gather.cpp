#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_WorldQuery.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <cmath>
#include <limits>

namespace KLS::core
{
    void KLS_CommandSystem::QueueGatherCommand(const std::vector<KLS_Entity>& entities,
        KLS_Entity resource_entity, bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdGather{ entities, resource_entity, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdGather& cmd)
    {
        if (!cmd.m_TargetResourceEntity.isValid()) return;

        for (KLS_Entity e : cmd.m_Entities)
        {
            KLS_UnitOrder order;
            order.m_Type = KLS_UnitOrder::Type::Gather;
            order.m_TargetEntity = cmd.m_TargetResourceEntity;
            PushStack(e, order, !cmd.m_Append);
        }
    }

    bool KLS_CommandSystem::Enter_Gather(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        if (!order.m_TargetEntity.isValid()) return false;

        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform)) return false;

        KLSC_Gatherer gatherer;
        if (!sys->m_World->getComponent(e, gatherer)) return false;

        KLSC_Transform resT;
        KLSC_ResourceNode node;
        if (!sys->m_World->getComponent(order.m_TargetEntity, resT) ||
            !sys->m_World->getComponent(order.m_TargetEntity, node)) return false;

        if (!node.m_Infinite && node.m_RemainingAmount <= 0.0f)
        {
            cmd.m_Done = true;
            return true;
        }

        cmd.m_TargetEntity = order.m_TargetEntity;

        if (cmd.m_CarriedAmount > 0.01f)
        {
            KLS_UnitOrder self;
            self.m_Type = KLS_UnitOrder::Type::Gather;
            self.m_TargetEntity = order.m_TargetEntity;
            sys->PushSubStack(e, self);
            cmd.m_PendingState = KLS_UnitState::Deposit;
            cmd.m_HasPendingState = true;
            return true;
        }

        float half_extent = 0.5f;
        if (const KLS_ResourceDef* rdef = sys->m_Db ? sys->m_Db->GetResourceDef(node.m_DefId) : nullptr)
            half_extent = std::max(rdef->m_SizeX, rdef->m_SizeZ) * 0.5f;
        const float harvest_reach = half_extent + unit.m_Radius + 1.5f;

        if (sys->DistanceMeters(transform, resT) <= harvest_reach)
        {
            KLS_UnitOrder self;
            self.m_Type = KLS_UnitOrder::Type::Gather;
            self.m_TargetEntity = order.m_TargetEntity;
            sys->PushSubStack(e, self);
            cmd.m_PendingState = KLS_UnitState::Harvest;
            cmd.m_HasPendingState = true;
            return true;
        }

        const KLS::KLS_WorldPos resPos(
            static_cast<int64_t>(resT.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(resT.m_Translation[2] * KLS::COORD_SCALE));
        const KLS::KLS_WorldPos desired = sys->ComputeApproachPoint(
            resPos, half_extent, transform, unit.m_Radius + 1.0f);
        const KLS::KLS_WorldPos approach = sys->FindNearestFreeApproach(desired, 6, e);

        KLS_UnitOrder self;
        self.m_Type = KLS_UnitOrder::Type::Gather;
        self.m_TargetEntity = order.m_TargetEntity;
        sys->PushSubStack(e, self);

        KLS_UnitOrder moveOrder;
        moveOrder.m_Type = KLS_UnitOrder::Type::Move;
        moveOrder.m_TargetPos = approach;
        sys->PushSubStack(e, moveOrder);

        sys->SetState(e, cmd, KLS_UnitState::Move, moveOrder);
        return true;
    }

    void KLS_CommandSystem::Update_Gather(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, float)
    {
        if (!cmd.m_TargetEntity.isValid()) { cmd.m_Done = true; return; }

        KLSC_Transform resT;
        KLSC_ResourceNode node;
        if (!sys->m_World->getComponent(cmd.m_TargetEntity, resT) ||
            !sys->m_World->getComponent(cmd.m_TargetEntity, node))
        {
            cmd.m_Done = true;
            return;
        }

        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform)) return;

        float half_extent = 0.5f;
        if (const KLS_ResourceDef* rdef = sys->m_Db ? sys->m_Db->GetResourceDef(node.m_DefId) : nullptr)
            half_extent = std::max(rdef->m_SizeX, rdef->m_SizeZ) * 0.5f;
        const float harvest_reach = half_extent + unit.m_Radius + 1.5f;

        if (sys->DistanceMeters(transform, resT) <= harvest_reach)
        {
            cmd.m_PendingState = KLS_UnitState::Harvest;
            cmd.m_HasPendingState = true;
        }
    }

    void KLS_CommandSystem::Exit_Gather(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&)
    {}

    bool KLS_CommandSystem::Enter_Harvest(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        if (!order.m_TargetEntity.isValid())
        {
            sys->PushSubStack(e, KLS_UnitOrder{ KLS_UnitOrder::Type::Gather,{},{}, order.m_TargetEntity });
            return false;
        }

        KLSC_ResourceNode node;
        if (!sys->m_World->getComponent(order.m_TargetEntity, node)) return false;
        if (!node.m_Infinite && node.m_RemainingAmount <= 0.0f) return false;

        cmd.m_TargetEntity = order.m_TargetEntity;
        cmd.m_Timer = 0.0f;
        return true;
    }

    void KLS_CommandSystem::Update_Harvest(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, float delta_time)
    {
        KLSC_Gatherer gatherer;
        if (!sys->m_World->getComponent(e, gatherer)) { cmd.m_Done = true; return; }

        if (!cmd.m_TargetEntity.isValid()) { cmd.m_Done = true; return; }

        KLSC_ResourceNode node;
        if (!sys->m_World->getComponent(cmd.m_TargetEntity, node) ||
            (!node.m_Infinite && node.m_RemainingAmount <= 0.0f))
        {
            if (cmd.m_CarriedAmount > 0.01f)
            {
                KLS_UnitOrder self;
                self.m_Type = KLS_UnitOrder::Type::Gather;
                self.m_TargetEntity = cmd.m_TargetEntity;
                sys->PushSubStack(e, self);
                sys->SetState(e, cmd, KLS_UnitState::Deposit);
            }
            else
            {
                cmd.m_Done = true;
            }
            return;
        }

        const float remaining_space = gatherer.m_CarryCapacity - cmd.m_CarriedAmount;
        if (remaining_space <= 0.0f)
        {
            KLS_UnitOrder self;
            self.m_Type = KLS_UnitOrder::Type::Gather;
            self.m_TargetEntity = cmd.m_TargetEntity;
            sys->PushSubStack(e, self);
            sys->SetState(e, cmd, KLS_UnitState::Deposit);
            return;
        }

        const float want = gatherer.m_GatherRate * delta_time;
        const float take = node.m_Infinite
            ? std::min(want, remaining_space)
            : std::min({ want, remaining_space, node.m_RemainingAmount });

        if (take > 0.0f)
        {
            cmd.m_CarriedType = node.m_Type;
            cmd.m_CarriedAmount += take;
            if (!node.m_Infinite)
            {
                node.m_RemainingAmount -= take;
                sys->m_World->setComponent(cmd.m_TargetEntity, node);
            }

            if (!node.m_Infinite && node.m_RemainingAmount <= 0.0f)
            {
                // Node depleted — go deposit what we have.
                KLS_UnitOrder self;
                self.m_Type = KLS_UnitOrder::Type::Gather;
                self.m_TargetEntity = cmd.m_TargetEntity;
                sys->PushSubStack(e, self);
                sys->SetState(e, cmd, KLS_UnitState::Deposit);
                return;
            }
        }

        if (cmd.m_CarriedAmount >= gatherer.m_CarryCapacity - 0.01f)
        {
            KLS_UnitOrder self;
            self.m_Type = KLS_UnitOrder::Type::Gather;
            self.m_TargetEntity = cmd.m_TargetEntity;
            sys->PushSubStack(e, self);
            sys->SetState(e, cmd, KLS_UnitState::Deposit);
        }
    }

    void KLS_CommandSystem::Exit_Harvest(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand& cmd)
    {
        cmd.m_Timer = 0.0f;
    }

    bool KLS_CommandSystem::Enter_Deposit(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, const KLS_UnitOrder&)
    {
        if (cmd.m_CarriedAmount <= 0.01f)
        {
            cmd.m_Done = true;
            return true;
        }

        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform)) return false;

        const KLS::KLS_WorldPos pos(
            static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));

        const KLS_Entity dropOff = KLS_WorldQuery::FindNearestDropOff(
            sys->m_World, sys->m_Db, pos, cmd.m_CarriedType, 200.0f);

        if (!dropOff.isValid()) { cmd.m_Done = true; return true; }

        cmd.m_TargetDropOffEntity = dropOff;

        KLSC_Transform dropT;
        KLSC_Building dropB;
        if (!sys->m_World->getComponent(dropOff, dropT) ||
            !sys->m_World->getComponent(dropOff, dropB))
        {
            cmd.m_Done = true;
            return true;
        }

        const KLS_BuildingDef* bdef = sys->m_Db ? sys->m_Db->GetBuildingDef(dropB.m_DefId) : nullptr;
        const float half_extent = bdef ? std::max(bdef->m_SizeX, bdef->m_SizeZ) * 0.5f : 2.0f;
        const float reach = half_extent + unit.m_Radius + 1.5f;

        if (sys->DistanceMeters(transform, dropT) <= reach)
            return true;

        const KLS::KLS_WorldPos dropPos(
            static_cast<int64_t>(dropT.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(dropT.m_Translation[2] * KLS::COORD_SCALE));
        const KLS::KLS_WorldPos desired = sys->ComputeApproachPoint(
            dropPos, half_extent, transform, unit.m_Radius + 1.0f);
        const KLS::KLS_WorldPos approach = sys->FindNearestFreeApproach(desired, 8, e);

        KLS_UnitOrder self;
        self.m_Type = KLS_UnitOrder::Type::Gather;
        self.m_TargetEntity = cmd.m_TargetEntity;
        sys->PushSubStack(e, self);

        KLS_UnitOrder moveOrder;
        moveOrder.m_Type = KLS_UnitOrder::Type::Move;
        moveOrder.m_TargetPos = approach;
        sys->PushSubStack(e, moveOrder);

        sys->SetState(e, cmd, KLS_UnitState::Move, moveOrder);
        return true;
    }

    void KLS_CommandSystem::Update_Deposit(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, float)
    {
        const uint8_t ownerId = sys->GetOwnerId(e);
        KLS_AOE_PlayerState* player = sys->m_Players ? sys->m_Players->GetPlayer(ownerId) : nullptr;

        if (player)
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

        cmd.m_CarriedAmount = 0.0f;
        cmd.m_CarriedType = KLS_ResourceType::None;
        cmd.m_TargetDropOffEntity = {};

        // Resume gathering if node still has resources.
        KLSC_ResourceNode node;
        if (cmd.m_TargetEntity.isValid() &&
            sys->m_World->getComponent(cmd.m_TargetEntity, node) &&
            (node.m_Infinite || node.m_RemainingAmount > 0.0f))
        {
            KLS_UnitOrder self;
            self.m_Type = KLS_UnitOrder::Type::Gather;
            self.m_TargetEntity = cmd.m_TargetEntity;
            sys->PushSubStack(e, self);
            sys->SetState(e, cmd, KLS_UnitState::Gather);
            return;
        }

        cmd.m_Done = true;
    }

    void KLS_CommandSystem::Exit_Deposit(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand& cmd)
    {
        cmd.m_TargetDropOffEntity = {};
    }
}