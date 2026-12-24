#include "KLS_AOE_CommandSystem.h"
namespace KLS::core
{
    void KLS_CommandSystem::QueueAttackMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target, bool append)
    { KLS_Command c; c.m_Payload = KLS_CmdAttackMove{ entities, target, append }; m_CommandQueue.push_back(std::move(c)); }
    void KLS_CommandSystem::HandleCommand(const KLS_CmdAttackMove& cmd)
    {
        for (KLS_Entity e : cmd.m_Entities)
        { KLS_UnitOrder o; o.m_Type = KLS_UnitOrder::Type::AttackMove; o.m_TargetPos = cmd.m_TargetPos; PushStack(e, o, !cmd.m_Append); }
    }
}
