#include "KLS_AOE_CommandSystem.h"
namespace KLS::core
{
    void KLS_CommandSystem::QueuePatrolCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& a, const KLS::KLS_WorldPos& b, bool append)
    { KLS_Command c; c.m_Payload = KLS_CmdPatrol{ entities, a, b, append }; m_CommandQueue.push_back(std::move(c)); }
    void KLS_CommandSystem::HandleCommand(const KLS_CmdPatrol& cmd)
    {
        for (KLS_Entity e : cmd.m_Entities)
        { KLS_UnitOrder o; o.m_Type = KLS_UnitOrder::Type::Patrol; o.m_TargetPos = cmd.m_PointA; o.m_TargetPos2 = cmd.m_PointB; o.m_PatrolHeadingToB = true; PushStack(e, o, !cmd.m_Append); }
    }
}
