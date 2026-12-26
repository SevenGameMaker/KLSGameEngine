#include <KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticsImGui.h>
#include <KLS_Core/KLS_Diagnostics/_Include/KLS_Diagnostics.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_DiagnosticsGraphImGui.h>

#include <algorithm>

namespace KLS::core
{
    void DrawDiagnosticsImGui(KLS_Diagnostics& diagnostics, bool* open, KLS_SystemManager* systems)
    {
        if (open && !*open) return;
        ImGui::SetNextWindowSize(ImVec2(780, 540), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Engine Diagnostics", open))
        {
            constexpr const char* levels[]{ "Off", "Basic", "Timing", "Detailed" };
            int level = static_cast<int>(diagnostics.getLevel());
            if (ImGui::Combo("Collection", &level, levels, 4)) diagnostics.setLevel(static_cast<KLS_DiagnosticLevel>(level));
            const bool reset = ImGui::Button("Reset metric statistics");
            if (reset) diagnostics.resetMetrics();
            // Snapshot construction computes percentiles. Refresh at most four times per second.
            static const KLS_Diagnostics* cachedSource = nullptr;
            static KLS_DiagnosticSnapshot cached;
            static double nextRefresh = 0;
            const double now = ImGui::GetTime();
            if (cachedSource != &diagnostics || now >= nextRefresh || reset || cached.m_Level != diagnostics.getLevel())
            {
                cached = diagnostics.snapshot();
                cachedSource = &diagnostics;
                nextRefresh = now + 0.25;
            }
            const auto& snapshot = cached;
            if (snapshot.m_Level == KLS_DiagnosticLevel::OFF) ImGui::TextUnformatted("Collection is disabled.");
            else if (ImGui::BeginTabBar("DiagnosticsTabs"))
            {
                if (ImGui::BeginTabItem("Systems"))
                {
                    if (ImGui::BeginTable("DiagnosticSystems", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY))
                    {
                        ImGui::TableSetupColumn("System");
                        ImGui::TableSetupColumn("Phase");
                        ImGui::TableSetupColumn("State");
                        ImGui::TableSetupColumn("Calls / skips");
                        ImGui::TableSetupColumn("CPU avg (ms)");
                        ImGui::TableHeadersRow();
                        for (const auto& system : snapshot.m_Systems)
                        {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::TextUnformatted(system.m_Name.c_str());
                            if (ImGui::IsItemHovered())
                            {
                                ImGui::BeginTooltip();
                                ImGui::Text("Owner: %s", system.m_Owner.c_str());
                                if (!system.m_Reason.empty()) ImGui::TextWrapped("%s", system.m_Reason.c_str());
                                for (const auto& input : system.m_Inputs) ImGui::Text("Input: %s", input.c_str());
                                for (const auto& output : system.m_Outputs) ImGui::Text("Output: %s", output.c_str());
                                ImGui::EndTooltip();
                            }
                            ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(system.m_Phase.c_str());
                            ImGui::TableSetColumnIndex(2); ImGui::TextUnformatted(system.m_State.c_str());
                            ImGui::TableSetColumnIndex(3);
                            ImGui::Text("%llu / %llu", static_cast<unsigned long long>(system.m_Executions),
                                static_cast<unsigned long long>(system.m_Skips));
                            ImGui::TableSetColumnIndex(4);
                            const auto metric = std::find_if(snapshot.m_Metrics.begin(), snapshot.m_Metrics.end(),
                                [&system](const auto& value) { return value.m_Id == system.m_TimingMetric && value.m_Count; });
                            if (metric != snapshot.m_Metrics.end()) ImGui::Text("%.3f", metric->m_Average);
                            else ImGui::TextUnformatted("-");
                        }
                        ImGui::EndTable();
                    }
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Pipeline Graph"))
                {
                    DrawDiagnosticsGraphImGui(snapshot, systems);
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Metrics"))
                {
                    if (ImGui::BeginTable("DiagnosticMetrics", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY))
                    {
                        ImGui::TableSetupColumn("Category / metric");
                        ImGui::TableSetupColumn("Last");
                        ImGui::TableSetupColumn("Average");
                        ImGui::TableSetupColumn("Max");
                        ImGui::TableSetupColumn("P95");
                        ImGui::TableHeadersRow();
                        for (const auto& metric : snapshot.m_Metrics)
                        {
                            if (!metric.m_Count) continue;
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            const char* unit = metric.m_Unit == KLS_DiagnosticUnit::MILLISECONDS ? "ms" :
                                metric.m_Unit == KLS_DiagnosticUnit::BYTES ? "bytes" :
                                metric.m_Unit == KLS_DiagnosticUnit::COUNT ? "count" : "value";
                            const char* domain = metric.m_Domain == KLS_DiagnosticDomain::CPU ? "CPU" :
                                metric.m_Domain == KLS_DiagnosticDomain::GPU ? "GPU" : "general";
                            ImGui::Text("%s / %s [%s, %s]", metric.m_Category.c_str(), metric.m_Name.c_str(), unit, domain);
                            ImGui::TableSetColumnIndex(1); ImGui::Text("%.3f", metric.m_Last);
                            ImGui::TableSetColumnIndex(2); ImGui::Text("%.3f", metric.m_Average);
                            ImGui::TableSetColumnIndex(3); ImGui::Text("%.3f", metric.m_Max);
                            ImGui::TableSetColumnIndex(4);
                            if (metric.m_HasPercentiles) ImGui::Text("%.3f", metric.m_P95);
                            else ImGui::TextUnformatted("-");
                        }
                        ImGui::EndTable();
                    }
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Events"))
                {
                    for (const auto& event : snapshot.m_Events)
                        ImGui::TextWrapped("[%s] %s", event.m_Category.c_str(), event.m_Message.c_str());
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        ImGui::End();
    }
}
