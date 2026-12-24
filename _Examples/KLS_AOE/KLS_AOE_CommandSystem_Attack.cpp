#include "KLS_AOE_CommandSystem.h"
namespace KLS::core
{
    void KLS_CommandSystem::QueueAttackCommand(const std::vector<KLS_Entity>& entities, KLS_Entity target, bool append)
    { KLS_Command c; c.m_Payload = KLS_CmdAttack{ entities, target, append }; m_CommandQueue.push_back(std::move(c)); }
    void KLS_CommandSystem::HandleCommand(const KLS_CmdAttack& cmd)
    {
        if (!cmd.m_TargetEntity.isValid()) return;
        for (KLS_Entity e : cmd.m_Entities)
        { KLS_UnitOrder o; o.m_Type = KLS_UnitOrder::Type::Attack; o.m_TargetEntity = cmd.m_TargetEntity; PushStack(e, o, !cmd.m_Append); }
    }
}
