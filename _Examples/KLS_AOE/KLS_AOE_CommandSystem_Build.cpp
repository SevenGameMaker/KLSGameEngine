#include "KLS_AOE_CommandSystem.h"
namespace KLS::core
{
    void KLS_CommandSystem::QueueBuildCommand(const std::vector<KLS_Entity>& entities, KLS_Entity building, bool append)
    { KLS_Command c; c.m_Payload = KLS_CmdBuild{ entities, building, append }; m_CommandQueue.push_back(std::move(c)); }
    void KLS_CommandSystem::HandleCommand(const KLS_CmdBuild& cmd)
    {
        if (!cmd.m_TargetBuildingEntity.isValid()) return;
        for (KLS_Entity e : cmd.m_Entities)
        { KLS_UnitOrder o; o.m_Type = KLS_UnitOrder::Type::Build; o.m_TargetEntity = cmd.m_TargetBuildingEntity; PushStack(e, o, !cmd.m_Append); }
    }
}
