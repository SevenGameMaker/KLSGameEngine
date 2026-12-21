#include <KLS_Core/KLS_Systems/_Include/KLS_System_CameraControl_RTS.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <algorithm>
#include <cmath>

namespace KLS
{
    namespace core
    {
        bool KLS_System_CameraControl_RTS::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
        {
            auto level = getApplication()->getLevelManager()->getActiveLevel();
            KLS_CHECK(level, "No active level", false);
            auto world = level->getECSWorld();
            KLS_CHECK(world, "No ECS world in active level", false);

            const float dt = static_cast<float>(std::clamp(context.m_DeltaSeconds, 0.0, 0.1));
            if (dt <= 0.0f) return true;

            struct Pending { KLS_Entity entity; KLSC_Transform transform; KLSC_Camera camera; KLSC_CameraControl_RTS control; };
            std::vector<Pending> pending;

            world->forEach<KLSC_Transform, KLSC_Camera, KLSC_CameraControl_RTS>(
                [&](KLS_Entity entity, KLSC_Transform& transform,
                    KLSC_Camera& camera, KLSC_CameraControl_RTS& control)
                {
                    if (!camera.m_Enabled) return;
                    pending.push_back({ entity, transform, camera, control });
                });

            constexpr float kPi = 3.14159265358979f;

            for (auto& item : pending)
            {
                auto& c = item.control;
                const auto has = [&c](std::uint32_t bit) { return (c.m_InputMask & bit) != 0; };

                // 1. Yaw from keyboard (TURN_LEFT / TURN_RIGHT).
                const float yaw_input = static_cast<float>(has(KLSC_CameraControl_RTS::TURN_RIGHT))
                    - static_cast<float>(has(KLSC_CameraControl_RTS::TURN_LEFT));
                c.m_Yaw += yaw_input * c.m_YawSpeed * dt;
                while (c.m_Yaw >= kPi)  c.m_Yaw -= 2.0f * kPi;
                while (c.m_Yaw < -kPi)  c.m_Yaw += 2.0f * kPi;

                // 2. Zoom from wheel, clamped.
                if (c.m_WheelDelta != 0.0f)
                {
                    c.m_Distance -= c.m_WheelDelta * c.m_ZoomSpeed;
                    c.m_WheelDelta = 0.0f;
                }
                c.m_Distance = std::clamp(c.m_Distance, c.m_MinDistance, c.m_MaxDistance);

                // 3. Pitch clamp — never look at or above the horizon.
                c.m_Pitch = std::clamp(c.m_Pitch, -1.45f, -0.05f);

                // 4. Ground-plane basis from yaw.
                const float sin_y = std::sin(c.m_Yaw);
                const float cos_y = std::cos(c.m_Yaw);
                const float fwd_x = -sin_y;
                const float fwd_z = -cos_y;
                const float right_x = cos_y;
                const float right_z = -sin_y;

                // 5. Pan from keyboard.
                {
                    const float f = static_cast<float>(has(KLSC_CameraControl_RTS::FORWARD))
                        - static_cast<float>(has(KLSC_CameraControl_RTS::BACK));
                    const float r = static_cast<float>(has(KLSC_CameraControl_RTS::RIGHT))
                        - static_cast<float>(has(KLSC_CameraControl_RTS::LEFT));
                    float px = fwd_x * f + right_x * r;
                    float pz = fwd_z * f + right_z * r;
                    const float len = std::sqrt(px * px + pz * pz);
                    if (len > 1e-6f)
                    {
                        const float speed = c.m_PanSpeed * (has(KLSC_CameraControl_RTS::FAST) ? c.m_FastFactor : 1.0f);
                        c.m_TargetX += (px / len) * speed * dt;
                        c.m_TargetZ += (pz / len) * speed * dt;
                    }
                }

                // 6. Edge scroll.
                if (c.m_EdgeScrollEnabled && c.m_ViewportW > 0 && c.m_ViewportH > 0 && c.m_EdgeScrollMargin > 0.0f)
                {
                    const float margin = c.m_EdgeScrollMargin;
                    const float w = static_cast<float>(c.m_ViewportW);
                    const float h = static_cast<float>(c.m_ViewportH);
                    const float cx = static_cast<float>(c.m_CursorX);
                    const float cy = static_cast<float>(c.m_CursorY);

                    auto edge_factor = [margin](float pos, float dim) -> float
                        {
                            if (pos < margin)       return -(margin - pos) / margin;
                            if (pos > dim - margin) return +(pos - (dim - margin)) / margin;
                            return 0.0f;
                        };

                    const float ex = edge_factor(cx, w);
                    const float ey = edge_factor(cy, h);

                    if (ex != 0.0f || ey != 0.0f)
                    {
                        float px, pz;
                        if (c.m_PanWithCursor)
                        {
                            px = fwd_x * ey + right_x * ex;
                            pz = fwd_z * ey + right_z * ex;
                        }
                        else
                        {
                            px = ex;
                            pz = -ey;
                        }
                        const float len = std::sqrt(px * px + pz * pz);
                        if (len > 1e-6f)
                        {
                            const float speed = c.m_EdgeScrollSpeed * std::min(len, 1.0f);
                            c.m_TargetX += (px / len) * speed * dt;
                            c.m_TargetZ -= (pz / len) * speed * dt;
                        }
                    }
                }

                // 7. Mouse drag yaw (middle button, if the level feeds deltas).
                // 7. Mouse drag panning.
//
// Mouse movement is converted into ground-plane movement using
// the camera's current yaw.
//
// Dragging left/right moves the target along camera right.
// Dragging up/down moves the target along camera forward.
//
// The camera's yaw, pitch, and distance remain unchanged.

                if (c.m_MouseDeltaX != 0.0f || c.m_MouseDeltaY != 0.0f)
                {
                    // Convert mouse deltas into camera-relative movement.
                    //
                    // Invert mouse movement so dragging the mouse moves the
                    // camera in the opposite direction, giving a grab-style
                    // RTS camera interaction.

                    const float mouse_x = -c.m_MouseDeltaX;
                    const float mouse_y = -c.m_MouseDeltaY;

                    // Camera-relative ground-plane movement.
                    float px = right_x * mouse_x + fwd_x * mouse_y;
                    float pz = right_z * mouse_x + fwd_z * mouse_y;

                    // Normalize diagonal movement.
                    const float len = std::sqrt(px * px + pz * pz);

                    if (len > 1e-6f)
                    {
                        const float speed = c.m_PanSpeed *
                            (has(KLSC_CameraControl_RTS::FAST) ? c.m_FastFactor : 1.0f);

                        c.m_TargetX += (px / len);// *speed* dt;
                        c.m_TargetZ -= (pz / len);// *speed* dt;
                    }

                    // Consume mouse movement.
                    c.m_MouseDeltaX = 0.0f;
                    c.m_MouseDeltaY = 0.0f;
                }

                // 8. Derive camera transform from (target, yaw, pitch, distance).
                const float cp = std::cos(c.m_Pitch);
                const float sp = std::sin(c.m_Pitch);

                // Look direction (camera → target).
                const float look_x = fwd_x * cp;
                const float look_y = sp;
                const float look_z = fwd_z * cp;

                // Camera sits opposite the look direction from the target.
                item.transform.m_Translation[0] = c.m_TargetX - look_x * c.m_Distance;
                item.transform.m_Translation[1] = c.m_TargetY - look_y * c.m_Distance;
                item.transform.m_Translation[2] = c.m_TargetZ - look_z * c.m_Distance;

                // Rotation: yaw about Y, pitch about X.
                const float cy2 = std::cos(c.m_Yaw * 0.5f), sy2 = std::sin(c.m_Yaw * 0.5f);
                const float cp2 = std::cos(c.m_Pitch * 0.5f), sp2 = std::sin(c.m_Pitch * 0.5f);
                item.transform.m_Rotation[0] = cy2 * sp2;
                item.transform.m_Rotation[1] = -sy2 * cp2;
                item.transform.m_Rotation[2] = sy2 * sp2;
                item.transform.m_Rotation[3] = cy2 * cp2;

                world->setComponent(item.entity, item.transform);
                world->setComponent(item.entity, c);
            }

            return true;
        }
    }
}