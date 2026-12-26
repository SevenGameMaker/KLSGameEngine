#pragma once

namespace KLS::core { class KLS_Application; }

namespace KLS::aoe
{
    class KLS_AOE_SystemsPanel final
    {
    public:
        void draw(KLS::core::KLS_Application& application);
        void toggle() noexcept { m_Open = !m_Open; }
        void toggleDiagnostics() noexcept { m_ShowDiagnostics = !m_ShowDiagnostics; }

    private:
        bool m_Open = true;
        bool m_ShowDiagnostics = true;
        float m_CullDistance = 2000.0f;
    };
}
