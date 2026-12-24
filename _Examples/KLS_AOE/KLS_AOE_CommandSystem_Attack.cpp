#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <cmath>

namespace KLS::core
{
    void KLS_CommandSystem::QueueAttackCommand(const std::vector<KLS_Entity>& entities,
        KLS_Entity target_entity, bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdAttack{ entities, target_entity, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdAttack& cmd)
    {
        if (!cmd.m_TargetEntity.isValid()) return;

        for (KLS_Entity e : cmd.m_Entities)
        {
            KLS_UnitOrder order;
            order.m_Type = KLS_UnitOrder::Type::Attack;
            order.m_TargetEntity = cmd.m_TargetEntity;
            PushStack(e, order, !cmd.m_Append);
        }
    }

    bool KLS_CommandSystem::Enter_Attack(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        if (!order.m_TargetEntity.isValid()) return false;

        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform)) return false;

        KLSC_Transform targetT;
        if (!sys->m_World->getComponent(order.m_TargetEntity, targetT)) return false;

        const KLS_UnitDef* udef = sys->m_Db ? sys->m_Db->GetUnitDef(unit.m_DefId) : nullptr;
        if (!udef || udef->m_AttackRange <= 0.0f) return false;

        cmd.m_TargetEntity = order.m_TargetEntity;
        cmd.m_Timer = 0.0f;

        const float dist = sys->DistanceMeters(transform, targetT);
        if (dist <= udef->m_AttackRange + 1.0f)
            return true;

        const KLS::KLS_WorldPos targetPos(
            static_cast<int64_t>(targetT.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(targetT.m_Translation[2] * KLS::COORD_SCALE));

        float half_extent = 0.5f;
        if (KLSC_Building b; sys->m_World->getComponent(order.m_TargetEntity, b))
        {
            if (const KLS_BuildingDef* bdef = sys->m_Db->GetBuildingDef(b.m_DefId))
                half_extent = std::max(bdef->m_SizeX, bdef->m_SizeZ) * 0.5f;
        }

        const KLS::KLS_WorldPos desired = sys->ComputeApproachPoint(
            targetPos, half_extent, transform, udef->m_AttackRange * 0.75f);
        const KLS::KLS_WorldPos approach = sys->FindNearestFreeApproach(desired, 6, e);

        KLS_UnitOrder self;
        self.m_Type = KLS_UnitOrder::Type::Attack;
        self.m_TargetEntity = order.m_TargetEntity;
        sys->PushSubStack(e, self);

        KLS_UnitOrder moveOrder;
        moveOrder.m_Type = KLS_UnitOrder::Type::Move;
        moveOrder.m_TargetPos = approach;
        sys->PushSubStack(e, moveOrder);

        sys->SetState(e, cmd, KLS_UnitState::Move, moveOrder);
        return true;
    }

    void KLS_CommandSystem::Update_Attack(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, float delta_time)
    {
        if (!cmd.m_TargetEntity.isValid())
        {
            cmd.m_Done = true;
            return;
        }

        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform))
        {
            cmd.m_Done = true;
            return;
        }

        KLSC_Transform targetT;
        KLSC_Health targetH;
        if (!sys->m_World->getComponent(cmd.m_TargetEntity, targetT) ||
            !sys->m_World->getComponent(cmd.m_TargetEntity, targetH))
        {
            cmd.m_Done = true;
            return;
        }

        const KLS_UnitDef* udef = sys->m_Db ? sys->m_Db->GetUnitDef(unit.m_DefId) : nullptr;
        if (!udef || udef->m_AttackRange <= 0.0f)
        {
            cmd.m_Done = true;
            return;
        }

        const float dist = sys->DistanceMeters(transform, targetT);
        if (dist > udef->m_AttackRange)
        {
            // Target moved out of range — approach again.
            KLS_UnitOrder self;
            self.m_Type = KLS_UnitOrder::Type::Attack;
            self.m_TargetEntity = cmd.m_TargetEntity;
            sys->PushSubStack(e, self);

            const KLS::KLS_WorldPos targetPos(
                static_cast<int64_t>(targetT.m_Translation[0] * KLS::COORD_SCALE), 0,
                static_cast<int64_t>(targetT.m_Translation[2] * KLS::COORD_SCALE));
            const KLS::KLS_WorldPos desired = sys->ComputeApproachPoint(
                targetPos, 0.5f, transform, udef->m_AttackRange * 0.75f);
            const KLS::KLS_WorldPos approach = sys->FindNearestFreeApproach(desired, 6, e);

            KLS_UnitOrder moveOrder;
            moveOrder.m_Type = KLS_UnitOrder::Type::Move;
            moveOrder.m_TargetPos = approach;
            sys->PushSubStack(e, moveOrder);

            sys->SetState(e, cmd, KLS_UnitState::Move);
            return;
        }

        cmd.m_Timer += delta_time;
        const float interval = (udef->m_AttackRate > 0.0f) ? (1.0f / udef->m_AttackRate) : 1.0f;
        if (cmd.m_Timer >= interval)
        {
            cmd.m_Timer -= interval;
            targetH.m_Current -= udef->m_AttackDamage;
            if (targetH.m_Current <= 0.0f)
            {
                // Target dead — destroy after the forEach pass.
                sys->m_World->setComponent(cmd.m_TargetEntity, targetH);
                // Defer destroy: mark via health, let a later sweep clean up.
                // (See note below — the sweep lives in UpdateCombatCleanup.)
                cmd.m_Done = true;
                return;
            }
            sys->m_World->setComponent(cmd.m_TargetEntity, targetH);
        }
    }

    void KLS_CommandSystem::Exit_Attack(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand& cmd)
    {
        cmd.m_TargetEntity = {};
        cmd.m_Timer = 0.0f;
    }
}