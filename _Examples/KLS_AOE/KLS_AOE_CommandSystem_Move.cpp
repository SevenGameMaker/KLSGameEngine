#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_Formation.h"
namespace KLS::core
{
    void KLS_CommandSystem::QueueMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target, bool append)
    { KLS_Command c; c.m_Payload = KLS_CmdMove{ entities, target, append }; m_CommandQueue.push_back(std::move(c)); }
    void KLS_CommandSystem::HandleCommand(const KLS_CmdMove& cmd)
    {
        const auto positions = KLS_Formation::GenerateGridFormation(cmd.m_TargetPos, cmd.m_Entities.size(), 2.0f);
        for (size_t i = 0; i < cmd.m_Entities.size(); ++i)
        { KLS_UnitOrder o; o.m_Type = KLS_UnitOrder::Type::Move; o.m_TargetPos = positions[i]; PushStack(cmd.m_Entities[i], o, !cmd.m_Append); }
    }
}
