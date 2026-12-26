#pragma once

#include <KLS_Core/_Include/KLS_SystemManager.h>

namespace KLS::core
{
    class Level_Game;
}

namespace KLS
{
    class KLS_AOE_CommandPingSystem final : public KLS::core::KLS_System
    {
    public:
        static constexpr const char* k_Name = "KLS AOE Command Ping System";
        KLS_AOE_CommandPingSystem(KLS::core::KLS_Application* application, KLS::core::Level_Game& level) noexcept;
        const char* getName() const noexcept override { return k_Name; }
        bool update(const KLS::core::KLS_SystemUpdateContext& context, std::string&) override;
    private:
        KLS::core::Level_Game& m_Level;
    };
}
