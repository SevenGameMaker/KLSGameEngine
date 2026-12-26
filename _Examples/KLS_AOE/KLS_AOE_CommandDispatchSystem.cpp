#include "KLS_AOE_CommandDispatchSystem.h"

namespace KLS
{
    bool KLS_AOE_CommandDispatchSystem::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
    {
        m_Commands.ProcessCommands();
        m_Commands.AdvanceCommandStacks();
        return true;
    }
}
