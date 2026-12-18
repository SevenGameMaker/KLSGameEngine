#pragma once

#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_Editor/_Include/KLS_Editor_IDs.h>

namespace KLS
{
    namespace core
    {
        enum class KLS_SelectionType : uint8_t
        {
            None,
            Entity,
            Component
        };

		// information about the currently selected info in the editor (entity, component, etc.)
        struct KLS_SelectedInfo
        {
			bool m_Dirty = false; // flag to indicate if the selected info has changed
            KLS_Entity selectedEntity;
			std::string m_ComponentName = KLS_DEFAULT_STRING;
			KLS_SelectionType m_Type = KLS_SelectionType::None;
        };

        // A level owns the scene ECS world. The active level is selected and owned by the application.
        class KLS_Editor : public KLS_Level
        {
        private:
			KLS_SelectedInfo m_SelectedInfo; // information about the currently selected info in the editor (entity, component, etc.)

        public:
			// manipulate the selectedinfo struct
			void setSelectedInfo(KLS_SelectedInfo info) { m_SelectedInfo = info; m_SelectedInfo.m_Dirty = true; }
            KLS_SelectedInfo getSelectedInfo() const { return m_SelectedInfo; }
            std::vector<std::string> getComponentNamesFromEntity(KLS_Entity entity);

        public:
            // override the base class create method to setup the level and ECS world
            virtual bool create(KLS_Application* app, int id, std::string name);

            // override the base class ImGuiPreFrame method to draw the level's Dear ImGui windows and controls
            virtual void ImGuiPreFrame(const double& elapsedtime);

            // event overrides
            virtual bool onEvent(const KLS_Event& event);
            virtual bool onLMousePressed(const KLS_Event& e);
            virtual bool onMMousePressed(const KLS_Event& e);
            virtual bool onRMousePressed(const KLS_Event& e);
            virtual bool onLMouseReleased(const KLS_Event& e);
            virtual bool onMMouseReleased(const KLS_Event& e);
            virtual bool onRMouseReleased(const KLS_Event& e);
            virtual bool onMouseMoved(const KLS_Event& e);
            virtual bool onMouseWheel(const KLS_Event& e);
            virtual bool onEventKeyboard(const KLS_Event& e);
            virtual bool onKeyDown(const KLS_Event& e);
            virtual bool onKeyUp(const KLS_Event& e);

        private:
            // imgui panel visibility
            bool m_Visible[20] = { true,true,true,true,true,true,true,true,true,true }; // visibility flags for the level's Dear ImGui windows
            void setVisible(int index, bool visible) { if (index >= 0 && index < 20) m_Visible[index] = visible; }
            bool isVisible(int index) const { return (index >= 0 && index < 20) ? m_Visible[index] : false; }
                void showMain();
                void showMenubar();
				void showToolbar();
				void showDockspace();
                void showLevelInfo();
	    		void showAssets();
                void showSceneHierarchy();
                void showComponents();


                bool createEntities();
                bool createStack(int size);
        };

    } // namespace core
} // namespace KLS
