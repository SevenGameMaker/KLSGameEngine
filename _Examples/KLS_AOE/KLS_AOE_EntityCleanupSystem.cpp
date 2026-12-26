#include "KLS_AOE_SimulationSystems.h"

namespace KLS
{
    bool KLS_AOE_EntityCleanupSystem::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
    {
        m_Commands.SweepDeadEntities();
        return true;
    }
}
