#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS::core
{
    void KLS_CommandSystem::QueueAttackMoveCommand(const std::vector<KLS_Entity>& entities,
        const KLS::KLS_WorldPos& target_pos, bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdAttackMove{ entities, target_pos, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdAttackMove& cmd)
    {
        for (KLS_Entity e : cmd.m_Entities)
        {
            KLS_UnitOrder order;
            order.m_Type = KLS_UnitOrder::Type::AttackMove;
            order.m_TargetPos = cmd.m_TargetPos;
            PushStack(e, order, !cmd.m_Append);
        }
    }

    bool KLS_CommandSystem::Enter_AttackMove(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform)) return false;

        const KLS_UnitDef* udef = sys->m_Db ? sys->m_Db->GetUnitDef(unit.m_DefId) : nullptr;

        KLS_UnitOrder self;
        self.m_Type = KLS_UnitOrder::Type::AttackMove;
        self.m_TargetPos = order.m_TargetPos;
        sys->PushSubStack(e, self);

        if (udef && udef->m_AttackRange > 0.0f)
        {
            const float radius = udef->EffectiveAggroRadius();
            const KLS_Entity target = sys->FindNearestHostile(e, sys->GetOwnerId(e), radius);
            if (target.isValid())
            {
                KLS_UnitOrder attackOrder;
                attackOrder.m_Type = KLS_UnitOrder::Type::Attack;
                attackOrder.m_TargetEntity = target;
                sys->PushSubStack(e, attackOrder);
                sys->SetState(e, cmd, KLS_UnitState::Attack, attackOrder);
                return true;
            }
        }

        const float dest_x = static_cast<float>(order.m_TargetPos.m_x) / KLS::COORD_SCALE;
        const float dest_z = static_cast<float>(order.m_TargetPos.m_z) / KLS::COORD_SCALE;
        const float dx = transform.m_Translation[0] - dest_x;
        const float dz = transform.m_Translation[2] - dest_z;
        if (dx * dx + dz * dz < 1.0f)
        {
            cmd.m_Done = true;
            return true;
        }

        KLS_UnitOrder moveOrder;
        moveOrder.m_Type = KLS_UnitOrder::Type::Move;
        moveOrder.m_TargetPos = order.m_TargetPos;
        sys->PushSubStack(e, moveOrder);
        sys->SetState(e, cmd, KLS_UnitState::Move, moveOrder);
        return true;
    }

    void KLS_CommandSystem::Update_AttackMove(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float)
    {
        // All work happens in Enter_AttackMove on each re-entry.
    }

    void KLS_CommandSystem::Exit_AttackMove(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&)
    {}
}