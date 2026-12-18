#pragma once

#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_AssetId.h>

namespace KLS
{
    namespace core
    {
        class Level_MainMenu : public KLS_Level
        {
        public:
            virtual bool create(KLS_Application* app, int id, std::string name) override;
            virtual void ImGuiPreFrame(const double& elapsedtime) override;

            virtual bool onEvent(const KLS_Event& event) override;
            virtual bool onLMousePressed(const KLS_Event& e) override;
            virtual bool onMMousePressed(const KLS_Event& e) override;
            virtual bool onRMousePressed(const KLS_Event& e) override;
            virtual bool onLMouseReleased(const KLS_Event& e) override;
            virtual bool onMMouseReleased(const KLS_Event& e) override;
            virtual bool onRMouseReleased(const KLS_Event& e) override;
            virtual bool onMouseMoved(const KLS_Event& e) override;
            virtual bool onMouseWheel(const KLS_Event& e) override;
            virtual bool onEventKeyboard(const KLS_Event& e) override;
            virtual bool onKeyDown(const KLS_Event& e) override;
            virtual bool onKeyUp(const KLS_Event& e) override;

            bool createEntities();
            bool createStack(int size);
        };

    } // namespace core
} // namespace KLS