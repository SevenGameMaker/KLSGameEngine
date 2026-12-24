#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS::core
{
    bool KLS_CommandSystem::Enter_Idle(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&)
    {
        return true;
    }

    void KLS_CommandSystem::Update_Idle(KLS_CommandSystem* sys, KLS_Entity e, KLSC_UnitCommand& cmd, float)
    {
        if (!sys->m_World || !sys->m_Db) return;

        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform)) return;

        const KLS_UnitDef* udef = sys->m_Db->GetUnitDef(unit.m_DefId);
        if (!udef || udef->m_AttackRange <= 0.0f) return;

        KLS_UnitStance stance = KLS_UnitStance::Defensive;
        if (KLSC_Stance s; sys->m_World->getComponent(e, s))
            stance = s.m_Stance;

        if (stance == KLS_UnitStance::NoAttack || stance == KLS_UnitStance::StandGround)
            return;

        float radius = udef->EffectiveAggroRadius();
        if (stance == KLS_UnitStance::Defensive)
            radius = udef->m_AttackRange;

        const uint8_t owner = sys->GetOwnerId(e);
        const KLS_Entity target = sys->FindNearestHostile(e, owner, radius);
        if (!target.isValid()) return;

        KLS_UnitOrder order;
        order.m_Type = KLS_UnitOrder::Type::Attack;
        order.m_TargetEntity = target;
        sys->PushSubStack(e, order);
        sys->SetState(e, cmd, KLS_UnitState::Idle);   // will pop + Begin next tick
    }

    void KLS_CommandSystem::Exit_Idle(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&)
    {}
}