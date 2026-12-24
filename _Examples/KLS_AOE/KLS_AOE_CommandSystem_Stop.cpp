#include "KLS_AOE_CommandSystem.h"

namespace KLS::core
{
    void KLS_CommandSystem::QueueStopCommand(const std::vector<KLS_Entity>& entities)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdStop{ entities };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdStop& cmd)
    {
        for (KLS_Entity e : cmd.m_Entities)
        {
            ClearStack(e);
            KLSC_UnitCommand unitCmd;
            if (m_World->getComponent(e, unitCmd))
                SetState(e, unitCmd, KLS_UnitState::Idle);
        }
    }
}