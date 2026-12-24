#include "Level_Game.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSInteraction.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

#include "KLS_AOE_ECS.h"

#include <cmath>
#include <algorithm>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>

namespace KLS
{
    namespace core
    {
        static constexpr std::uint32_t k_CameraDragBit = 1u << 12;

        bool Level_Game::onEvent(const KLS_Event& event) { return KLS_Level::onEvent(event); }

        bool Level_Game::onKeyDown(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureKeyboard) return KLS_Level::onKeyDown(e);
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
            if (world) { world->forEach<KLSC_CameraControl_RTS>([&](KLS_Entity, KLSC_CameraControl_RTS& c) { c.m_WheelDelta += e.Mouse.Wheel; }); }
            return KLS_Level::onMouseWheel(e);
        }

        bool Level_Game::onLMousePressed(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onLMousePressed(e);

            m_Input.m_IsDraggingBox = true;
            m_Input.m_DragStart = glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y));
            m_Input.m_DragCurrent = m_Input.m_DragStart;
            return true;
        }

        bool Level_Game::onLMouseReleased(const KLS_Event& e)
        {
            m_Input.m_IsDraggingBox = false;
            m_Input.m_DragCurrent = glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y));

            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onLMouseReleased(e);

            if (m_BuildingPlacement.m_IsActive)
                return HandleBuildingPlacementClick();
            if (m_PatrolPlacement.m_IsActive) { return HandlePatrolPlacementClick(); }

            // --- Attack targeting: pick entity under cursor ---
            if (m_AttackTargeting)
            {
                auto* world = getECSWorld();
                KLSC_Transform camTransform;
                KLSC_Camera camComp;
                if (world && world->getComponent(m_CameraEntity, camTransform) && world->getComponent(m_CameraEntity, camComp))
                {
                    ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                    glm::vec4 viewportRect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                    float vx = m_Input.m_DragCurrent.x - viewportRect.x;
                    float vy = m_Input.m_DragCurrent.y - viewportRect.y;
                    float ndc_x = (2.0f * vx) / viewportRect.z - 1.0f;
                    float ndc_y = 1.0f - (2.0f * vy) / viewportRect.w;

                    glm::quat q(camTransform.m_Rotation[3], camTransform.m_Rotation[0], camTransform.m_Rotation[1], camTransform.m_Rotation[2]);
                    glm::vec3 cam_forward = q * glm::vec3(0.0f, 0.0f, -1.0f);
                    glm::vec3 cam_right = q * glm::vec3(1.0f, 0.0f, 0.0f);
                    glm::vec3 cam_up = q * glm::vec3(0.0f, 1.0f, 0.0f);
                    float aspect = viewportRect.z / viewportRect.w;
                    float tan_half_fov = std::tan(camComp.m_VerticalFovRadians * 0.5f);
                    glm::vec3 ray_dir = cam_forward + cam_right * (ndc_x * aspect * tan_half_fov) + cam_up * (ndc_y * tan_half_fov);
                    ray_dir = glm::normalize(ray_dir);
                    glm::vec3 ray_origin(camTransform.m_Translation[0], camTransform.m_Translation[1], camTransform.m_Translation[2]);

                    KLS_Entity picked = KLS::core::KLS_ECSInteraction::PickEntityFromRay(world, ray_origin, ray_dir, 300.0f);
                    if (picked.isValid())
                    {
                        KLSC_Health h;
                        if (world->getComponent(picked, h))
                        {
                            const bool append = KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_LEFT_SHIFT)
                                || KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_RIGHT_SHIFT);
                            m_CmdSys->QueueAttackCommand(m_SelectedUnits, picked, append);
                            SpawnCommandPing(KLS::KLS_WorldPos(), IM_COL32(255, 60, 60, 255));
                        }
                    }
                }
                m_AttackTargeting = false;
                return true;
            }

            // --- Attack-move targeting: ground hit, same ray -> terrain path as right-click Move ---
            if (m_AttackMoveTargeting)
            {
                auto* world = getECSWorld();
                KLSC_Transform camTransform;
                KLSC_Camera camComp;
                if (world && world->getComponent(m_CameraEntity, camTransform) && world->getComponent(m_CameraEntity, camComp))
                {
                    ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                    glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                    KLS::KLS_WorldPos hit_pos;
                    if (KLS::core::KLS_ECSInteraction::ScreenToTerrain(m_Input.m_DragCurrent, viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
                    {
                        const bool append = KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_LEFT_SHIFT)
                            || KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_RIGHT_SHIFT);
                        HandleAttackMoveClick(hit_pos, append);
                    }
                }
                m_AttackMoveTargeting = false;
                return true;
            }

            auto* world = getECSWorld();
            KLSC_Transform camTransform;
            KLSC_Camera camComp;
            if (!world || !world->getComponent(m_CameraEntity, camTransform) || !world->getComponent(m_CameraEntity, camComp)) return false;
            ImGuiViewport* mainViewport = ImGui::GetMainViewport();
            glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

            float min_x = std::min(m_Input.m_DragStart.x, m_Input.m_DragCurrent.x);
            float max_x = std::max(m_Input.m_DragStart.x, m_Input.m_DragCurrent.x);
            float min_y = std::min(m_Input.m_DragStart.y, m_Input.m_DragCurrent.y);
            float max_y = std::max(m_Input.m_DragStart.y, m_Input.m_DragCurrent.y);
            if ((max_x - min_x) < 5.0f && (max_y - min_y) < 5.0f) { return HandleSingleClickSelect(world, camTransform, camComp, viewport_rect, m_Input.m_DragCurrent); }

            return HandleBoxSelection(world, camTransform, camComp, viewport_rect);
        }

        bool Level_Game::onRMousePressed(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return false;

            // Cancel attack-targeting mode on right-click.
            if (m_AttackTargeting)
            {
                m_AttackTargeting = false;
                KLS_INFO("Attack-Target Mode cancelled.");
                return true;
            }

            if (m_AttackMoveTargeting)
            {
                m_AttackMoveTargeting = false;
                KLS_INFO("Attack-Move Mode cancelled.");
                return true;
            }

            if (m_PatrolPlacement.m_IsActive)
            {
                m_PatrolPlacement.m_IsActive = false;
                m_PatrolPlacement.m_HasA = false;
                m_PatrolPlacement.m_HasPreview = false;
                KLS_INFO("Patrol placement cancelled.");
                return true;
            }

            if (m_SelectedUnits.empty()) return false;

            const bool append = KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_LEFT_SHIFT)
                || KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_RIGHT_SHIFT);

            auto* world = getECSWorld();
            KLSC_Transform camTransform;
            KLSC_Camera camComp;

            if (world && world->getComponent(m_CameraEntity, camTransform) && world->getComponent(m_CameraEntity, camComp))
            {
                ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                KLS::KLS_WorldPos hit_pos;
                if (KLS::core::KLS_ECSInteraction::ScreenToTerrain(glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y)), viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
                {
                    // --- Building selected: right-click sets the rally point ---
                    KLS_Entity primary = m_SelectedUnits.front();
                    KLSC_ProductionQueue pq;
                    if (world->getComponent(primary, pq))
                    {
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

                    if (HandleBuildingClick(hit_pos, append)) return true;
                    if (HandleAttackClick(hit_pos, append)) return true;
                    if (HandleResourceClick(hit_pos, append)) return true;

                    KLS_INFO("RMouse: queuing Move to ({}, {}) for {} units",
                        static_cast<float>(hit_pos.m_x) / KLS::COORD_SCALE,
                        static_cast<float>(hit_pos.m_z) / KLS::COORD_SCALE,
                        m_SelectedUnits.size());
                    m_CmdSys->QueueMoveCommand(m_SelectedUnits, hit_pos, append);
                    SpawnCommandPing(hit_pos, IM_COL32(0, 255, 0, 255));
                    return true;
                }
            }
            return false;
        }

        bool Level_Game::onRMouseReleased(const KLS_Event& e)
        {
            return KLS_Level::onRMouseReleased(e);
        }

        bool Level_Game::onMMousePressed(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onMMousePressed(e);

            m_Input.m_IsDraggingView = true;
            m_Input.m_ViewDragCurrent = glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y));

            if (auto* world = getECSWorld())
            {
                world->forEach<KLSC_CameraControl_RTS>(
                    [](KLS_Entity, KLSC_CameraControl_RTS& c)
                    {
                        c.m_InputMask |= k_CameraDragBit;
                    });
            }
            return true;
        }

        bool Level_Game::onMMouseReleased(const KLS_Event& e)
        {
            m_Input.m_IsDraggingView = false;

            if (auto* world = getECSWorld())
            {
                world->forEach<KLSC_CameraControl_RTS>(
                    [](KLS_Entity, KLSC_CameraControl_RTS& c)
                    {
                        c.m_InputMask &= ~k_CameraDragBit;
                    });
            }

            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onMMouseReleased(e);
            return true;
        }

        bool Level_Game::onMouseMoved(const KLS_Event& e)
        {
            if (ImGui::GetIO().WantCaptureMouse) return KLS_Level::onMouseMoved(e);

            auto* world = getECSWorld();
            if (world)
            {
                world->forEach<KLSC_CameraControl_RTS>(
                    [&](KLS_Entity, KLSC_CameraControl_RTS& c)
                    {
                        const int prevX = c.m_CursorX;
                        const int prevY = c.m_CursorY;

                        c.m_CursorX = e.Mouse.X;
                        c.m_CursorY = e.Mouse.Y;

                        if ((c.m_InputMask & k_CameraDragBit) != 0)
                        {
                            c.m_MouseDeltaX += static_cast<float>(e.Mouse.X - prevX);
                            c.m_MouseDeltaY += static_cast<float>(e.Mouse.Y - prevY);
                        }
                    });
            }

            if (m_Input.m_IsDraggingBox)
            {
                m_Input.m_DragCurrent = glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y));
            }

            if (m_Input.m_IsDraggingView)
            {
                m_Input.m_ViewDragCurrent = glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y));
            }

            if (m_PatrolPlacement.m_IsActive)
            {
                auto* pw = getECSWorld();
                KLSC_Transform camTransform;
                KLSC_Camera camComp;
                if (pw && pw->getComponent(m_CameraEntity, camTransform) && pw->getComponent(m_CameraEntity, camComp))
                {
                    ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                    glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                    KLS::KLS_WorldPos hit_pos;
                    if (KLS::core::KLS_ECSInteraction::ScreenToTerrain(
                        glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y)),
                        viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
                    {
                        m_PatrolPlacement.m_PreviewPos = hit_pos;
                        m_PatrolPlacement.m_HasPreview = true;
                    }
                    else
                    {
                        m_PatrolPlacement.m_HasPreview = false;
                    }
                }
                return true;
            }

            if (m_BuildingPlacement.m_IsActive)
            {
                auto* bw = getECSWorld();
                KLSC_Transform camTransform;
                KLSC_Camera camComp;

                if (bw && bw->getComponent(m_CameraEntity, camTransform) && bw->getComponent(m_CameraEntity, camComp))
                {
                    ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                    glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                    KLS::KLS_WorldPos hit_pos;
                    if (KLS::core::KLS_ECSInteraction::ScreenToTerrain(
                        glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y)),
                        viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
                    {
                        hit_pos.m_x = KLS::KLS_FloorDiv(hit_pos.m_x, KLS::COORD_SCALE) * KLS::COORD_SCALE;
                        hit_pos.m_z = KLS::KLS_FloorDiv(hit_pos.m_z, KLS::COORD_SCALE) * KLS::COORD_SCALE;
                        m_BuildingPlacement.m_GhostPosition = hit_pos;
                        m_BuildingPlacement.m_HasGhostPosition = true;

                        const KLS_BuildingDef* bdef = m_Db->GetBuildingDef(m_BuildingPlacement.m_BuildingDefId);
                        if (!bdef) return KLS_FAILURE;
                        if (!m_BuildingPlacement.m_GhostEntity.isValid())
                            m_BuildingPlacement.m_GhostEntity = bw->createEntity("ghost_building");

                        KLSC_Mesh ghostMesh;
                        ghostMesh.m_MeshAsset = GetMeshAsset(bdef->m_MeshPath);
                        ghostMesh.m_MaterialAsset = m_Assets.m_SoldierMaterial;
                        bw->setComponent(m_BuildingPlacement.m_GhostEntity, ghostMesh);

                        KLSC_Transform ghostTransform;
                        bw->getComponent(m_BuildingPlacement.m_GhostEntity, ghostTransform);
                        ghostTransform.m_Translation[0] = static_cast<float>(hit_pos.m_x) / KLS::COORD_SCALE;
                        ghostTransform.m_Translation[1] = GetTerrainHeight(
                            ghostTransform.m_Translation[0], static_cast<float>(hit_pos.m_z) / KLS::COORD_SCALE);
                        ghostTransform.m_Translation[2] = static_cast<float>(hit_pos.m_z) / KLS::COORD_SCALE;
                        ghostTransform.m_Rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
                        ghostTransform.m_Scale = { bdef->m_ModelScale.x, bdef->m_ModelScale.y, bdef->m_ModelScale.z };

                        KLSC_TransformOffset ghostOffset;
                        ghostOffset.m_PositionOffset = { bdef->m_ModelPositionOffset.x,
                            bdef->m_ModelPositionOffset.y, bdef->m_ModelPositionOffset.z };
                        ghostOffset.m_RotationOffset = { bdef->m_ModelRotationOffset.x,
                            bdef->m_ModelRotationOffset.y, bdef->m_ModelRotationOffset.z };
                        ghostOffset.m_ScaleOffset = { bdef->m_ModelScaleOffset.x,
                            bdef->m_ModelScaleOffset.y, bdef->m_ModelScaleOffset.z };

                        KLSC_Building previewBuilding;
                        // Preview the completed size; a placed building starts at Site scale and grows to this.
                        previewBuilding.m_BuildState = KLS_BuildingState::Constructed;
                        KLS_CommandSystem::WriteBuildingVisualScale(
                            previewBuilding, ghostTransform, ghostOffset, *bdef);
                        bw->setComponent(m_BuildingPlacement.m_GhostEntity, ghostTransform);
                        bw->setComponent(m_BuildingPlacement.m_GhostEntity, ghostOffset);

                        m_Input.m_HoveredCellX = static_cast<int32_t>(std::floor(ghostTransform.m_Translation[0]));
                        m_Input.m_HoveredCellZ = static_cast<int32_t>(std::floor(ghostTransform.m_Translation[2]));
                        m_Input.m_HasHoveredCell = true;

                        const KLS::KLS_AABB bounds = m_OccupancyMgr->MakeFootprintBounds(
                            hit_pos, bdef->m_FootprintCellsX, bdef->m_FootprintCellsZ);

                        const KLS::KLS_PlacementQuery placement = MakePlacementQuery();
                        const KLS::KLS_PlacementResult placementResult = placement.TestFootprint(bounds);

                        bool valid = (placementResult.m_Block == KLS::KLS_PlaceBlock::None);
                        if (valid)
                        {
                            uint8_t ownerId = m_LocalPlayerId;
                            if (!m_SelectedUnits.empty())
                            {
                                KLSC_PlayerOwner o;
                                if (bw->getComponent(m_SelectedUnits.front(), o)) ownerId = o.m_PlayerId;
                            }
                            valid = m_Players.CanAfford(ownerId, bdef->m_Cost);
                        }

                        m_BuildingPlacement.m_GhostValidity = valid ? 1.0f : 0.0f;
                    }
                    else
                    {
                        m_Input.m_HasHoveredCell = false;
                        m_BuildingPlacement.m_HasGhostPosition = false;
                        m_BuildingPlacement.m_GhostValidity = 0.0f;
                    }
                }
                else
                {
                    m_Input.m_HasHoveredCell = false;
                    m_BuildingPlacement.m_HasGhostPosition = false;
                    m_BuildingPlacement.m_GhostValidity = 0.0f;
                }
                return true;
            }

            {
                auto* hw = getECSWorld();
                KLSC_Transform camTransform;
                KLSC_Camera camComp;
                if (hw && hw->getComponent(m_CameraEntity, camTransform) &&
                    hw->getComponent(m_CameraEntity, camComp))
                {
                    ImGuiViewport* mainViewport = ImGui::GetMainViewport();
                    glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

                    KLS::KLS_WorldPos hit_pos;
                    if (KLS::core::KLS_ECSInteraction::ScreenToTerrain(
                        glm::vec2(static_cast<float>(e.Mouse.X), static_cast<float>(e.Mouse.Y)),
                        viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
                    {
                        m_Input.m_HoveredCellX = static_cast<int32_t>(KLS::KLS_FloorDiv(hit_pos.m_x, KLS::COORD_SCALE));
                        m_Input.m_HoveredCellZ = static_cast<int32_t>(KLS::KLS_FloorDiv(hit_pos.m_z, KLS::COORD_SCALE));
                        m_Input.m_HasHoveredCell = true;
                    }
                    else
                    {
                        m_Input.m_HasHoveredCell = false;
                    }
                }
                else
                {
                    m_Input.m_HasHoveredCell = false;
                }
            }

            return KLS_Level::onMouseMoved(e);
        }

        bool Level_Game::HandleBuildingPlacementClick()
        {
            const bool append = KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_LEFT_SHIFT)
                || KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_RIGHT_SHIFT);

            if (m_BuildingPlacement.m_GhostEntity.isValid() && m_BuildingPlacement.m_HasGhostPosition &&
                m_BuildingPlacement.m_GhostValidity > 0.5f)
            {
                const float x = static_cast<float>(m_BuildingPlacement.m_GhostPosition.m_x) / KLS::COORD_SCALE;
                const float z = static_cast<float>(m_BuildingPlacement.m_GhostPosition.m_z) / KLS::COORD_SCALE;
                const KLS_BuildingDef* bdef = m_Db->GetBuildingDef(m_BuildingPlacement.m_BuildingDefId);
                if (bdef)
                {
                    uint8_t ownerId = m_LocalPlayerId;
                    if (!m_SelectedUnits.empty())
                    {
                        KLSC_PlayerOwner o;
                        if (getECSWorld()->getComponent(m_SelectedUnits.front(), o))
                            ownerId = o.m_PlayerId;
                    }

                    KLS_INFO("Placing {0} at {1}, {2}", bdef->m_Name, x, z);
                    KLS_Entity building = placeBuilding(
                        bdef->m_Name, m_BuildingPlacement.m_GhostPosition, ownerId);
                    if (building.isValid())
                    {
                        m_CmdSys->QueueBuildCommand(m_SelectedUnits, building, append);
                        SpawnCommandPing(m_BuildingPlacement.m_GhostPosition, IM_COL32(80, 160, 255, 255));
                    }
                }
            }
            else
            {
                KLS_INFO("Placement cancelled (invalid location).");
            }

            m_BuildingPlacement.m_IsActive = false;
            if (m_BuildingPlacement.m_GhostEntity.isValid())
            {
                getECSWorld()->destroyEntity(m_BuildingPlacement.m_GhostEntity);
                m_BuildingPlacement.m_GhostEntity = {};
            }
            m_BuildingPlacement.m_HasGhostPosition = false;
            return true;
        }

        bool Level_Game::HandlePatrolPlacementClick()
        {
            auto* world = getECSWorld();
            KLSC_Transform camTransform;
            KLSC_Camera camComp;
            if (!world || !world->getComponent(m_CameraEntity, camTransform) || !world->getComponent(m_CameraEntity, camComp))
                return false;

            ImGuiViewport* mainViewport = ImGui::GetMainViewport();
            glm::vec4 viewport_rect(0.0f, 0.0f, mainViewport->Size.x, mainViewport->Size.y);

            KLS::KLS_WorldPos hit_pos;
            if (!KLS::core::KLS_ECSInteraction::ScreenToTerrain(
                m_Input.m_DragCurrent, viewport_rect, camTransform, camComp, m_TerrainMgr, hit_pos))
            {
                return true;
            }

            if (!m_PatrolPlacement.m_HasA)
            {
                m_PatrolPlacement.m_A = hit_pos;
                m_PatrolPlacement.m_HasA = true;
                SpawnCommandPing(hit_pos, IM_COL32(0, 200, 255, 255));
            }
            else
            {
                const KLS::KLS_WorldPos point_a = m_PatrolPlacement.m_A;
                const KLS::KLS_WorldPos point_b = hit_pos;
                SpawnCommandPing(hit_pos, IM_COL32(0, 200, 255, 255));

                const bool append = KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_LEFT_SHIFT)
                    || KLS_EventHandler::IsKeyPressed(KLS_KEYCODE::KEY_RIGHT_SHIFT);
                m_CmdSys->QueuePatrolCommand(m_SelectedUnits, point_a, point_b, append);

                m_PatrolPlacement.m_IsActive = false;
                m_PatrolPlacement.m_HasA = false;
                m_PatrolPlacement.m_HasPreview = false;
            }
            return true;
        }

        bool Level_Game::HandleSingleClickSelect(KLS_ECSWorld* world, const KLSC_Transform& camTransform, const KLSC_Camera& camComp, const glm::vec4& viewportRect, const glm::vec2& mousePos)
        {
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

            KLS_Entity picked = KLS::core::KLS_ECSInteraction::PickEntityFromRay(world, ray_origin, ray_dir, 300.0f);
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

            float min_x = std::min(m_Input.m_DragStart.x, m_Input.m_DragCurrent.x);
            float max_x = std::max(m_Input.m_DragStart.x, m_Input.m_DragCurrent.x);
            float min_y = std::min(m_Input.m_DragStart.y, m_Input.m_DragCurrent.y);
            float max_y = std::max(m_Input.m_DragStart.y, m_Input.m_DragCurrent.y);

            world->forEach<KLSC_Transform, KLSC_Selectable>(
                [&](KLS_Entity entity, KLSC_Transform& t, KLSC_Selectable&)
                {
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
            return true;
        }

        bool Level_Game::HandleResourceClick(KLS::KLS_WorldPos hitPos, bool append)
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
                m_CmdSys->QueueGatherCommand(m_SelectedUnits, resource, append);
                SpawnCommandPing(hitPos, IM_COL32(255, 220, 0, 255));
                return true;
            }
            return false;
        }

        bool Level_Game::HandleBuildingClick(KLS::KLS_WorldPos hitPos, bool append)
        {
            auto* world = getECSWorld();
            KLS_Entity building = {};
            float closest_dist = 6.0f;

            world->forEach<KLSC_Transform, KLSC_Building>(
                [&](KLS_Entity entity, KLSC_Transform& t, KLSC_Building&)
                {
                    float dx = (static_cast<float>(hitPos.m_x) / KLS::COORD_SCALE) - t.m_Translation[0];
                    float dz = (static_cast<float>(hitPos.m_z) / KLS::COORD_SCALE) - t.m_Translation[2];
                    float dist_sq = dx * dx + dz * dz;
                    if (dist_sq < closest_dist * closest_dist)
                    {
                        closest_dist = std::sqrt(dist_sq);
                        building = entity;
                    }
                });

            if (!building.isValid()) return false;

            KLSC_Building b;
            if (!world->getComponent(building, b)) return false;
            if (b.m_BuildState == KLS_BuildingState::Constructed) return false;

            std::vector<KLS_Entity> builders;
            for (KLS_Entity e : m_SelectedUnits)
            {
                KLSC_Gatherer g;
                if (world->getComponent(e, g)) builders.push_back(e);
            }
            if (builders.empty()) return false;

            m_CmdSys->QueueBuildCommand(builders, building, append);
            SpawnCommandPing(hitPos, IM_COL32(80, 160, 255, 255));
            return true;
        }

        bool Level_Game::HandleAttackClick(KLS::KLS_WorldPos hitPos, bool append)
        {
            auto* world = getECSWorld();
            if (!world) return false;

            KLS_Entity target = {};
            float closest_dist = 6.0f;

            world->forEach<KLSC_Transform, KLSC_Health>(
                [&](KLS_Entity entity, KLSC_Transform& t, KLSC_Health&)
                {
                    // Don't attack our own selection.
                    if (std::find(m_SelectedUnits.begin(), m_SelectedUnits.end(), entity) != m_SelectedUnits.end())
                        return;

                    float dx = (static_cast<float>(hitPos.m_x) / KLS::COORD_SCALE) - t.m_Translation[0];
                    float dz = (static_cast<float>(hitPos.m_z) / KLS::COORD_SCALE) - t.m_Translation[2];
                    float dist_sq = dx * dx + dz * dz;
                    if (dist_sq < closest_dist * closest_dist)
                    {
                        closest_dist = std::sqrt(dist_sq);
                        target = entity;
                    }
                });

            if (!target.isValid()) return false;

            m_CmdSys->QueueAttackCommand(m_SelectedUnits, target, append);
            KLS_INFO("Attack order issued.");
            return true;
        }

        bool Level_Game::HandleAttackMoveClick(KLS::KLS_WorldPos hitPos, bool append)
        {
            if (!m_CmdSys || m_SelectedUnits.empty()) return false;

            m_AttackMoveTargeting = false;
            m_CmdSys->QueueAttackMoveCommand(m_SelectedUnits, hitPos, append);
            SpawnCommandPing(hitPos, IM_COL32(255, 80, 80, 255));
            return true;
        }

    }
}
