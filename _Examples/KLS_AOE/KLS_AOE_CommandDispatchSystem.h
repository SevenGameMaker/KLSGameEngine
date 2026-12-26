#pragma once

#include "KLS_AOE_CommandSystem.h"

#include <KLS_Core/_Include/KLS_SystemManager.h>

namespace KLS
{
    class KLS_AOE_CommandDispatchSystem final : public KLS::core::KLS_System
    {
    public:
        static constexpr const char* k_Name = "KLS AOE Command Dispatch System";
        static constexpr const char* k_Owner = "KLS Active Level";
        KLS_AOE_CommandDispatchSystem(KLS::core::KLS_Application* application, KLS::core::KLS_CommandSystem& commands) noexcept
            : KLS_System(application), m_Commands(commands) {}
        const char* getName() const noexcept override { return k_Name; }
        bool update(const KLS::core::KLS_SystemUpdateContext& context, std::string& error) override;
    private:
        KLS::core::KLS_CommandSystem& m_Commands;
    };
}
