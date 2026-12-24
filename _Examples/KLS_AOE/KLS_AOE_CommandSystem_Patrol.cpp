#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS::core
{
    void KLS_CommandSystem::QueuePatrolCommand(const std::vector<KLS_Entity>& entities,
        const KLS::KLS_WorldPos& point_a,
        const KLS::KLS_WorldPos& point_b,
        bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdPatrol{ entities, point_a, point_b, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdPatrol& cmd)
    {
        for (KLS_Entity e : cmd.m_Entities)
        {
            KLS_UnitOrder order;
            order.m_Type = KLS_UnitOrder::Type::Patrol;
            order.m_TargetPos = cmd.m_PointA;
            order.m_TargetPos2 = cmd.m_PointB;
            order.m_PatrolHeadingToB = false;
            PushStack(e, order, !cmd.m_Append);
        }
    }

    bool KLS_CommandSystem::Enter_Patrol(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        const bool heading_to_b = !order.m_PatrolHeadingToB;

        KLS_UnitOrder self;
        self.m_Type = KLS_UnitOrder::Type::Patrol;
        self.m_TargetPos = order.m_TargetPos;
        self.m_TargetPos2 = order.m_TargetPos2;
        self.m_PatrolHeadingToB = heading_to_b;
        sys->PushSubStack(e, self);

        KLS_UnitOrder moveOrder;
        moveOrder.m_Type = KLS_UnitOrder::Type::Move;
        moveOrder.m_TargetPos = heading_to_b ? order.m_TargetPos2 : order.m_TargetPos;
        sys->PushSubStack(e, moveOrder);

        sys->SetState(e, cmd, KLS_UnitState::Move, moveOrder);
        return true;
    }

    void KLS_CommandSystem::Update_Patrol(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float)
    {}

    void KLS_CommandSystem::Exit_Patrol(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&)
    {}
}