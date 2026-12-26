#include "KLS_AOE_SimulationSystems.h"

namespace KLS
{
    bool KLS_AOE_UnitUpdateSystem::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
    {
        m_Commands.UpdateUnits(static_cast<float>(context.m_DeltaSeconds));
        return true;
    }
}
