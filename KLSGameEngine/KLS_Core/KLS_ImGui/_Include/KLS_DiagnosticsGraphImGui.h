#pragma once

namespace KLS::core
{
    struct KLS_DiagnosticSnapshot;
    class KLS_SystemManager;
    // Declared dependencies and the most recently observed execution.
    void DrawDiagnosticsGraphImGui(const KLS_DiagnosticSnapshot& snapshot, KLS_SystemManager* systems = nullptr);
    // Set before the graph is first drawn. An empty path disables persistence.
    bool SetDiagnosticsGraphLayoutFile(const char* path);
    void ShutdownDiagnosticsGraphImGui();
}
