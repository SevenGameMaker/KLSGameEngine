#include <KLS_Core/KLS_ImGui/_Include/KLS_DiagnosticsGraphImGui.h>
#include <KLS_Core/KLS_Diagnostics/_Include/KLS_Diagnostics.h>

#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <imgui_node_editor.h>
#include <KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticGraphLayout.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace KLS::core
{
    namespace
    {
        namespace ed = ax::NodeEditor;
        struct GraphState
        {
            ed::EditorContext* m_Editor = nullptr;
            std::unordered_set<KLS_DiagnosticStableId> m_Placed;
            KLS_DiagnosticStableId m_SelectedSystem = 0, m_NavigateTo = 0;
            int m_Filter = 0;
            bool m_Fit = true, m_Focus = false, m_ClearSelection = false;
            std::string m_Error;
            std::string m_LayoutPath = "KLS_PipelineGraph.json";
            KLS_DiagnosticGraphLayout m_Layout;

            std::uintptr_t id(const std::string& key)
            {
                // Editor IDs must remain stable when systems are inserted or removed.
                const auto value = static_cast<std::uintptr_t>(KLS_DiagnosticId(key));
                return value ? value : 1;
            }
        };
        GraphState& graphState() { static GraphState state; return state; }
        std::size_t loadEditorSettings(char* destination, void* user)
        {
            const auto& data = static_cast<GraphState*>(user)->m_Layout.data();
            if (destination && !data.empty()) std::copy(data.begin(), data.end(), destination);
            return data.size();
        }

        bool saveEditorSettings(const char* data, std::size_t size, ed::SaveReasonFlags, void* user)
        {
            return static_cast<GraphState*>(user)->m_Layout.save(std::string_view(data, size));
        }

        std::string systemKey(const KLS_DiagnosticSystem& system) { return std::to_string(system.m_Id); }
        std::string portKey(const KLS_DiagnosticSystem& system, bool output, std::size_t index)
        { return systemKey(system) + (output ? "/out/" : "/in/") +
            std::to_string(KLS_DiagnosticId(output ? system.m_Outputs[index] : system.m_Inputs[index])); }
        int phaseIndex(const std::string& phase)
        {
            if (phase == "Fixed") return 1;
            if (phase == "Update") return 2;
            if (phase == "Scene") return 3;
            if (phase == "View") return 4;
            if (phase == "Renderer") return 5;
            return 0;
        }
        const char* executionStatus(KLS_DiagnosticExecutionStatus status)
        {
            switch (status)
            {
            case KLS_DiagnosticExecutionStatus::Executed: return "Executed";
            case KLS_DiagnosticExecutionStatus::Disabled: return "Disabled";
            case KLS_DiagnosticExecutionStatus::Paused: return "Paused";
            case KLS_DiagnosticExecutionStatus::MissingInput: return "Missing input";
            case KLS_DiagnosticExecutionStatus::Fallback: return "Fallback unused";
            case KLS_DiagnosticExecutionStatus::Failed: return "Failed";
            default: return "Not observed";
            }
        }
        bool requestState(KLS_SystemManager& manager, const KLS_DiagnosticSystem& system,
            bool value, bool pause, std::string& error)
        {
            if (system.m_Phase == "Fixed" || system.m_Phase == "Update")
            {
                const auto phase = system.m_Phase == "Fixed" ? KLS_SystemPhase::FIXED_UPDATE : KLS_SystemPhase::UPDATE;
                return pause ? manager.requestSystemPaused(phase, system.m_Name, value, error) :
                    manager.requestSystemEnabled(phase, system.m_Name, value, error);
            }
            if (system.m_Phase == "Scene" || system.m_Phase == "View")
            {
                const auto scope = system.m_Phase == "Scene" ? KLS_RenderPreparationScope::SCENE : KLS_RenderPreparationScope::VIEW;
                return pause ? manager.requestRenderPreparationSystemPaused(scope, system.m_Name, value, error) :
                    manager.requestRenderPreparationSystemEnabled(scope, system.m_Name, value, error);
            }
            if (system.m_Phase == "Renderer")
            {
                const bool ok = pause ? manager.requestRendererPaused(system.m_Name, value) :
                    manager.requestRendererEnabled(system.m_Name, value);
                if (!ok) error = "Renderer state change was rejected";
                return ok;
            }
            error = "Unknown system phase";
            return false;
        }
        void showLink(const KLS_DiagnosticSnapshot& snapshot, const KLS_DiagnosticLink& link)
        {
            if (link.m_FromSystem >= snapshot.m_Systems.size() || link.m_ToSystem >= snapshot.m_Systems.size()) return;
            const auto& from = snapshot.m_Systems[link.m_FromSystem];
            const auto& to = snapshot.m_Systems[link.m_ToSystem];
            if (link.m_FromPort >= from.m_Outputs.size()) return;
            ImGui::TextUnformatted(from.m_Name.c_str());
            ImGui::TextWrapped("Packet: %s", from.m_Outputs[link.m_FromPort].c_str());
            ImGui::TextUnformatted(to.m_Name.c_str());
            ImGui::Text("Schedule: %s", link.m_Active ? "Ready" : "Unavailable");
            if (link.m_HasSample)
                ImGui::Text("Producer output %llu items in frame %llu",
                    static_cast<unsigned long long>(link.m_Count), static_cast<unsigned long long>(link.m_Frame));
            else ImGui::TextUnformatted("No detailed output sample.");
        }
        void navigateTo(GraphState& state, const KLS_DiagnosticSystem& target)
        {
            state.m_Filter = 0;
            state.m_NavigateTo = target.m_Id;
            state.m_SelectedSystem = target.m_Id;
        }
        void inspectConnections(const KLS_DiagnosticSnapshot& snapshot, const KLS_DiagnosticSystem& system, GraphState& state)
        {
            if (!ImGui::CollapsingHeader("Connections")) return;
            for (const auto& link : snapshot.m_Links)
            {
                if (link.m_FromSystem >= snapshot.m_Systems.size() || link.m_ToSystem >= snapshot.m_Systems.size()) continue;
                const auto& from = snapshot.m_Systems[link.m_FromSystem];
                const auto& to = snapshot.m_Systems[link.m_ToSystem];
                const bool incoming = to.m_Id == system.m_Id;
                if (!incoming && from.m_Id != system.m_Id) continue;
                const auto& other = incoming ? from : to;
                ImGui::PushID(static_cast<int>(link.m_Id >> 32));
                ImGui::PushID(static_cast<int>(link.m_Id & 0xffffffffu));
                if (ImGui::SmallButton(incoming ? "Go to producer" : "Go to consumer")) navigateTo(state, other);
                ImGui::SameLine();
                ImGui::Text("%s %s", incoming ? "<" : ">", other.m_Name.c_str());
                if (ImGui::IsItemHovered())
                {
                    ImGui::BeginTooltip();
                    showLink(snapshot, link);
                    ImGui::EndTooltip();
                }
                ImGui::PopID();
                ImGui::PopID();
            }
        }
        void inspectSystem(const KLS_DiagnosticSnapshot& snapshot, const KLS_DiagnosticSystem& system,
            KLS_SystemManager* manager, GraphState& state)
        {
            ImGui::Separator();
            ImGui::Text("%s  |  %s", system.m_Name.c_str(), system.m_Phase.c_str());
            ImGui::Text("Owner: %s   State: %s", system.m_Owner.c_str(), system.m_State.c_str());
            if (manager)
            {
                bool enabled = system.m_Enabled, paused = system.m_Paused;
                if (ImGui::Checkbox("Enabled", &enabled))
                {
                    state.m_Error.clear();
                    requestState(*manager, system, enabled, false, state.m_Error);
                }
                ImGui::SameLine();
                if (ImGui::Checkbox("Paused", &paused))
                {
                    state.m_Error.clear();
                    requestState(*manager, system, paused, true, state.m_Error);
                }
                if (!state.m_Error.empty()) ImGui::TextWrapped("%s", state.m_Error.c_str());
            }
            const auto& execution = system.m_LastExecution;
            ImGui::Text("Frame %llu  |  %s  |  %llu calls / %llu skips",
                static_cast<unsigned long long>(execution.m_Frame), executionStatus(execution.m_Status),
                static_cast<unsigned long long>(execution.m_Calls), static_cast<unsigned long long>(execution.m_Skips));
            if (!system.m_Reason.empty()) ImGui::TextWrapped("%s", system.m_Reason.c_str());
            const auto metric = std::find_if(snapshot.m_Metrics.begin(), snapshot.m_Metrics.end(),
                [&system](const auto& m) { return m.m_Id == system.m_TimingMetric && m.m_Count; });
            if (metric != snapshot.m_Metrics.end())
                ImGui::Text("CPU last %.3f ms  |  avg %.3f ms  |  max %.3f ms", metric->m_Last, metric->m_Average, metric->m_Max);
            for (std::size_t i = 0; i < system.m_Inputs.size(); ++i)
            {
                ImGui::Text("In %s: %s", i < system.m_InputRequired.size() && system.m_InputRequired[i] ? "required" : "optional",
                    system.m_Inputs[i].c_str());
                if (execution.m_HasPacketSamples && i < execution.m_Inputs.size())
                    ImGui::Text("  %llu items%s", static_cast<unsigned long long>(execution.m_Inputs[i].m_Count),
                        execution.m_Inputs[i].m_Available ? "" : " (unavailable)");
            }
            for (std::size_t i = 0; i < system.m_Outputs.size(); ++i)
            {
                ImGui::Text("Out: %s", system.m_Outputs[i].c_str());
                if (execution.m_HasPacketSamples && i < execution.m_Outputs.size())
                    ImGui::Text("  %llu items published", static_cast<unsigned long long>(execution.m_Outputs[i].m_Count));
            }
            inspectConnections(snapshot, system, state);
        }
        const char* shortType(const std::string& type)
        {
            const char* text = type.c_str();
            if (type.starts_with("struct ")) text += 7;
            else if (type.starts_with("class ")) text += 6;
            return text;
        }
    }

    void DrawDiagnosticsGraphImGui(const KLS_DiagnosticSnapshot& snapshot, KLS_SystemManager* systems)
    {
        auto& state = graphState();
        if (!state.m_Editor)
        {
            ed::Config config;
            state.m_Layout.load(state.m_LayoutPath);
            if (!state.m_Layout.data().empty()) state.m_Fit = false;
            config.SettingsFile = nullptr;
            if (!state.m_LayoutPath.empty())
            {
                config.LoadSettings = loadEditorSettings;
                config.SaveSettings = saveEditorSettings;
            }
            config.UserPointer = &state;
            state.m_Editor = ed::CreateEditor(&config);
        }
        if (!state.m_Editor) return;

        constexpr const char* filters[]{ "All", "Fixed", "Update", "Scene", "View", "Renderer" };
        if (ImGui::Combo("Phase", &state.m_Filter, filters, 6))
        {
            state.m_Focus = false;
            state.m_Fit = true;
        }
        ImGui::SameLine();
        if (ImGui::Checkbox("Focus neighbors", &state.m_Focus)) state.m_Fit = true;
        ImGui::SameLine();
        if (ImGui::Button("Fit graph")) state.m_Fit = true;
        ImGui::SameLine();
        if (ImGui::Button("Clear selection"))
        {
            state.m_SelectedSystem = 0;
            state.m_ClearSelection = true;
            state.m_Fit = true;
        }
        ImGui::TextUnformatted("Declared dependencies. Select a node to inspect. Detailed collection samples packet counts.");
        if (!state.m_Layout.error().empty()) ImGui::TextWrapped("%s", state.m_Layout.error().c_str());
        const auto count = snapshot.m_Systems.size();
        if (!count) { ImGui::TextUnformatted("No systems available."); return; }

        std::vector<int> depth(count, 0);
        int widths[6]{ 0, 1, 1, 1, 1, 1 };
        for (const auto& link : snapshot.m_Links)
        {
            if (link.m_FromSystem >= count || link.m_ToSystem >= count || link.m_FromSystem >= link.m_ToSystem) continue;
            const int from = phaseIndex(snapshot.m_Systems[link.m_FromSystem].m_Phase);
            const int to = phaseIndex(snapshot.m_Systems[link.m_ToSystem].m_Phase);
            if (from == to && to > 0)
                depth[link.m_ToSystem] = (std::max)(depth[link.m_ToSystem], depth[link.m_FromSystem] + 1);
        }
        for (std::size_t i = 0; i < count; ++i)
        {
            const int phase = phaseIndex(snapshot.m_Systems[i].m_Phase);
            widths[phase] = (std::max)(widths[phase], depth[i] + 1);
        }
        int offsets[6]{};
        for (int i = 1; i < 6; ++i) offsets[i] = offsets[i - 1] + widths[i - 1];
        std::vector<float> rowY(static_cast<std::size_t>(offsets[5] + widths[5]), 0.0f);
        std::vector<bool> visible(count, false);
        std::unordered_set<KLS_DiagnosticStableId> neighborhood;
        if (state.m_Focus && state.m_SelectedSystem)
        {
            neighborhood.insert(state.m_SelectedSystem);
            for (const auto& link : snapshot.m_Links)
            {
                if (link.m_FromSystem >= count || link.m_ToSystem >= count) continue;
                const auto& from = snapshot.m_Systems[link.m_FromSystem];
                const auto& to = snapshot.m_Systems[link.m_ToSystem];
                if (from.m_Id == state.m_SelectedSystem || to.m_Id == state.m_SelectedSystem)
                { neighborhood.insert(from.m_Id); neighborhood.insert(to.m_Id); }
            }
        }
        ImGui::BeginChild("PipelineCanvas", ImVec2(0, (std::max)(150.0f, ImGui::GetContentRegionAvail().y - 210.0f)), true);
        ed::SetCurrentEditor(state.m_Editor);
        ed::Begin("KLS Pipeline Graph");
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& system = snapshot.m_Systems[i];
            const int phase = phaseIndex(system.m_Phase);
            const int column = offsets[phase] + depth[i];
            const float y = rowY[column];
            rowY[column] += 110.0f + 23.0f * static_cast<float>(system.m_Inputs.size() + system.m_Outputs.size());
            if (neighborhood.empty() && state.m_Filter && state.m_Filter != phase) continue;
            if (!neighborhood.empty() && !neighborhood.contains(system.m_Id)) continue;
            visible[i] = true;
            const auto key = systemKey(system);
            const auto rawId = state.id("node/" + key);
            const bool newNode = state.m_Placed.insert(system.m_Id).second;
            if (newNode && !state.m_Layout.hasNode(rawId))
            {
                ed::SetNodePosition(ed::NodeId{rawId}, ImVec2(column * 340.0f, y));
            }
            ed::BeginNode(ed::NodeId{rawId});
            ImGui::TextUnformatted(system.m_Name.c_str());
            const ImVec4 color = system.m_State == "Ready" ? ImVec4(0.35f, 0.85f, 0.45f, 1) :
                system.m_State == "Waiting" ? ImVec4(1, 0.65f, 0.25f, 1) : ImVec4(0.6f, 0.6f, 0.6f, 1);
            ImGui::TextColored(color, "%s  |  %s", system.m_Phase.c_str(), system.m_State.c_str());
            if (system.m_TimingMetric)
            {
                const auto metric = std::find_if(snapshot.m_Metrics.begin(), snapshot.m_Metrics.end(),
                    [&system](const auto& m) { return m.m_Id == system.m_TimingMetric && m.m_Count; });
                if (metric != snapshot.m_Metrics.end()) ImGui::Text("CPU avg %.3f ms", metric->m_Average);
            }
            for (std::size_t p = 0; p < system.m_Inputs.size(); ++p)
            {
                ed::BeginPin(ed::PinId{state.id("pin/" + portKey(system, false, p))}, ed::PinKind::Input);
                ImGui::Text("< %s %s", p < system.m_InputRequired.size() && !system.m_InputRequired[p] ? "optional" : "in",
                    shortType(system.m_Inputs[p]));
                ed::EndPin();
            }
            for (std::size_t p = 0; p < system.m_Outputs.size(); ++p)
            {
                ed::BeginPin(ed::PinId{state.id("pin/" + portKey(system, true, p))}, ed::PinKind::Output);
                if (system.m_LastExecution.m_HasPacketSamples && p < system.m_LastExecution.m_Outputs.size())
                    ImGui::Text("> %s [%llu]", shortType(system.m_Outputs[p]),
                        static_cast<unsigned long long>(system.m_LastExecution.m_Outputs[p].m_Count));
                else ImGui::Text("> %s", shortType(system.m_Outputs[p]));
                ed::EndPin();
            }
            ed::EndNode();
        }
        for (const auto& link : snapshot.m_Links)
        {
            if (link.m_FromSystem >= count || link.m_ToSystem >= count ||
                !visible[link.m_FromSystem] || !visible[link.m_ToSystem]) continue;
            const auto& from = snapshot.m_Systems[link.m_FromSystem];
            const auto& to = snapshot.m_Systems[link.m_ToSystem];
            if (link.m_FromPort >= from.m_Outputs.size() || link.m_ToPort >= to.m_Inputs.size()) continue;
            const auto out = state.id("pin/" + portKey(from, true, link.m_FromPort));
            const auto in = state.id("pin/" + portKey(to, false, link.m_ToPort));
            const auto id = state.id("link/" + std::to_string(link.m_Id));
            ed::Link(ed::LinkId{id}, ed::PinId{out}, ed::PinId{in},
                link.m_Active ? ImVec4(0.35f, 0.8f, 0.5f, 1) : ImVec4(0.45f, 0.45f, 0.45f, 1), 2.0f);
        }
        if (state.m_Fit) { ed::NavigateToContent(0); state.m_Fit = false; }
        ed::End();
        if (state.m_ClearSelection)
        {
            ed::ClearSelection();
            state.m_ClearSelection = false;
        }
        if (state.m_NavigateTo)
        {
            const auto node = std::find_if(snapshot.m_Systems.begin(), snapshot.m_Systems.end(),
                [&](const auto& system) { return system.m_Id == state.m_NavigateTo; });
            if (node == snapshot.m_Systems.end()) state.m_NavigateTo = 0;
            else if (visible[static_cast<std::size_t>(node - snapshot.m_Systems.begin())])
            {
                ed::ClearSelection();
                ed::SelectNode(ed::NodeId{state.id("node/" + systemKey(*node))});
                ed::NavigateToSelection(false, 0.2f);
                state.m_NavigateTo = 0;
            }
        }
        ed::NodeId selected;
        ed::LinkId selectedLink;
        const bool hasSelection = ed::GetSelectedNodes(&selected, 1) > 0;
        const bool hasLink = ed::GetSelectedLinks(&selectedLink, 1) > 0;
        const auto hoveredLink = ed::GetHoveredLink();
        ed::SetCurrentEditor(nullptr);
        ImGui::EndChild();

        state.m_SelectedSystem = 0;
        if (hasSelection)
        {
            for (const auto& system : snapshot.m_Systems)
                if (state.id("node/" + systemKey(system)) == selected.Get())
                {
                    state.m_SelectedSystem = system.m_Id;
                    inspectSystem(snapshot, system, systems, state);
                    break;
                }
        }
        else if (hasLink)
        {
            for (const auto& link : snapshot.m_Links)
                if (state.id("link/" + std::to_string(link.m_Id)) == selectedLink.Get())
                {
                    ImGui::Separator();
                    showLink(snapshot, link);
                    if (link.m_FromSystem < count && ImGui::SmallButton("Go to producer"))
                        navigateTo(state, snapshot.m_Systems[link.m_FromSystem]);
                    ImGui::SameLine();
                    if (link.m_ToSystem < count && ImGui::SmallButton("Go to consumer"))
                        navigateTo(state, snapshot.m_Systems[link.m_ToSystem]);
                    break;
                }
        }
        else ImGui::TextUnformatted("Select a system or connection to inspect it.");
        if (hoveredLink)
            for (const auto& link : snapshot.m_Links)
                if (state.id("link/" + std::to_string(link.m_Id)) == hoveredLink.Get())
                {
                    ImGui::BeginTooltip();
                    showLink(snapshot, link);
                    ImGui::EndTooltip();
                    break;
                }
    }

    bool SetDiagnosticsGraphLayoutFile(const char* path)
    {
        auto& state = graphState();
        if (state.m_Editor || !path) return false;
        state.m_LayoutPath = path;
        return true;
    }

    void ShutdownDiagnosticsGraphImGui()
    {
        auto& state = graphState();
        if (state.m_Editor) ed::DestroyEditor(state.m_Editor);
        auto path = std::move(state.m_LayoutPath);
        state = {};
        state.m_LayoutPath = std::move(path);
    }
}
