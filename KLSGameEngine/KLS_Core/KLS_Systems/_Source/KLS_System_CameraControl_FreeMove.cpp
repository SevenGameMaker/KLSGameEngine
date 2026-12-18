#include <KLS_Core/KLS_Systems/_Include/KLS_System_CameraControl_FreeMove.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

namespace KLS
{
    namespace core
    {
        bool KLS_System_CameraControl_FreeMove::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
        {
            auto level = getApplication()->getLevelManager()->getActiveLevel();
            KLS_CHECK(level, "No active level", false);
            auto world = level->getECSWorld();
            KLS_CHECK(world, "No ECS world in active level", false);

            using namespace KLS::core;
            struct Pending { KLS_Entity entity; KLSC_Transform transform; KLSC_Camera camera; KLSC_CameraControl_FreeMove control; };
            std::vector<Pending> pending;

            // ============================================================
            // The old code gated on control.m_Enabled, which was only set
            // by right-clicking on a viewport. For an RTS, right-click is
            // the move command, not "grab camera," so we drop the gate:
            // any entity with a KLSC_CameraControl is always controllable.
            // ============================================================
            world->forEach<KLSC_Transform, KLSC_Camera, KLSC_CameraControl_FreeMove>(
                [&](KLS_Entity entity, KLSC_Transform& transform,
                    KLSC_Camera& camera, KLSC_CameraControl_FreeMove& control)
                {
                    if (!camera.m_Enabled) return;
                    pending.push_back({ entity, transform, camera, control });
                });

            const float dt = static_cast<float>(std::clamp(context.m_DeltaSeconds, 0.0, 0.1));
            for (auto& item : pending)
            {
                auto& c = item.control;
                const auto has = [&c](std::uint32_t bit) { return (c.m_InputMask & bit) != 0; };

                c.m_Yaw += (static_cast<float>(has(KLSC_CameraControl_FreeMove::TURN_RIGHT))
                    - static_cast<float>(has(KLSC_CameraControl_FreeMove::TURN_LEFT))) * 1.6f * dt;
                c.m_Pitch += (static_cast<float>(has(KLSC_CameraControl_FreeMove::TURN_UP))
                    - static_cast<float>(has(KLSC_CameraControl_FreeMove::TURN_DOWN))) * 1.6f * dt;
                c.m_Yaw += c.m_MouseDeltaX * c.m_MouseSensitivity;
                c.m_Pitch -= c.m_MouseDeltaY * c.m_MouseSensitivity;
                c.m_Pitch = std::clamp(c.m_Pitch, -1.45f, 1.45f);
                c.m_MouseDeltaX = c.m_MouseDeltaY = 0.0f;

                const float cy = std::cos(c.m_Yaw * 0.5f), sy = std::sin(c.m_Yaw * 0.5f);
                const float cp = std::cos(c.m_Pitch * 0.5f), sp = std::sin(c.m_Pitch * 0.5f);
                item.transform.m_Rotation = { cy * sp, -sy * cp, sy * sp, cy * cp };

                const float cpitch = std::cos(c.m_Pitch);
                const float f[3] = {
                    std::sin(c.m_Yaw) * cpitch,
                    std::sin(c.m_Pitch),
                   -std::cos(c.m_Yaw) * cpitch
                };
                const float r[3] = { std::cos(c.m_Yaw), 0.0f, std::sin(c.m_Yaw) };

                float move[3]{};
                const float forward = float(has(KLSC_CameraControl_FreeMove::FORWARD)) - float(has(KLSC_CameraControl_FreeMove::BACK));
                const float right = float(has(KLSC_CameraControl_FreeMove::RIGHT)) - float(has(KLSC_CameraControl_FreeMove::LEFT));
                for (int i = 0; i < 3; ++i) move[i] = f[i] * forward + r[i] * right;
                move[1] += float(has(KLSC_CameraControl_FreeMove::UP)) - float(has(KLSC_CameraControl_FreeMove::DOWN));

                const float len = std::sqrt(move[0] * move[0] + move[1] * move[1] + move[2] * move[2]);
                if (len > 1e-6f && dt > 0.0f)
                {
                    const float speed = has(KLSC_CameraControl_FreeMove::FAST) ? c.m_FastMoveSpeed : c.m_MoveSpeed;
                    for (int i = 0; i < 3; ++i)
                        item.transform.m_Translation[i] += move[i] / len * speed * dt;
                }

                world->setComponent(item.entity, item.transform);
                world->setComponent(item.entity, c);
            }
            return true;
        }

    } // namespace core
} // namespace KLS