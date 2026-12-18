#pragma once

#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace KLS
{
    namespace core
    {
        class KLS_System_CameraControl_FreeMove final : public KLS::core::KLS_System
        {
        public:
            explicit KLS_System_CameraControl_FreeMove(KLS::core::KLS_Application* app) : KLS::core::KLS_System(app) {}
            const char* getName() const noexcept override { return "HelloWorld Camera Control System"; }
            bool updateWhileSimulationPaused() const noexcept override { return true; }
            bool update(const KLS::core::KLS_SystemUpdateContext& context, std::string&) override;
        };

	} // namespace core
} // namespace KLS
