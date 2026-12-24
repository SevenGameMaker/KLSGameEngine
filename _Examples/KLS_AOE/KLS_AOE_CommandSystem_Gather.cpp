#include "KLS_AOE_CommandSystem.h"
namespace KLS::core
{
    void KLS_CommandSystem::QueueGatherCommand(const std::vector<KLS_Entity>& entities, KLS_Entity resource, bool append)
    { KLS_Command c; c.m_Payload = KLS_CmdGather{ entities, resource, append }; m_CommandQueue.push_back(std::move(c)); }
    void KLS_CommandSystem::HandleCommand(const KLS_CmdGather& cmd)
    {
        if (!cmd.m_TargetResourceEntity.isValid()) return;
        for (KLS_Entity e : cmd.m_Entities)
        { KLS_UnitOrder o; o.m_Type = KLS_UnitOrder::Type::Gather; o.m_TargetEntity = cmd.m_TargetResourceEntity; PushStack(e, o, !cmd.m_Append); }
    }
}
