#include "KLS_AOE_SystemsPanel.h"

#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticsImGui.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshVisibilitySystem.h>

#include <string>

namespace KLS::aoe
{
    void KLS_AOE_SystemsPanel::draw(KLS::core::KLS_Application& app)
    {
        using namespace KLS::core;
        using Kind = KLS_RegisteredSystemKind;
        if (!m_Open) { DrawDiagnosticsImGui(app.getDiagnostics(), &m_ShowDiagnostics, &app.getSystemManager()); return; }

        ImGui::SetNextWindowPos(ImVec2(30, 70), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(640, 540), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("AOE Systems", &m_Open))
        {
            ImGui::TextUnformatted("F8 toggles diagnostics. F9 toggles systems. F10 restores ImGui.");
            ImGui::Checkbox("Engine diagnostics", &m_ShowDiagnostics);
            bool paused = app.isSimulationPaused();
            if (ImGui::Checkbox("Pause simulation", &paused)) app.requestSimulationPaused(paused);
            ImGui::SameLine();
            ImGui::BeginDisabled(!app.isSimulationPaused());
            if (ImGui::Button("Step one tick")) app.requestSimulationStep();
            ImGui::EndDisabled();

            auto& manager = app.getSystemManager();
            auto* visibility = app.getRenderPreparationGraph().findSystem<KLS_MeshVisibilitySystem>(
                KLS_RenderPreparationScope::VIEW, KLS_MeshVisibilitySystem::kSystemName);
            if (ImGui::CollapsingHeader("Mesh culling"))
            {
                constexpr const char* modes[]{ "None", "Distance", "Frustum", "Distance + frustum" };
                constexpr KLS_MeshVisibilityMode values[]{ KLS_MeshVisibilityMode::NONE, KLS_MeshVisibilityMode::DISTANCE,
                    KLS_MeshVisibilityMode::FRUSTUM, KLS_MeshVisibilityMode::DISTANCE_AND_FRUSTUM };
                if (!visibility) ImGui::TextUnformatted("Visibility system unavailable.");
                else
                {
                    int selected = 0;
                    for (int i = 0; i < 4; ++i) if (visibility->getMode() == values[i]) selected = i;
                    bool changed = ImGui::Combo("Mode", &selected, modes, 4);
                    const bool distanceChanged = ImGui::DragFloat("Distance", &m_CullDistance, 1.0f, 1.0f, 100000.0f, "%.1f");
                    if (changed || distanceChanged) app.requestMeshVisibilityMode(values[selected], m_CullDistance);
                }
            }

            ImGui::Separator();
            ImGui::TextWrapped("Changes apply at the next frame boundary. Waiting systems lack required inputs.");
            const auto entries = manager.getRegisteredSystems();
            constexpr const char* groups[]{ "Fixed simulation", "Frame simulation", "Scene preparation", "View preparation", "Renderers" };
            for (int group = 0; group < 5; ++group)
            {
                if (!ImGui::CollapsingHeader(groups[group], ImGuiTreeNodeFlags_DefaultOpen)) continue;
                if (!ImGui::BeginTable(groups[group], 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable)) continue;
                ImGui::TableSetupColumn("Enabled", ImGuiTableColumnFlags_WidthFixed, 62);
                ImGui::TableSetupColumn("Paused", ImGuiTableColumnFlags_WidthFixed, 58);
                ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, 66);
                ImGui::TableSetupColumn("System");
                ImGui::TableHeadersRow();
                for (const auto& entry : entries)
                {
                    const int entryGroup = entry.m_Kind == Kind::SIMULATION ?
                        (entry.m_Phase == KLS_SystemPhase::FIXED_UPDATE ? 0 : 1) :
                        entry.m_Kind == Kind::SCENE_PREPARATION ? 2 : entry.m_Kind == Kind::VIEW_PREPARATION ? 3 : 4;
                    if (entryGroup != group) continue;
                    ImGui::PushID(entry.m_Name.c_str());
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    bool enabled = entry.m_Enabled;
                    std::string error;
                    if (ImGui::Checkbox("##enabled", &enabled))
                    {
                        if (entry.m_Kind == Kind::SIMULATION)
                            manager.requestSystemEnabled(entry.m_Phase, entry.m_Name, enabled, error);
                        else if (entry.m_Kind == Kind::RENDERER) manager.requestRendererEnabled(entry.m_Name, enabled);
                        else manager.requestRenderPreparationSystemEnabled(
                            entry.m_Kind == Kind::SCENE_PREPARATION ? KLS_RenderPreparationScope::SCENE : KLS_RenderPreparationScope::VIEW,
                            entry.m_Name, enabled, error);
                    }
                    ImGui::TableSetColumnIndex(1);
                    bool systemPaused = entry.m_Paused;
                    if (ImGui::Checkbox("##paused", &systemPaused))
                    {
                        if (entry.m_Kind == Kind::SIMULATION)
                            manager.requestSystemPaused(entry.m_Phase, entry.m_Name, systemPaused, error);
                        else if (entry.m_Kind == Kind::RENDERER) manager.requestRendererPaused(entry.m_Name, systemPaused);
                        else manager.requestRenderPreparationSystemPaused(
                            entry.m_Kind == Kind::SCENE_PREPARATION ? KLS_RenderPreparationScope::SCENE : KLS_RenderPreparationScope::VIEW,
                            entry.m_Name, systemPaused, error);
                    }
                    ImGui::TableSetColumnIndex(2);
                    ImGui::TextUnformatted(!entry.m_Enabled ? "Off" : entry.m_Paused ? "Paused" : entry.m_Ready ? "Ready" : "Waiting");
                    ImGui::TableSetColumnIndex(3);
                    ImGui::TextUnformatted(entry.m_Name.c_str());
                    if (ImGui::IsItemHovered() && !entry.m_Owner.empty()) ImGui::SetTooltip("%s", entry.m_Owner.c_str());
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();
        DrawDiagnosticsImGui(app.getDiagnostics(), &m_ShowDiagnostics, &app.getSystemManager());
    }
}
