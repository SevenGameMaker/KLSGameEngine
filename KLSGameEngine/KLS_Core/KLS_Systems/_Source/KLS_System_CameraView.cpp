#include <KLS_Core/KLS_Systems/_Include/KLS_System_CameraView.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>

#include <algorithm>
#include <utility>

namespace KLS
{
    namespace core
    {
        namespace
        {
            std::uint32_t cameraInputBit(KLS_KEYCODE key)
            {
                using C = KLSC_CameraControl_FreeMove;
                switch (key)
                {
                case KLS_KEYCODE::KEY_W: return C::FORWARD;
                case KLS_KEYCODE::KEY_S: return C::BACK;
                case KLS_KEYCODE::KEY_A: return C::LEFT;
                case KLS_KEYCODE::KEY_D: return C::RIGHT;
                case KLS_KEYCODE::KEY_E: return C::UP;
                case KLS_KEYCODE::KEY_Q: return C::DOWN;
                case KLS_KEYCODE::KEY_LEFT_SHIFT:
                case KLS_KEYCODE::KEY_RIGHT_SHIFT: return C::FAST;
                case KLS_KEYCODE::KEY_LEFT: return C::TURN_LEFT;
                case KLS_KEYCODE::KEY_RIGHT: return C::TURN_RIGHT;
                case KLS_KEYCODE::KEY_UP: return C::TURN_UP;
                case KLS_KEYCODE::KEY_DOWN: return C::TURN_DOWN;
                default: return 0;
                }
            }
        }

        KLS_CameraViewService::KLS_CameraViewService() = default;

        void KLS_CameraViewService::reset() noexcept
        {
            resetInput();
            m_State.m_ActiveCameras.clear();
            m_State.m_Snapshots.clear();
            m_State.m_CamerasByLevel.clear();
            m_State.m_ActiveLevelId = -1;
        }

        const KLS_CameraSnapshot* KLS_CameraViewService::getSnapshot(KLS_ViewId viewId) const noexcept
        {
            const auto found = m_State.m_Snapshots.find(viewId);
            return found != m_State.m_Snapshots.end() ? &found->second : nullptr;
        }

        bool KLS_CameraViewService::updateSnapshots(KLS_Application& app, std::string& error)
        {
            error.clear();
            auto* manager = app.getLevelManager();
            auto* level = manager != nullptr ? manager->getActiveLevel() : nullptr;
            if (level == nullptr) { error = "No active level for camera snapshot update"; return false; }
            auto* world = level->getECSWorld();
            if (world == nullptr) { error = "Active level has no ECS world for camera snapshot update"; return false; }
            m_State.m_Snapshots.clear();
            for (const auto& [viewId, entity] : m_State.m_ActiveCameras)
            {
                KLS_CameraSnapshot snapshot;
                snapshot.m_Valid = entity.isValid() && world->getComponent(entity, snapshot.m_Transform) &&
                    world->getComponent(entity, snapshot.m_Camera) && snapshot.m_Camera.m_Enabled;
                m_State.m_Snapshots.emplace(viewId, std::move(snapshot));
            }
            return true;
        }

        bool KLS_CameraViewService::setActiveCameraForView(KLS_Application& app, KLS_ViewId viewId, KLS_Entity cameraEntity)
        {
            if (viewId == KLS_INVALID_VIEW_ID || !cameraEntity.isValid()) return KLS_FAILURE;
            auto* levelManager = app.getLevelManager();
            auto* level = levelManager != nullptr ? levelManager->getActiveLevel() : nullptr;
            auto* world = level != nullptr ? level->getECSWorld() : nullptr;
            if (world == nullptr || !world->hasComponent<KLSC_Transform>(cameraEntity) || !world->hasComponent<KLSC_Camera>(cameraEntity))
            {
                KLS_ERROR("Cannot assign view {} to an entity without a valid Transform and Camera in the active level", viewId);
                return KLS_FAILURE;
            }
            if (getActiveCameraForView(viewId) != cameraEntity) cancelCameraInputForView(app, viewId);
            m_State.m_ActiveCameras[viewId] = cameraEntity;
            m_State.m_Snapshots.erase(viewId);
            m_State.m_CamerasByLevel[level->getId()][viewId] = cameraEntity;
            return KLS_SUCCESS;
        }

        bool KLS_CameraViewService::clearActiveCameraForView(KLS_Application& app, KLS_ViewId viewId)
        {
            if (viewId == KLS_INVALID_VIEW_ID) return KLS_FAILURE;
            cancelCameraInputForView(app, viewId);
            m_State.m_Snapshots.erase(viewId);
            const bool removed = m_State.m_ActiveCameras.erase(viewId) != 0;
            if (m_State.m_ActiveLevelId >= 0)
            {
                auto levelCameras = m_State.m_CamerasByLevel.find(m_State.m_ActiveLevelId);
                if (levelCameras != m_State.m_CamerasByLevel.end()) levelCameras->second.erase(viewId);
            }
            return removed ? KLS_SUCCESS : KLS_FAILURE;
        }

        KLS_Entity KLS_CameraViewService::getActiveCameraForView(KLS_ViewId viewId) const noexcept
        {
            if (viewId == KLS_INVALID_VIEW_ID) return {};
            const auto found = m_State.m_ActiveCameras.find(viewId);
            return found != m_State.m_ActiveCameras.end() ? found->second : KLS_Entity{};
        }

        void KLS_CameraViewService::forgetCameraSelectionsForLevel(int levelId) noexcept
        {
            m_State.m_CamerasByLevel.erase(levelId);
            if (m_State.m_ActiveLevelId == levelId)
            {
                m_State.m_ActiveCameras.clear();
                m_State.m_Snapshots.clear();
                m_State.m_ActiveLevelId = -1;
                resetInput();
            }
        }

        void KLS_CameraViewService::forgetCameraSelectionsForView(KLS_Application& app, KLS_ViewId viewId)
        {
            cancelCameraInputForView(app, viewId);
            m_State.m_ActiveCameras.erase(viewId);
            m_State.m_Snapshots.erase(viewId);
            for (auto& [levelId, cameras] : m_State.m_CamerasByLevel) { (void)levelId; cameras.erase(viewId); }
        }

        bool KLS_CameraViewService::onActiveLevelChanged(KLS_Application& app)
        {
            resetInput();
            auto* manager = app.getLevelManager();
            auto* level = manager != nullptr ? manager->getActiveLevel() : nullptr;
            if (level == nullptr)
            {
                m_State.m_ActiveCameras.clear();
                m_State.m_Snapshots.clear();
                m_State.m_ActiveLevelId = -1;
                return KLS_SUCCESS;
            }
            auto* world = level->getECSWorld();
            if (world == nullptr) return KLS_FAILURE;
            std::vector<std::pair<KLS_Entity, KLSC_CameraControl_FreeMove>> controls;
            world->forEach<KLSC_CameraControl_FreeMove>([&](KLS_Entity entity, KLSC_CameraControl_FreeMove& control)
            {
                auto reset = control;
                reset.m_InputMask = 0;
                reset.m_MouseDeltaX = reset.m_MouseDeltaY = 0.0f;
                controls.emplace_back(entity, reset);
            });
            for (const auto& [entity, control] : controls) if (!world->setComponent(entity, control)) return KLS_FAILURE;

            const auto fallback = level->getActiveCameraEntity();
            if (!fallback.isValid())
            {
                KLS_ERROR("Cannot select a camera for the active level");
                return KLS_FAILURE;
            }
            const int oldLevelId = m_State.m_ActiveLevelId;
            if (oldLevelId >= 0) m_State.m_CamerasByLevel[oldLevelId] = m_State.m_ActiveCameras;
            m_State.m_ActiveCameras.clear();
            m_State.m_Snapshots.clear();
            m_State.m_ActiveLevelId = level->getId();
            const auto saved = m_State.m_CamerasByLevel.find(level->getId());
            if (saved != m_State.m_CamerasByLevel.end())
            {
                const auto assignments = saved->second;
                for (const auto& [viewId, camera] : assignments)
                {
                    if (!camera.isValid() || !world->hasComponent<KLSC_Transform>(camera) || !world->hasComponent<KLSC_Camera>(camera))
                    {
                        KLS_WARN("Discarding stale camera assignment for level {} view {}", level->getId(), viewId);
                        m_State.m_CamerasByLevel[level->getId()].erase(viewId);
                    }
                    else if (!setActiveCameraForView(app, viewId, camera)) return KLS_FAILURE;
                }
            }
            for (std::size_t i = 0; i < app.getWindowManager().getWindowCount(); ++i)
            {
                auto* window = app.getWindowManager().getWindow(i);
                if (!window) continue;
                for (const auto& viewport : app.getWindowViewports(window->getId()))
                    if (!getActiveCameraForView(viewport.m_ViewId).isValid() && !setActiveCameraForView(app, viewport.m_ViewId, fallback)) return KLS_FAILURE;
            }
            KLS_INFO("Restored {} camera assignments for active level '{}'", m_State.m_ActiveCameras.size(), level->getName());
            return KLS_SUCCESS;
        }

        void KLS_CameraViewService::handleInputEvent(KLS_Application& app, const KLS_Event& event)
        {
            const auto viewAtPosition = [&app](KLS_WindowId windowId, int x, int y)
                {
                    auto* window = app.getWindowManager().getWindowById(windowId);
                    int width = 0, height = 0;
                    if (window == nullptr || !window->getClientSize(width, height) || width <= 0 || height <= 0) return static_cast<KLS_ViewId>(windowId);
                    for (const auto& viewport : app.getWindowViewports(windowId))
                    {
                        const float left = viewport.m_X * width, top = viewport.m_Y * height;
                        const float right = (viewport.m_X + viewport.m_Width) * width, bottom = (viewport.m_Y + viewport.m_Height) * height;
                        if (x >= left && x < right && y >= top && y < bottom) return viewport.m_ViewId;
                    }
                    return KLS_INVALID_VIEW_ID;
                };

            const auto setControl = [&app](KLS_Entity entity, const auto& update)
                {
                    auto* manager = app.getLevelManager();
                    auto* level = manager ? manager->getActiveLevel() : nullptr;
                    auto* world = level ? level->getECSWorld() : nullptr;

                    if (!world || !entity.isValid()) return false;
                    KLSC_CameraControl_FreeMove control;
                    if (!world->getComponent(entity, control)) return false;
                    update(control);
                    return world->setComponent(entity, control);
                };

            auto found = m_CameraInputStates.find(event.FromID);

            switch (event.EventType)
            {
            case KLS_EVT_KEYBOARD:
            {
                if (found != m_CameraInputStates.end() && found->second.m_Active)
                {
                    const auto bit = cameraInputBit((KLS_KEYCODE)event.Keyboard.Key);
                    const bool pressed = event.Keyboard.KeyDown;
                    if (bit && !setControl(found->second.m_CameraEntity, [bit, pressed](KLSC_CameraControl_FreeMove& c) { if (pressed) c.m_InputMask |= bit; else c.m_InputMask &= ~bit; })) m_CameraInputStates.erase(found);
                }
                return;
            }

            case KLS_EVT_MOUSE:
            {
                switch (event.Mouse.EventType)
                {
                case KLS_EVT_RMOUSE_PRESSED:
                {
                    if (found != m_CameraInputStates.end() && found->second.m_Active)
                    {
                        const auto entity = found->second.m_CameraEntity;
                        setControl(entity, [](KLSC_CameraControl_FreeMove& c) { c.m_Enabled = 0; c.m_InputMask = 0; c.m_MouseDeltaX = c.m_MouseDeltaY = 0.0f; });
                        KLS_INFO("Camera input disabled for view {}", found->second.m_ViewId);
                        m_CameraInputStates.erase(found);
                        return;
                    }

                    const KLS_ViewId viewId = viewAtPosition(event.FromID, event.Mouse.X, event.Mouse.Y);
                    const auto entity = getActiveCameraForView(viewId);

                    if (!setControl(entity, [](KLSC_CameraControl_FreeMove& c) { c.m_Enabled = 1; c.m_InputMask = 0; c.m_MouseDeltaX = c.m_MouseDeltaY = 0.0f; }))
                    { KLS_WARN("No controllable camera is assigned to view {}", viewId); return; }

                    auto& state = m_CameraInputStates[event.FromID];
                    state = CameraInputState{ entity, viewId, true, true, event.Mouse.X, event.Mouse.Y };
                    KLS_INFO("Camera input enabled for view {}", viewId);
                    return;
                }

                case KLS_EVT_MOUSE_MOVED:
                {
                    if (found != m_CameraInputStates.end() && found->second.m_Active && found->second.m_HasLastMousePosition)
                    {
                        auto& state = found->second;
                        const int dx = event.Mouse.X - state.m_LastMouseX, dy = event.Mouse.Y - state.m_LastMouseY;
                        if (!setControl(state.m_CameraEntity, [dx, dy](KLSC_CameraControl_FreeMove& c) { c.m_MouseDeltaX += static_cast<float>(dx); c.m_MouseDeltaY += static_cast<float>(dy); }))
                        { m_CameraInputStates.erase(found); return; }
                        state.m_LastMouseX = event.Mouse.X;
                        state.m_LastMouseY = event.Mouse.Y;
                    }
                    return;
                }

                default:
                    break;
                }
                break;
            }

            case KLS_EVT_SYSTEM:
            {
                switch (event.System.EventType)
                {
                case KLS_EVENT_SYSTEM::KLS_SYSTEM_WINDOWFOCUS:
                {
                    if (found != m_CameraInputStates.end())
                    {
                        setControl(found->second.m_CameraEntity, [](KLSC_CameraControl_FreeMove& c) { c.m_Enabled = 0; c.m_InputMask = 0; c.m_MouseDeltaX = c.m_MouseDeltaY = 0.0f; });
                        m_CameraInputStates.erase(found);
                        KLS_INFO("Camera input disabled because window {} lost focus", event.FromID);
                        return;
                    }
                    break;
                }

                default:
                    break;
                }
                break;
            }

            default:
                break;
            }
        }

        void KLS_CameraViewService::cancelCameraInputForView(KLS_Application& app, KLS_ViewId viewId)
        {
            const auto found = std::find_if(m_CameraInputStates.begin(), m_CameraInputStates.end(),
                [viewId](const auto& entry) { return entry.second.m_ViewId == viewId; });
            if (found == m_CameraInputStates.end()) return;
            auto* manager = app.getLevelManager();
            auto* level = manager ? manager->getActiveLevel() : nullptr;
            auto* world = level ? level->getECSWorld() : nullptr;
            KLSC_CameraControl_FreeMove control;
            if (world && world->getComponent(found->second.m_CameraEntity, control))
            {
                control.m_Enabled = 0; control.m_InputMask = 0; control.m_MouseDeltaX = control.m_MouseDeltaY = 0.0f;
                world->setComponent(found->second.m_CameraEntity, control);
            }
            m_CameraInputStates.erase(found);
        }
        bool KLS_System_CameraView::update(const KLS::core::KLS_SystemUpdateContext&, std::string& error)
        {
            return m_Service.updateSnapshots(*getApplication(), error);
        }


    } // namespace core
} // namespace KLS
