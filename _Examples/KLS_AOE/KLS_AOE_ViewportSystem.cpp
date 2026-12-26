#include "KLS_AOE_SimulationSystems.h"
#include "Level_Game.h"

#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/KLS_Window.h>
#include <KLS_Core/_Include/KLS_WindowManager.h>

namespace KLS
{
    bool KLS_AOE_ViewportSystem::update(const KLS::core::KLS_SystemUpdateContext&, std::string&)
    {
        auto* app = getApplication();
        auto* world = m_Level.getECSWorld();
        auto* window = app ? app->getWindowManager().getWindowById(m_WindowId) : nullptr;
        int width = 0, height = 0;
        if (!world || !window || !window->getClientSize(width, height) || width <= 0 || height <= 0) return true;

        world->forEach<KLS::core::KLSC_CameraControl_RTS>(
            [width, height](KLS::core::KLS_Entity, KLS::core::KLSC_CameraControl_RTS& camera)
            {
                camera.m_ViewportW = width;
                camera.m_ViewportH = height;
            });
        return true;
    }
}
