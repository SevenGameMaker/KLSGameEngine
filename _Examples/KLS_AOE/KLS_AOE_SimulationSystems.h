#pragma once

#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/_Include/KLS_Window.h>

namespace KLS::core { class Level_Game; }

namespace KLS
{
    class KLS_AOE_UnitUpdateSystem final : public KLS::core::KLS_System
    {
    public:
        static constexpr const char* k_Name = "KLS AOE UnitUpdate System";
        KLS_AOE_UnitUpdateSystem(KLS::core::KLS_Application* application, KLS::core::KLS_CommandSystem& commands) noexcept
            : KLS_System(application), m_Commands(commands) {}
        const char* getName() const noexcept override { return k_Name; }
        bool update(const KLS::core::KLS_SystemUpdateContext& context, std::string& error) override;
    private:
        KLS::core::KLS_CommandSystem& m_Commands;
    };

    class KLS_AOE_ProductionSystem final : public KLS::core::KLS_System
    {
    public:
        static constexpr const char* k_Name = "KLS AOE Production System";
        KLS_AOE_ProductionSystem(KLS::core::KLS_Application* application, KLS::core::KLS_CommandSystem& commands) noexcept
            : KLS_System(application), m_Commands(commands) {}
        const char* getName() const noexcept override { return k_Name; }
        bool update(const KLS::core::KLS_SystemUpdateContext& context, std::string& error) override;
    private:
        KLS::core::KLS_CommandSystem& m_Commands;
    };

    class KLS_AOE_EntityCleanupSystem final : public KLS::core::KLS_System
    {
    public:
        static constexpr const char* k_Name = "KLS AOE EntityCleanup System";
        KLS_AOE_EntityCleanupSystem(KLS::core::KLS_Application* application, KLS::core::KLS_CommandSystem& commands) noexcept
            : KLS_System(application), m_Commands(commands) {}
        const char* getName() const noexcept override { return k_Name; }
        bool update(const KLS::core::KLS_SystemUpdateContext& context, std::string& error) override;
    private:
        KLS::core::KLS_CommandSystem& m_Commands;
    };

    class KLS_AOE_ViewportSystem final : public KLS::core::KLS_System
    {
    public:
        static constexpr const char* k_Name = "KLS AOE Viewport System";
        KLS_AOE_ViewportSystem(KLS::core::KLS_Application* application, KLS::core::Level_Game& level,
            KLS::core::KLS_WindowId windowId) noexcept
            : KLS_System(application), m_Level(level), m_WindowId(windowId) {}
        const char* getName() const noexcept override { return k_Name; }
        bool update(const KLS::core::KLS_SystemUpdateContext& context, std::string& error) override;
        bool updateWhileSimulationPaused() const noexcept override { return true; }
    private:
        KLS::core::Level_Game& m_Level;
        KLS::core::KLS_WindowId m_WindowId;
    };
}
