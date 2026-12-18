
#include <KLS_Core/KLS_Editor/_Include/KLS_Editor.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <imgui.h>

namespace KLS
{
    namespace core
    {
        void KLS_Editor::showMain()
        {
            showMenubar();
            showToolbar();
            showDockspace();

                showLevelInfo();
                showAssets();
                showSceneHierarchy();
                showComponents();

            ImGui::End();
        }

        void KLS_Editor::showMenubar()
        {
            if (!ImGui::BeginMainMenuBar())
                return;

            if (ImGui::BeginMenu("File"))
            {
                if (ImGui::MenuItem("New")) {}
                if (ImGui::MenuItem("Open")) {}
                if (ImGui::MenuItem("Save")) {}
                if (ImGui::MenuItem("Save As")) {}

                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Edit"))
            {
                if (ImGui::MenuItem("Undo")) {}
                if (ImGui::MenuItem("Redo")) {}
                if (ImGui::MenuItem("create Test Entities")) { createEntities(); }

                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("View"))
            {
                if (ImGui::MenuItem("Level Info", nullptr, m_Visible[KLS_ID_PANE_LEVELINFO]))
                    setVisible(KLS_ID_PANE_LEVELINFO, !m_Visible[KLS_ID_PANE_LEVELINFO]);

                if (ImGui::MenuItem("Assets", nullptr, m_Visible[KLS_ID_PANE_ASSETBROWSER]))
                    setVisible(KLS_ID_PANE_ASSETBROWSER, !m_Visible[KLS_ID_PANE_ASSETBROWSER]);

                if (ImGui::MenuItem("Scene Hierarchy", nullptr, m_Visible[KLS_ID_PANE_SCENEHIERARCHY]))
                    setVisible(KLS_ID_PANE_SCENEHIERARCHY, !m_Visible[KLS_ID_PANE_SCENEHIERARCHY]);

                if (ImGui::MenuItem("Components", nullptr, m_Visible[KLS_ID_PANE_COMPONENTS]))
                    setVisible(KLS_ID_PANE_COMPONENTS, !m_Visible[KLS_ID_PANE_COMPONENTS]);

                ImGui::EndMenu();
            }

            ImGui::EndMainMenuBar();
        }

        void KLS_Editor::showToolbar()
        {
            ImGuiViewport* pViewport = ImGui::GetMainViewport();

            const float menuBarHeight = ImGui::GetFrameHeight();
            const float toolbarHeight = 40.0f;

            ImGui::SetNextWindowPos(
                ImVec2(pViewport->Pos.x, pViewport->Pos.y + menuBarHeight));

            ImGui::SetNextWindowSize(
                ImVec2(pViewport->Size.x, toolbarHeight));

            ImGui::SetNextWindowViewport(pViewport->ID);

            ImGuiWindowFlags windowFlags =
                ImGuiWindowFlags_NoTitleBar |
                ImGuiWindowFlags_NoResize |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoCollapse |
                ImGuiWindowFlags_NoDocking |
                ImGuiWindowFlags_NoSavedSettings;

            ImGui::PushStyleVar(
                ImGuiStyleVar_WindowPadding,
                ImVec2(6.0f, 4.0f));

            ImGui::Begin("##EditorToolbar", nullptr, windowFlags);

            if (ImGui::Button("Save"))
            {
                // Save scene
            }

            ImGui::SameLine();

            if (ImGui::Button("Undo"))
            {
                // Undo
            }

            ImGui::SameLine();

            if (ImGui::Button("Redo"))
            {
                // Redo
            }

            ImGui::SameLine();
            ImGui::Separator();
            ImGui::SameLine();

            if (ImGui::Button("Select"))
            {
                // Selection tool
            }

            ImGui::SameLine();

            if (ImGui::Button("Move"))
            {
                // Move tool
            }

            ImGui::SameLine();

            if (ImGui::Button("Rotate"))
            {
                // Rotation tool
            }

            ImGui::SameLine();

            if (ImGui::Button("Scale"))
            {
                // Scale tool
            }

            ImGui::SameLine();
            ImGui::Separator();
            ImGui::SameLine();

            if (ImGui::Button("Play"))
            {
                // Start simulation
            }

            ImGui::SameLine();

            if (ImGui::Button("Pause"))
            {
                // Pause simulation
            }

            ImGui::SameLine();

            if (ImGui::Button("Stop"))
            {
                // Stop simulation
            }

            ImGui::End();

            ImGui::PopStyleVar();
        }

        void KLS_Editor::showDockspace()
        {
            ImGuiViewport* pViewport = ImGui::GetMainViewport();

            const float menuBarHeight = ImGui::GetFrameHeight();
            const float toolbarHeight = 40.0f;

            ImGui::SetNextWindowPos(
                ImVec2(
                    pViewport->Pos.x,
                    pViewport->Pos.y + menuBarHeight + toolbarHeight));

            ImGui::SetNextWindowSize(
                ImVec2(
                    pViewport->Size.x,
                    pViewport->Size.y - menuBarHeight - toolbarHeight));

            ImGui::SetNextWindowViewport(pViewport->ID);

            ImGuiWindowFlags windowFlags =
                ImGuiWindowFlags_NoDocking |
                ImGuiWindowFlags_NoTitleBar |
                ImGuiWindowFlags_NoCollapse |
                ImGuiWindowFlags_NoResize |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoBringToFrontOnFocus |
                ImGuiWindowFlags_NoNavFocus |
                ImGuiWindowFlags_NoBackground |
                ImGuiWindowFlags_NoSavedSettings;

            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

            std::string name = std::string(getName());
            std::string dockspaceName = name + "MainDockSpace";

            ImGui::Begin(dockspaceName.c_str(), nullptr, windowFlags);

            ImGui::PopStyleVar(3);

            ImGuiID dockspaceId = ImGui::GetID(dockspaceName.c_str());

            ImGui::DockSpace(
                dockspaceId,
                ImVec2(0.0f, 0.0f),
                ImGuiDockNodeFlags_PassthruCentralNode);
        }

    } // namespace core
} // namespace KLS
