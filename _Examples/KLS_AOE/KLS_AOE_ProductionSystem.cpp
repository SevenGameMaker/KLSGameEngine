#include "KLS_AOE_SimulationSystems.h"

namespace KLS
{
    bool KLS_AOE_ProductionSystem::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
    {
        m_Commands.UpdateProduction(static_cast<float>(context.m_DeltaSeconds));
        return true;
    }
}
