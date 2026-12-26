#include "KLS_AOE_CommandPingSystem.h"

#include "Level_Game.h"

#include <algorithm>

namespace KLS
{
    KLS_AOE_CommandPingSystem::KLS_AOE_CommandPingSystem(
        KLS::core::KLS_Application* application, KLS::core::Level_Game& level) noexcept
        : KLS_System(application), m_Level(level)
    {}

    bool KLS_AOE_CommandPingSystem::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
    {
        auto& pings = m_Level.m_Input.m_CommandPings;
        for (auto& ping : pings) ping.m_Age += static_cast<float>(context.m_DeltaSeconds);
        pings.erase(std::remove_if(pings.begin(), pings.end(),
            [](const KLS::core::KLS_AOE_CommandPing& ping) { return ping.m_Age >= ping.m_Duration; }), pings.end());
        return true;
    }
}
