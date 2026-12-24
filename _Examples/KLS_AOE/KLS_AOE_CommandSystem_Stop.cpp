#include "KLS_AOE_CommandSystem.h"
namespace KLS::core
{
    void KLS_CommandSystem::QueueStopCommand(const std::vector<KLS_Entity>& entities)
    { KLS_Command c; c.m_Payload = KLS_CmdStop{ entities }; m_CommandQueue.push_back(std::move(c)); }
    void KLS_CommandSystem::HandleCommand(const KLS_CmdStop& cmd)
    { for (KLS_Entity e : cmd.m_Entities) { ClearStack(e); InterruptCurrent(e); } }
}
