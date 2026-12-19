#include "Level_Game.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

#include "KLS_AOE_ECS.h"
#include "KLS_AOE_Interaction.h"

#include <cmath>
#include <algorithm>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>

namespace KLS
{
    namespace core
    {
        bool Level_Game::onEvent(const KLS_Event& event) { return KLS_Level::onEvent(event); }
        bool Level_Game::onKeyDown(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureKeyboard) return KLS_Level::onKeyDown(e);
            auto* world = getECSWorld();
            if (world)
            {
                // Map KLS_KEYCODE to KLSC_CameraControl_RTS::Input bits.
                // Set the bit on key-down; onKeyUp clears it.
                std::uint32_t bit = 0;
                switch (e.Keyboard.Key)
                {
                case KLS::core::KLS_KEYCODE::KEY_W:      bit = KLSC_CameraControl_RTS::FORWARD;   break;
                case KLS::core::KLS_KEYCODE::KEY_S:      bit = KLSC_CameraControl_RTS::BACK;      break;
                case KLS::core::KLS_KEYCODE::KEY_A:      bit = KLSC_CameraControl_RTS::LEFT;      break;
                case KLS::core::KLS_KEYCODE::KEY_D:      bit = KLSC_CameraControl_RTS::RIGHT;     break;
                case KLS::core::KLS_KEYCODE::KEY_LEFT_SHIFT:  bit = KLSC_CameraControl_RTS::FAST;      break;
                case KLS::core::KLS_KEYCODE::KEY_Q:      bit = KLSC_CameraControl_RTS::TURN_LEFT; break;
                case KLS::core::KLS_KEYCODE::KEY_E:      bit = KLSC_CameraControl_RTS::TURN_RIGHT; break;
                default: break;
                }

                if (bit != 0)
                {
                    world->forEach<KLSC_CameraControl_RTS>(
                        [bit](KLS_Entity, KLSC_CameraControl_RTS& c)
                        {
                            c.m_InputMask |= bit;
                        });
                }
            }

            return KLS_Level::onKeyDown(e);
        }

        bool Level_Game::onKeyUp(const KLS_Event& e)
        {
            //if (ImGui::GetIO().WantCaptureKeyboard) return KLS_Level::onKeyUp(e);
            auto* world = getECSWorld();
            if (world)
            {
                std::uint32_t bit = 0;
                switch (e.Keyboard.Key)
                {
                case KLS::core::KLS_KEYCODE::KEY_W:      bit = KLSC_CameraControl_RTS::FORWARD;   break;
                case KLS::core::KLS_KEYCODE::KEY_S:      bit = KLSC_CameraControl_RTS::BACK;      break;
                case KLS::core::KLS_KEYCODE::KEY_A:      bit = KLSC_CameraControl_RTS::LEFT;      break;
                case KLS::core::KLS_KEYCODE::KEY_D:      bit = KLSC_CameraControl_RTS::RIGHT;     break;
                case KLS::core::KLS_KEYCODE::KEY_LEFT_SHIFT:  bit = KLSC_CameraControl_RTS::FAST;      break;
                case KLS::core::KLS_KEYCODE::KEY_Q:      bit = KLSC_CameraControl_RTS::TURN_LEFT; break;
                case KLS::core::KLS_KEYCODE::KEY_E:      bit = KLSC_CameraControl_RTS::TURN_RIGHT; break;
                default: break;
                }

                if (bit != 0) { world->forEach<KLSC_CameraControl_RTS>([bit](KLS_Entity, KLSC_CameraControl_RTS& c) { c.m_InputMask &= ~bit; }); }
            }

            return KLS_Level::onKeyUp(e);
        }

        bool Level_Game::onMouseWheel(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onMouseWheel(e);

            auto* world = getECSWorld();
            if (world)
            {
                world->forEach<KLSC_CameraControl_RTS>(
                    [&](KLS_Entity, KLSC_CameraControl_RTS& c)
                    {
                        c.m_WheelDelta += e.Mouse.Wheel;
                    });
            }

            return KLS_Level::onMouseWheel(e);
        }

        bool Level_Game::onLMousePressed(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onLMousePressed(e);

            m_IsDraggingBox = true;
            m_DragStart = glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y));
            m_DragCurrent = m_DragStart;
            return true;
        }

        bool Level_Game::onLMouseReleased(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onLMouseReleased(e);

            if (m_IsPlacingBuilding)
            {
                return HandleBuildingPlacementClick();
            }

            m_IsDraggingBox = false;
            m_DragCurrent = glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y));

            auto* world = getECSWorld();
            KLSC_Transform camTransform;
            KLSC_Camera camComp;
            if (!world || !world->getComponent(m_CameraEntity, camTransform) || !world->getComponent(m_CameraEntity, camComp))
                return false;

            ImGuiViewport* mainViewport = ImGui::GetMainViewport();
            glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

            float min_x = std::min(m_DragStart.x, m_DragCurrent.x);
            float max_x = std::max(m_DragStart.x, m_DragCurrent.x);
            float min_y = std::min(m_DragStart.y, m_DragCurrent.y);
            float max_y = std::max(m_DragStart.y, m_DragCurrent.y);

            if ((max_x - min_x) < 5.0f && (max_y - min_y) < 5.0f)
            {
                return HandleSingleClickSelect(world, camTransform, camComp, viewport_rect, m_DragCurrent);
            }

            return HandleBoxSelection(world, camTransform, camComp, viewport_rect);
        }

        bool Level_Game::onMouseMoved(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onMouseMoved(e);

            // for each camera with KLSC_CameraControl_RTS, set c.m_CursorX = e.Mouse.X; c.m_CursorY = e.Mouse.Y;. Also set c.m_MouseDeltaX/Y only while middle-mouse is held, if you want drag-yaw.
            auto* world = getECSWorld();
            if (world)
            {
                // Feed cursor position + drag deltas to every RTS camera control component.
                // (For a single-camera game this is one entity; the loop is generic.)
                world->forEach<KLSC_CameraControl_RTS>(
                    [&](KLS_Entity, KLSC_CameraControl_RTS& c)
                    {
                        c.m_CursorX = e.Mouse.X;
                        c.m_CursorY = e.Mouse.Y;

                        // Middle-mouse drag: accumulate deltas for drag-yaw. The system
                        // consumes and zeroes m_MouseDeltaX/Y each frame.
                        if (e.Mouse.EventType == KLS_EVT_MOUSE_MOVED)
                        {
                            // Only accumulate when middle button is held. Track held state
                            // via m_InputMask — set a bit on press, clear on release.
                            constexpr std::uint32_t kRMBit = 1u << 12; // custom bit for middle-held
                            if ((c.m_InputMask & kRMBit) != 0)
                            {
                                auto previousCursorX = c.m_CursorX;
                                auto previousCursorY = c.m_CursorY;
                                c.m_MouseDeltaX += static_cast<float>(e.Mouse.X - previousCursorX);
                                c.m_MouseDeltaY += static_cast<float>(e.Mouse.Y - previousCursorY);
                            }
                        }
                    });
            }

            if (m_IsDraggingBox)
            {
                m_DragCurrent = glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y));
            }

            if (m_IsPlacingBuilding)
            {
                auto* world = getECSWorld();
                KLSC_Transform camTransform;
                KLSC_Camera camComp;

                if (world && world->getComponent(m_CameraEntity, camTransform) && world->getComponent(m_CameraEntity, camComp))
                {
                    ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                    glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                    KLS::KLS_WorldPos hit_pos;
                    if (KLS::core::KLS_AOE_Interaction::ScreenToTerrain(
                        glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y)),
                        viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
                    {
                        KLS_INFO("Ghost ray hit at ({}, {}) m", static_cast<float>(hit_pos.m_x) / KLS::COORD_SCALE, static_cast<float>(hit_pos.m_z) / KLS::COORD_SCALE);

                        hit_pos.m_x = KLS::KLS_FloorDiv(hit_pos.m_x, KLS::COORD_SCALE) * KLS::COORD_SCALE;
                        hit_pos.m_z = KLS::KLS_FloorDiv(hit_pos.m_z, KLS::COORD_SCALE) * KLS::COORD_SCALE;

                        if (!m_GhostEntity.isValid())
                        {
                            m_GhostEntity = world->createEntity("ghost_building");
                            const KLS::core::KLS_BuildingDef* bdef = m_Db->GetBuildingDef(m_BuildingToPlace);
                            KLSC_Mesh m;
                            m.m_MeshAsset = GetMeshAsset(bdef->m_MeshPath);
                            m.m_MaterialAsset = m_SoldierMaterialAsset;
                            world->setComponent(m_GhostEntity, m);

                            KLSC_Transform t;
                            world->setComponent(m_GhostEntity, t);

                            KLSC_TransformOffset off;
                            off.m_Offset[0] = bdef->m_ModelOffsetX;
                            off.m_Offset[1] = bdef->m_ModelOffsetY;
                            off.m_Offset[2] = bdef->m_ModelOffsetZ;
                            world->setComponent(m_GhostEntity, off);
                        }

                        KLSC_Transform t;
                        if (world->getComponent(m_GhostEntity, t))
                        {
                            const KLS::core::KLS_BuildingDef* bdef = m_Db->GetBuildingDef(m_BuildingToPlace);
                            t.m_Translation[0] = static_cast<float>(hit_pos.m_x) / KLS::COORD_SCALE;
                            t.m_Translation[1] = GetTerrainHeight(t.m_Translation[0], static_cast<float>(hit_pos.m_z) / KLS::COORD_SCALE);
                            t.m_Translation[2] = static_cast<float>(hit_pos.m_z) / KLS::COORD_SCALE;
                            t.m_Scale[0] = bdef->m_ModelScale;
                            t.m_Scale[1] = bdef->m_ModelScale;
                            t.m_Scale[2] = bdef->m_ModelScale;
                            world->setComponent(m_GhostEntity, t);

                            // Hovered cell follows the ghost's snapped position so the outline and ghost agree.
                            m_HoveredCellX = static_cast<int32_t>(std::floor(t.m_Translation[0]));
                            m_HoveredCellZ = static_cast<int32_t>(std::floor(t.m_Translation[2]));
                            m_HasHoveredCell = true;
                        }

                        const KLS::core::KLS_BuildingDef* bdef = m_Db->GetBuildingDef(m_BuildingToPlace);
                        int64_t half_x = (static_cast<int64_t>(bdef->m_SizeX) * KLS::COORD_SCALE) / 2;
                        int64_t half_z = (static_cast<int64_t>(bdef->m_SizeZ) * KLS::COORD_SCALE) / 2;

                        KLS::KLS_AABB bounds;
                        bounds.m_min = KLS::KLS_WorldPos(hit_pos.m_x - half_x, 0, hit_pos.m_z - half_z);
                        bounds.m_max = KLS::KLS_WorldPos(hit_pos.m_x + half_x, 0, hit_pos.m_z + half_z);

                        bool isBlocked = m_OccupancyMgr->IsOccupied(bounds, KLS::KLS_OccupancyCategory::NavigationObstacle, true);

                        bool isTooSteep = false;
                        KLS::KLS_WorldPos corners[4] = { bounds.m_min, KLS::KLS_WorldPos(bounds.m_max.m_x, 0, bounds.m_min.m_z), bounds.m_max, KLS::KLS_WorldPos(bounds.m_min.m_x, 0, bounds.m_max.m_z) };
                        int32_t min_h = INT32_MAX;
                        int32_t max_h = INT32_MIN;
                        bool terrain_valid = true;
                        for (int c = 0; c < 4; ++c)
                        {
                            int32_t h = 0;
                            if (m_TerrainMgr->GetElevation(corners[c], h) == KLS::KLS_TerrainQueryStatus::Available)
                            {
                                min_h = std::min(min_h, h);
                                max_h = std::max(max_h, h);
                            }
                            else terrain_valid = false;
                        }
                        if (!terrain_valid || (max_h - min_h > 1000)) isTooSteep = true;

                        m_GhostValid = (isBlocked || isTooSteep) ? 0.0f : 1.0f;
                    }
                    else
                    {
                        // Ray missed terrain (cursor off the loaded grid / over sky): hide the outline.
                        m_HasHoveredCell = false;
                    }
                }
                return true;
            }

            // Always-visible hovered cell: when not placing, track the cursor with a fresh
            // ScreenToTerrain hit, floored to a whole meter. A ray miss hides the outline.
            {
                auto* world = getECSWorld();
                KLSC_Transform camTransform;
                KLSC_Camera camComp;
                if (world && world->getComponent(m_CameraEntity, camTransform) &&
                    world->getComponent(m_CameraEntity, camComp))
                {
                    ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                    glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                    KLS::KLS_WorldPos hit_pos;
                    if (KLS::core::KLS_AOE_Interaction::ScreenToTerrain(
                        glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y)),
                        viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
                    {
                        m_HoveredCellX = static_cast<int32_t>(KLS::KLS_FloorDiv(hit_pos.m_x, KLS::COORD_SCALE));
                        m_HoveredCellZ = static_cast<int32_t>(KLS::KLS_FloorDiv(hit_pos.m_z, KLS::COORD_SCALE));
                        m_HasHoveredCell = true;
                    }
                    else
                    {
                        m_HasHoveredCell = false;
                    }
                }
                else
                {
                    m_HasHoveredCell = false;
                }
            }

            return KLS_Level::onMouseMoved(e);
        }

        bool Level_Game::onMMousePressed(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return false;
            if (m_SelectedUnits.empty()) return false;

            auto* world = getECSWorld();
            KLSC_Transform camTransform;
            KLSC_Camera camComp;

            if (world && world->getComponent(m_CameraEntity, camTransform) && world->getComponent(m_CameraEntity, camComp))
            {
                ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                KLS::KLS_WorldPos hit_pos;
                if (KLS::core::KLS_AOE_Interaction::ScreenToTerrain(
                    glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y)),
                    viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
                {
                    // --- Building selected: right-click sets the rally point ---
                    KLS_Entity primary = m_SelectedUnits.front();
                    KLSC_ProductionQueue pq;
                    if (world->getComponent(primary, pq))
                    {
                        // Check whether the click landed on a resource node.
                        KLS_Entity resource = {};
                        float closest_dist = 4.0f;
                        world->forEach<KLSC_Transform, KLSC_ResourceNode>(
                            [&](KLS_Entity entity, KLSC_Transform& t, KLSC_ResourceNode&)
                            {
                                float dx = (static_cast<float>(hit_pos.m_x) / KLS::COORD_SCALE) - t.m_Translation[0];
                                float dz = (static_cast<float>(hit_pos.m_z) / KLS::COORD_SCALE) - t.m_Translation[2];
                                float dist_sq = dx * dx + dz * dz;
                                if (dist_sq < closest_dist * closest_dist)
                                {
                                    closest_dist = std::sqrt(dist_sq);
                                    resource = entity;
                                }
                            });

                        pq.m_HasRallyPoint = true;
                        pq.m_RallyResourceEntity = resource;

                        if (resource.isValid())
                        {
                            KLSC_Transform rt;
                            if (world->getComponent(resource, rt))
                            {
                                pq.m_RallyPoint.m_x = static_cast<int64_t>(rt.m_Translation[0] * KLS::COORD_SCALE);
                                pq.m_RallyPoint.m_z = static_cast<int64_t>(rt.m_Translation[2] * KLS::COORD_SCALE);
                                pq.m_RallyPoint.m_y = 0;
                            }
                            KLS_INFO("Rally point set to resource at ({}, {}) m",
                                static_cast<float>(pq.m_RallyPoint.m_x) / KLS::COORD_SCALE,
                                static_cast<float>(pq.m_RallyPoint.m_z) / KLS::COORD_SCALE);
                        }
                        else
                        {
                            pq.m_RallyPoint = hit_pos;
                            KLS_INFO("Rally point set to ground at ({}, {}) m",
                                static_cast<float>(hit_pos.m_x) / KLS::COORD_SCALE,
                                static_cast<float>(hit_pos.m_z) / KLS::COORD_SCALE);
                        }

                        world->setComponent(primary, pq);
                        return true;
                    }

                    // --- Otherwise: gather if a resource node was clicked, else move ---
                    if (HandleResourceClick(hit_pos)) return true;

                    m_CmdSys->QueueMoveCommand(m_SelectedUnits, hit_pos);
                    return true;
                }
            }
            return false;
        }

        bool Level_Game::HandleBuildingPlacementClick()
        {
            if (m_GhostEntity.isValid() && m_GhostValid > 0.5f)
            {
                KLSC_Transform ghostT;
                if (getECSWorld()->getComponent(m_GhostEntity, ghostT))
                {
                    KLS_INFO("Ghost at ({}, {}) m — placing", ghostT.m_Translation[0], ghostT.m_Translation[2]);
                    float x = ghostT.m_Translation[0];
                    float z = ghostT.m_Translation[2];
                    KLS_INFO("Placing {0} at {1}, {2}", m_Db->GetBuildingDef(m_BuildingToPlace)->m_Name, x, z);

                    const KLS::core::KLS_BuildingDef* bdef = m_Db->GetBuildingDef(m_BuildingToPlace);
                    if (bdef)
                    {
                        placeBuilding(bdef->m_Name, x, z);
                        InvalidateBuildPlacementOverlay();
                        InvalidateOccupancyOverlay();
                    }
                }
            }
            else
            {
                KLS_INFO("Placement cancelled (invalid location).");
            }

            m_IsPlacingBuilding = false;
            if (m_GhostEntity.isValid())
            {
                getECSWorld()->destroyEntity(m_GhostEntity);
                m_GhostEntity = {};
            }
            return true;
        }

        bool Level_Game::HandleSingleClickSelect(KLS_ECSWorld* world, const KLSC_Transform& camTransform, const KLSC_Camera& camComp, const glm::vec4& viewportRect, const glm::vec2& mousePos)
        {
            // Compute ray from camera through mouse pixel
            float vx = mousePos.x - viewportRect.x;
            float vy = mousePos.y - viewportRect.y;
            float ndc_x = (2.0f * vx) / viewportRect.z - 1.0f;
            float ndc_y = 1.0f - (2.0f * vy) / viewportRect.w;

            glm::quat q(camTransform.m_Rotation[3], camTransform.m_Rotation[0], camTransform.m_Rotation[1], camTransform.m_Rotation[2]);
            glm::vec3 cam_forward = q * glm::vec3(0.0f, 0.0f, -1.0f);
            glm::vec3 cam_right = q * glm::vec3(1.0f, 0.0f, 0.0f);
            glm::vec3 cam_up = q * glm::vec3(0.0f, 1.0f, 0.0f);

            float aspect = viewportRect.z / viewportRect.w;
            float tan_half_fov = std::tan(camComp.m_VerticalFovRadians * 0.5f);

            glm::vec3 ray_dir = cam_forward
                + cam_right * (ndc_x * aspect * tan_half_fov)
                + cam_up * (ndc_y * tan_half_fov);
            ray_dir = glm::normalize(ray_dir);

            glm::vec3 ray_origin(camTransform.m_Translation[0], camTransform.m_Translation[1], camTransform.m_Translation[2]);

            KLS_INFO("SingleClick ray origin=({},{},{}) dir=({},{},{}) screen=({},{})",
                ray_origin.x, ray_origin.y, ray_origin.z,
                ray_dir.x, ray_dir.y, ray_dir.z, mousePos.x, mousePos.y);

            KLS_Entity picked = KLS::core::KLS_AOE_Interaction::PickEntityFromRay(world, ray_origin, ray_dir, 300.0f);
            KLS_INFO("SingleClick picked={} selected_count={}", picked.isValid(), m_SelectedUnits.size());

            m_SelectedUnits.clear();
            if (picked.isValid())
            {
                m_SelectedUnits.push_back(picked);
            }
            return true;
        }

        bool Level_Game::HandleBoxSelection(KLS_ECSWorld* world, const KLSC_Transform& camTransform, const KLSC_Camera& camComp, const glm::vec4& viewportRect)
        {
            m_SelectedUnits.clear();

            glm::quat q(camTransform.m_Rotation[3], camTransform.m_Rotation[0], camTransform.m_Rotation[1], camTransform.m_Rotation[2]);
            glm::vec3 cam_pos(camTransform.m_Translation[0], camTransform.m_Translation[1], camTransform.m_Translation[2]);
            glm::mat4 view = glm::mat4_cast(glm::inverse(q));
            view = glm::translate(view, -cam_pos);

            float aspect = viewportRect.z / viewportRect.w;
            glm::mat4 proj = glm::perspective(camComp.m_VerticalFovRadians, aspect, camComp.m_NearPlane, camComp.m_FarPlane);
            glm::mat4 vp = proj * view;

            float min_x = std::min(m_DragStart.x, m_DragCurrent.x);
            float max_x = std::max(m_DragStart.x, m_DragCurrent.x);
            float min_y = std::min(m_DragStart.y, m_DragCurrent.y);
            float max_y = std::max(m_DragStart.y, m_DragCurrent.y);

            world->forEach<KLSC_Transform, KLSC_Selectable>(
                [&](KLS_Entity entity, KLSC_Transform& t, KLSC_Selectable&)
                {
                    // Project the entity's world-space center; for buildings, offset up by half height
                    glm::vec3 world_pos(t.m_Translation[0], t.m_Translation[1] + 1.0f, t.m_Translation[2]);
                    glm::vec4 clip_pos = vp * glm::vec4(world_pos, 1.0f);
                    if (clip_pos.w <= 0.0f) return;

                    glm::vec3 ndc = glm::vec3(clip_pos) / clip_pos.w;
                    float screen_x = (ndc.x * 0.5f + 0.5f) * viewportRect.z + viewportRect.x;
                    float screen_y = (1.0f - (ndc.y * 0.5f + 0.5f)) * viewportRect.w + viewportRect.y;

                    if (screen_x >= min_x && screen_x <= max_x &&
                        screen_y >= min_y && screen_y <= max_y)
                    {
                        m_SelectedUnits.push_back(entity);
                    }
                });
            KLS_INFO("BoxSelect rect=({},{})-({},{}) selected_count={}",
                min_x, min_y, max_x, max_y, m_SelectedUnits.size());
            return true;
        }

        bool Level_Game::HandleResourceClick(KLS::KLS_WorldPos hitPos)
        {
            auto* world = getECSWorld();
            KLS_Entity resource = {};
            float closest_dist = 6.0f;

            world->forEach<KLSC_Transform, KLSC_ResourceNode>(
                [&](KLS_Entity entity, KLSC_Transform& t, KLSC_ResourceNode& node)
                {
                    float dx = (static_cast<float>(hitPos.m_x) / KLS::COORD_SCALE) - t.m_Translation[0];
                    float dz = (static_cast<float>(hitPos.m_z) / KLS::COORD_SCALE) - t.m_Translation[2];
                    float dist_sq = dx * dx + dz * dz;
                    if (dist_sq < closest_dist * closest_dist)
                    {
                        closest_dist = std::sqrt(dist_sq);
                        resource = entity;
                    }
                });

            if (resource.isValid())
            {
                KLS_INFO("Gathering resource.");
                m_CmdSys->QueueGatherCommand(m_SelectedUnits, resource);
                return true;
            }
            return false;
        }

    }
}