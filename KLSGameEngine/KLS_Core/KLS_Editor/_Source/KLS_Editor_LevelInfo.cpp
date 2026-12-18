#include <KLS_Core/KLS_Editor/_Include/KLS_Editor.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <imgui.h>

namespace KLS
{
    namespace core
    {
        void KLS_Editor::showLevelInfo()
        {
            if (!isVisible(KLS_ID_PANE_LEVELINFO)) return;

            if (ImGui::Begin("Level Info###KLS_LevelInfo", &m_Visible[KLS_ID_PANE_LEVELINFO]))
            {
                // Level info contents
            }

            ImGui::End();
        }


    } // namespace core
} // namespace KLS
