#pragma once

#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/_Include/KLS_WindowCreationParameters.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/KLS_Window.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace KLS
{
    namespace core
    {
        class KLS_Application;

        struct KLS_CameraSnapshot
        {
            KLS::core::KLSC_Transform m_Transform;
            KLS::core::KLSC_Camera m_Camera;
            bool m_Valid = false;
        };

        // Owns view-to-camera bindings, camera snapshots, and camera input capture.
        class KLS_CameraViewService final
        {
        public:
            KLS_CameraViewService();
            const KLS_CameraSnapshot* getSnapshot(KLS_ViewId viewId) const noexcept;
            bool updateSnapshots(KLS_Application& app, std::string& error);
            bool setActiveCameraForView(KLS_Application& app, KLS_ViewId viewId, KLS_Entity cameraEntity);
            bool clearActiveCameraForView(KLS_Application& app, KLS_ViewId viewId);
            KLS_Entity getActiveCameraForView(KLS_ViewId viewId) const noexcept;
            void forgetCameraSelectionsForLevel(int levelId) noexcept;
            void forgetCameraSelectionsForView(KLS_Application& app, KLS_ViewId viewId);
            bool onActiveLevelChanged(KLS_Application& app);
            void handleInputEvent(KLS_Application& app, const KLS_Event& event);
            void resetInput() noexcept { m_CameraInputStates.clear(); }
            void reset() noexcept;

        private:
            struct State
            {
                std::unordered_map<KLS_ViewId, KLS_Entity> m_ActiveCameras;
                std::unordered_map<KLS_ViewId, KLS_CameraSnapshot> m_Snapshots;
                std::unordered_map<int, std::unordered_map<KLS_ViewId, KLS_Entity>> m_CamerasByLevel;
                int m_ActiveLevelId = -1;
            };
            struct CameraInputState
            {
                KLS_Entity m_CameraEntity;
                KLS_ViewId m_ViewId = KLS_INVALID_VIEW_ID;
                bool m_Active = false;
                bool m_HasLastMousePosition = false;
                int m_LastMouseX = 0;
                int m_LastMouseY = 0;
            };
            void cancelCameraInputForView(KLS_Application& app, KLS_ViewId viewId);
            State m_State;
            std::unordered_map<KLS_WindowId, CameraInputState> m_CameraInputStates;
        };

        class KLS_System_CameraView final : public KLS::core::KLS_System
        {
        public:
            KLS_System_CameraView(KLS::core::KLS_Application* app, KLS_CameraViewService& service) : KLS::core::KLS_System(app), m_Service(service) {}
            const char* getName() const noexcept override { return "HelloWorld Camera View System"; }
            bool updateWhileSimulationPaused() const noexcept override { return true; }
            bool update(const KLS::core::KLS_SystemUpdateContext&, std::string&) override;
        private: KLS_CameraViewService& m_Service;
        };



	} // namespace core
} // namespace KLS
