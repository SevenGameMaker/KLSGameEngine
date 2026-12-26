#include "KLS_AOEApp.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_DiagnosticsGraphImGui.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>

#include "KLS_AOE_IDs.h"
#include <KLS_Core/KLS_Editor/_Include/KLS_Editor_IDs.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include "Level_MainMenu.h"
#include "Level_Game.h"
#include "Level_Test_Foundation.h"

namespace KLS::aoe
{
    static constexpr KLS::core::KLS_ViewId k_MainViewId = 1;

    void KLS_AOEApp::ImGuiPreFrame(const double& elapsedtime)
    {
        KLS_Application::ImGuiPreFrame(elapsedtime);
        m_SystemsPanel.draw(*this);
    }

    bool KLS_AOEApp::create(KLS::core::KLS_EngineCreationParameters& params)
    {
        KLS::core::SetDiagnosticsGraphLayoutFile("KLS_AOE_PipelineGraph.json");
        if (!KLS::core::KLS_Application::create(params)) return KLS_FAILURE;

        if (!getSystemManager().setFixedStepSeconds(0.05)) return KLS_FAILURE;

        SetGameDatabase(std::make_unique<KLS::core::KLS_GameDatabase>());

        KLS::core::KLS_WindowCreationParameters window;
        window.m_WindowId = k_MainWindowId;
        window.m_Title = L"KLS AOE - Engine Usability Sample";
        window.m_Width = 1440;
        window.m_Height = 900;
        window.m_EventHandler = this;
        KLS_CHECK(createWindow(window), "Failed to create the main application window", KLS_FAILURE);

        KLS::core::KLS_ViewportRect defaultViewport;
        defaultViewport.m_X = 0.0f; defaultViewport.m_Y = 0.0f;
        defaultViewport.m_Width = 1.0f; defaultViewport.m_Height = 1.0f;
        defaultViewport.m_ViewId = k_MainViewId;
        if (!setWindowViewports(k_MainWindowId, { defaultViewport }))
        {
            KLS_ERROR("KLS_AOEApp::create: failed to register default viewport");
            return KLS_FAILURE;
        }

        // 1. Main Menu
        KLS::core::Level_MainMenu* level = new KLS::core::Level_MainMenu();
        level->initialize();
        if (!level->create(this, KLS_ID_MAINMENU, "MainMenu")) { level->cleanup(); delete level; return KLS_FAILURE; }
        getLevelManager()->addLevel(level, true);

        // 2. Game Level
        KLS::core::Level_Game* level1 = new KLS::core::Level_Game();
        level1->initialize();
        if (!level1->create(this, KLS_ID_GAME, "Game")) { level1->cleanup(); delete level1; return KLS_FAILURE; }
        getLevelManager()->addLevel(level1, false);

        // 3. Foundation Test Level
        KLS::core::Level_Test_Foundation* testLevel = new KLS::core::Level_Test_Foundation();
        testLevel->initialize();
        if (!testLevel->create(this, KLS_ID_TEST_FOUNDATION, "TestFoundation")) { testLevel->cleanup(); delete testLevel; return KLS_FAILURE; }
        getLevelManager()->addLevel(testLevel, false);

        KLS_CHECK(onActiveLevelChanged(), "Failed to bind the default level camera to the AOE window view", KLS_FAILURE);

        if (auto* lm = getLevelManager())
        {
            if (auto* active = lm->getActiveLevel())
            {
                const KLS::core::KLS_Entity activeCamera = active->getActiveCameraEntity();
                if (activeCamera.isValid())
                    setActiveCameraForView(k_MainViewId, activeCamera);
            }
        }
        return KLS_SUCCESS;
    }

    bool KLS_AOEApp::postCreate()
    {
        KLS_CHECK(KLS::core::KLS_Application::postCreate(), "Failed to post-create the KLS AOE application", KLS_FAILURE);
        return KLS_SUCCESS;
    }

    void KLS_AOEApp::frame(const double& elapsedSeconds)
    {
        KLS::core::KLS_Application::frame(elapsedSeconds);
    }

    bool KLS_AOEApp::cleanup()
    {
        return KLS::core::KLS_Application::cleanup();
    }

    bool KLS_AOEApp::onKeyDown(const KLS::core::KLS_Event& e)
    {
        switch (e.Keyboard.Key)
        {
        case KLS::core::KLS_KEYCODE::KEY_F8:
            m_SystemsPanel.toggleDiagnostics(); break;
        case KLS::core::KLS_KEYCODE::KEY_F9:
            m_SystemsPanel.toggle(); break;
        case KLS::core::KLS_KEYCODE::KEY_F10:
        {
            auto& systems = getSystemManager();
            std::string error;
            systems.requestRenderPreparationSystemEnabled(KLS::core::KLS_RenderPreparationScope::SCENE,
                "KLS ImGui Draw Packet System", true, error);
            systems.requestRenderPreparationSystemPaused(KLS::core::KLS_RenderPreparationScope::SCENE,
                "KLS ImGui Draw Packet System", false, error);
            systems.requestRendererEnabled("KLS ImGui Overlay Renderer", true);
            systems.requestRendererPaused("KLS ImGui Overlay Renderer", false);
            break;
        }
        case KLS::core::KLS_KEYCODE::KEY_ESCAPE:
            getLevelManager()->setNextLevelId(KLS_ID_MAINMENU); break;
        case KLS::core::KLS_KEYCODE::KEY_TAB:
            getLevelManager()->setNextLevelId(KLS_ID_EDITOR); break;
        case KLS::core::KLS_KEYCODE::KEY_1:
            getLevelManager()->setNextLevelId(KLS_ID_GAME);
            KLS_INFO("Switching to Game Level...");
            break;
        default: break;
        }
        return KLS_Application::onKeyDown(e);
    }
}