#include <KLS_Core/KLS_Editor/_Include/KLS_Editor.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <imgui.h>

namespace KLS
{
    namespace core
    {
        void KLS_Editor ::showAssets()
        {
            if (!isVisible(KLS_ID_PANE_ASSETBROWSER)) return;

            if (ImGui::Begin("Assets###KLS_Assets", &m_Visible[KLS_ID_PANE_ASSETBROWSER]))
            {
                // Assets contents
            }

            ImGui::End();
        }


    } // namespace core
} // namespa