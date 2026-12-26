#pragma once

namespace KLS::core
{
    class KLS_Diagnostics;
    class KLS_SystemManager;
    // Call during an active ImGui frame. The engine can run without calling this.
    void DrawDiagnosticsImGui(KLS_Diagnostics& diagnostics, bool* open = nullptr, KLS_SystemManager* systems = nullptr);
}
