#include "Level_Game.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

#include "KLS_AOE_ECS.h"

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace KLS
{
    namespace core
    {
        void Level_Game::ImGuiPreFrame(const double& elapsedtime)
        {
            KLS_Level::ImGuiPreFrame(elapsedtime);

            // Feed viewport size to the camera control components so edge scroll knows its bounds.
            ImGuiViewport* vp = ImGui::GetMainViewport();
            if (auto* world = getECSWorld(); world && vp)
            {
                world->forEach<KLSC_CameraControl_RTS>(
                    [vp](KLS_Entity, KLSC_CameraControl_RTS& c)
                    {
                        c.m_ViewportW = static_cast<int>(vp->Size.x);
                        c.m_ViewportH = static_cast<int>(vp->Size.y);
                    });
            }

            ImGui::Begin("Gameplay Debug");
            ImGui::Text("Selected Units: %zu", m_SelectedUnits.size());
			ImGui::Checkbox("Render Debug Info", &m_RenderDebugInfo);
            ImGui::End();

            DrawGhostOverlay();
            DrawRallyOverlay();
            if (m_RenderDebugInfo)
            {
                DrawDebugEntityBounds();
                DrawOccupancyDebugOverlay();   // always: occupied / slope-to-walk / slope-to-build / no-terrain / ok
                DrawHoveredCellOutline();      // always visible
            }
            DrawSelectionRectangle();
            DrawCommandPanel();
        }

        void Level_Game::DrawResourceBar()
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.84f, 0.0f, 1.0f));
            ImGui::Text("Gold: %d", m_PlayerResources.m_Gold); ImGui::SameLine(150);
            ImGui::Text("Wood: %d", m_PlayerResources.m_Wood); ImGui::SameLine(300);
            ImGui::Text("Food: %d", m_PlayerResources.m_Food);
            ImGui::PopStyleColor();
            ImGui::Separator();
        }

        void Level_Game::DrawSelectionPanel()
        {
            struct Group
            {
                const char* m_Name = "";
                const KLS::core::KLS_UnitDef* m_Unit = nullptr;
                const KLS::core::KLS_BuildingDef* m_Building = nullptr;
                const KLS::core::KLS_ResourceDef* m_Resource = nullptr;
                uint32_t m_Count = 0;
                bool m_IsPrimary = false;
                float m_RemainingAmount = 0.0f; // for resources
            };

            std::vector<Group> groups;

            uint32_t primary_def_id = 0;
            uint8_t primary_kind = 0; // 0 = unit, 1 = building, 2 = resource
            {
                KLS_Entity front = m_SelectedUnits.front();
                KLSC_Unit u;
                KLSC_Building b;
                KLSC_ResourceNode r;

                if (getECSWorld()->getComponent(front, u))
                {
                    primary_def_id = u.m_DefId;
                    primary_kind = 0;
                }
                else if (getECSWorld()->getComponent(front, b))
                {
                    primary_def_id = b.m_DefId;
                    primary_kind = 1;
                }
                else if (getECSWorld()->getComponent(front, r))
                {
                    primary_def_id = r.m_DefId;
                    primary_kind = 2;
                }
            }

            for (KLS_Entity e : m_SelectedUnits)
            {
                KLSC_Unit u;
                KLSC_Building b;
                KLSC_ResourceNode r;

                if (getECSWorld()->getComponent(e, u))
                {
                    auto it = std::find_if(groups.begin(), groups.end(),
                        [&](const Group& g)
                        {
                            return g.m_Unit && g.m_Unit->m_Id == u.m_DefId;
                        });

                    if (it != groups.end())
                    {
                        it->m_Count++;
                    }
                    else if (const KLS::core::KLS_UnitDef* d = m_Db->GetUnitDef(u.m_DefId))
                    {
                        Group g;
                        g.m_Name = d->m_Name.c_str();
                        g.m_Unit = d;
                        g.m_Count = 1;
                        g.m_IsPrimary = (u.m_DefId == primary_def_id && primary_kind == 0);
                        groups.push_back(g);
                    }
                }
                else if (getECSWorld()->getComponent(e, b))
                {
                    auto it = std::find_if(groups.begin(), groups.end(),
                        [&](const Group& g)
                        {
                            return g.m_Building && g.m_Building->m_Id == b.m_DefId;
                        });

                    if (it != groups.end())
                    {
                        it->m_Count++;
                    }
                    else if (const KLS::core::KLS_BuildingDef* d = m_Db->GetBuildingDef(b.m_DefId))
                    {
                        Group g;
                        g.m_Name = d->m_Name.c_str();
                        g.m_Building = d;
                        g.m_Count = 1;
                        g.m_IsPrimary = (b.m_DefId == primary_def_id && primary_kind == 1);
                        groups.push_back(g);
                    }
                }
                else if (getECSWorld()->getComponent(e, r))
                {
                    auto it = std::find_if(groups.begin(), groups.end(),
                        [&](const Group& g)
                        {
                            return g.m_Resource && g.m_Resource->m_Id == r.m_DefId;
                        });

                    if (it != groups.end())
                    {
                        it->m_Count++;
                        it->m_RemainingAmount = std::max(it->m_RemainingAmount, r.m_RemainingAmount);
                    }
                    else if (const KLS::core::KLS_ResourceDef* d = m_Db->GetResourceDef(r.m_DefId))
                    {
                        Group g;
                        g.m_Name = d->m_Name.c_str();
                        g.m_Resource = d;
                        g.m_Count = 1;
                        g.m_RemainingAmount = r.m_RemainingAmount;
                        g.m_IsPrimary = (r.m_DefId == primary_def_id && primary_kind == 2);
                        groups.push_back(g);
                    }
                }
            }

            float remaining_height = ImGui::GetContentRegionAvail().y;
            ImGui::BeginChild("Portraits", ImVec2(400, remaining_height), true);

            for (size_t i = 0; i < groups.size(); ++i)
            {
                if (groups[i].m_Unit)
                {
                    DrawUnitPortrait(
                        groups[i].m_Unit,
                        static_cast<int>(groups[i].m_Count),
                        groups[i].m_IsPrimary);
                }
                else
                {
                    ImGui::BeginGroup();

                    if (groups[i].m_IsPrimary)
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.4f, 0.8f, 1.0f));

                    ImGui::Button(groups[i].m_Name, ImVec2(64, 64));

                    if (groups[i].m_IsPrimary)
                        ImGui::PopStyleColor();

                    ImGui::Text("%s", groups[i].m_Name);

                    if (groups[i].m_Resource)
                        ImGui::Text("Remaining: %d", static_cast<int>(groups[i].m_RemainingAmount));

                    ImGui::EndGroup();
                }

                if ((i + 1) % 3 != 0)
                    ImGui::SameLine();
            }

            ImGui::EndChild();
        }

        void Level_Game::DrawCommandGrid(const KLS::core::KLS_UnitDef* primaryUnitDef)
        {
            float remaining_height = ImGui::GetContentRegionAvail().y;
            ImGui::BeginChild("Commands", ImVec2(0, remaining_height), true);

            const std::vector<KLS::core::KLS_CommandDef>* commands = nullptr;
            const KLS::core::KLS_BuildingDef* primaryBuildingDef = nullptr;

            if (primaryUnitDef)
            {
                commands = &primaryUnitDef->m_Commands;
            }
            else if (!m_SelectedUnits.empty())
            {
                KLSC_Building b;
                if (getECSWorld()->getComponent(m_SelectedUnits.front(), b))
                {
                    primaryBuildingDef = m_Db->GetBuildingDef(b.m_DefId);
                    if (primaryBuildingDef)
                    {
                        commands = &primaryBuildingDef->m_Commands;
                    }
                }
            }

            if (!commands || commands->empty())
            {
                ImGui::EndChild();
                return;
            }

            if (primaryBuildingDef)
            {
                KLSC_ProductionQueue pq;
                if (getECSWorld()->getComponent(m_SelectedUnits.front(), pq))
                {
                    if (pq.m_QueuedCount > 0 || pq.m_CurrentUnitDefId != 0)
                    {
                        ImGui::Text("Queue: %d",
                            static_cast<int>(pq.m_QueuedCount) +
                            (pq.m_CurrentUnitDefId != 0 ? 1 : 0));

                        if (pq.m_CurrentUnitDefId != 0)
                        {
                            if (const KLS::core::KLS_UnitDef* cur =
                                m_Db->GetUnitDef(pq.m_CurrentUnitDefId))
                            {
                                float pct = (cur->m_BuildTime > 0.0f)
                                    ? (pq.m_Progress / cur->m_BuildTime)
                                    : 0.0f;

                                ImGui::ProgressBar(std::clamp(pct, 0.0f, 1.0f), ImVec2(200, 12));
                            }
                        }

                        ImGui::Separator();
                    }
                }
            }

            float button_size = 48.0f;
            float button_spacing = 4.0f;
            float grid_width = (button_size * 3) + (button_spacing * 2);
            float avail_width = ImGui::GetContentRegionAvail().x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail_width - grid_width);

            auto* assetMgr = getApplication() ? getApplication()->getAssetManager() : nullptr;

            ImGui::BeginGroup();

            int col = 0;
            for (const auto& cmd : *commands)
            {
                ImTextureID imguiTex = 0;

                if (cmd.m_IconAsset.isValid())
                {
                    auto* app = getApplication();
                    auto* imgui = app ? app->getImGui() : nullptr;
                    auto* derived = app ? app->getDerivedAssets() : nullptr;

                    if (imgui && derived && cmd.m_IconDerivedUuid != 0)
                    {
                        // Check cache first — avoids re-registering every frame
                        auto cacheIt = m_GuiResources.m_IconTextureTokens.find(cmd.m_IconAsset);

                        if (cacheIt != m_GuiResources.m_IconTextureTokens.end())
                        {
                            imguiTex = cacheIt->second;
                        }
                        else if (derived->getStatus(
                            KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU,
                            cmd.m_IconDerivedUuid) == KLS::core::KLS_ASSET_STATUS::KLSAS_LOADED)
                        {
                            if (auto asset = derived->get(
                                KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU,
                                cmd.m_IconDerivedUuid))
                            {
                                if (auto gpuTex =
                                    std::dynamic_pointer_cast<const KLS::core::KLS_Texture_GPU>(asset))
                                {
                                    ImTextureID token = imgui->registerTexture(gpuTex);

                                    if (token != 0)
                                    {
                                        m_GuiResources.m_IconTextureTokens[cmd.m_IconAsset] = token;
                                        imguiTex = token;
                                    }
                                }
                            }
                        }
                    }
                }

                bool clicked = false;

                if (imguiTex != 0)
                {
                    clicked = ImGui::ImageButton(
                        cmd.m_Name.c_str(),
                        imguiTex,
                        ImVec2(button_size, button_size));
                }
                else
                {
                    clicked = ImGui::Button(
                        cmd.m_Name.c_str(),
                        ImVec2(button_size, button_size));
                }

                if (clicked)
                {
                    OnCommandButtonClicked(cmd);
                }

                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", cmd.m_Tooltip.c_str());
                }

                col++;

                if (col % 3 != 0)
                    ImGui::SameLine(0, button_spacing);
            }

            ImGui::EndGroup();
            ImGui::EndChild();
        }

        void Level_Game::DrawCommandPanel()
        {
            if (m_SelectedUnits.empty())
                return;

            const KLS::core::KLS_UnitDef* primary_unit_def = nullptr;
            {
                KLSC_Unit u;
                if (getECSWorld()->getComponent(m_SelectedUnits.front(), u))
                    primary_unit_def = m_Db->GetUnitDef(u.m_DefId);
            }

            ImGuiViewport* viewport = ImGui::GetMainViewport();

            float panel_height = 200.0f;

            ImGui::SetNextWindowPos(
                ImVec2(viewport->Pos.x, viewport->Pos.y + viewport->Size.y - panel_height));

            ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, panel_height));

            ImGuiWindowFlags flags =
                ImGuiWindowFlags_NoTitleBar |
                ImGuiWindowFlags_NoResize |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoScrollbar;

            ImGui::Begin("CommandPanel", nullptr, flags);

            DrawResourceBar();
            DrawSelectionPanel();

            ImGui::SameLine();

            DrawCommandGrid(primary_unit_def);

            ImGui::End();
        }

        void Level_Game::DrawUnitPortrait(
            const KLS::core::KLS_UnitDef* def,
            int count,
            bool isSelected)
        {
            if (!def)
                return;

            ImGui::BeginGroup();

            if (isSelected)
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.4f, 0.8f, 1.0f));

            ImGui::Button(def->m_Name.c_str(), ImVec2(64, 64));

            if (isSelected)
                ImGui::PopStyleColor();

            ImGui::Text("%s", def->m_Name.c_str());
            ImGui::ProgressBar(1.0f, ImVec2(64, 12));

            if (count > 1)
            {
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 70.0f);
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 40.0f);
                ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "x%d", count);
            }

            ImGui::EndGroup();
        }

        void Level_Game::DrawGhostOverlay()
        {
            if (!m_BuildingPlacement.m_IsActive ||
                !m_BuildingPlacement.m_GhostEntity.isValid())
            {
                return;
            }

            KLSC_Transform ghostT;
            KLSC_Camera camComp;

            if (!getECSWorld()->getComponent(m_BuildingPlacement.m_GhostEntity, ghostT) ||
                !getECSWorld()->getComponent(m_CameraEntity, camComp))
            {
                return;
            }

            const KLS::core::KLS_BuildingDef* bdef =
                m_Db->GetBuildingDef(m_BuildingPlacement.m_BuildingDefId);

            float half_x = (bdef->m_SizeX) / 2.0f;
            float half_z = (bdef->m_SizeZ) / 2.0f;

            float cx = ghostT.m_Translation[0];
            float cz = ghostT.m_Translation[2];

            glm::vec3 corners[4];

            corners[0] = { cx - half_x, GetTerrainHeight(cx - half_x, cz - half_z), cz - half_z };
            corners[1] = { cx + half_x, GetTerrainHeight(cx + half_x, cz - half_z), cz - half_z };
            corners[2] = { cx + half_x, GetTerrainHeight(cx + half_x, cz + half_z), cz + half_z };
            corners[3] = { cx - half_x, GetTerrainHeight(cx - half_x, cz + half_z), cz + half_z };

            ImGuiViewport* viewport = ImGui::GetMainViewport();

            glm::mat4 vp = glm::perspective(
                camComp.m_VerticalFovRadians,
                viewport->Size.x / viewport->Size.y,
                camComp.m_NearPlane,
                camComp.m_FarPlane);

            KLSC_Transform camT;
            getECSWorld()->getComponent(m_CameraEntity, camT);

            glm::quat q(
                camT.m_Rotation[3],
                camT.m_Rotation[0],
                camT.m_Rotation[1],
                camT.m_Rotation[2]);

            glm::mat4 view = glm::mat4_cast(glm::inverse(q));

            view = glm::translate(
                view,
                -glm::vec3(
                    camT.m_Translation[0],
                    camT.m_Translation[1],
                    camT.m_Translation[2]));

            vp = vp * view;

            ImVec2 screen_corners[4];

            for (int i = 0; i < 4; ++i)
            {
                glm::vec4 clip = vp * glm::vec4(corners[i], 1.0f);

                if (clip.w <= 0.0f)
                    return;

                glm::vec3 ndc = glm::vec3(clip) / clip.w;

                screen_corners[i] = ImVec2(
                    (ndc.x * 0.5f + 0.5f) * viewport->Size.x,
                    (1.0f - (ndc.y * 0.5f + 0.5f)) * viewport->Size.y);
            }

            ImU32 color =
                (m_BuildingPlacement.m_GhostValidity > 0.5f)
                ? IM_COL32(0, 255, 0, 255)
                : IM_COL32(255, 0, 0, 255);

            ImDrawList* draw_list = ImGui::GetForegroundDrawList();

            draw_list->AddPolyline(
                screen_corners,
                4,
                color,
                ImDrawFlags_Closed,
                2.0f);
        }

        void Level_Game::OnCommandButtonClicked(const KLS::core::KLS_CommandDef& cmd)
        {
            if (cmd.m_Type == KLS::core::KLS_CommandType::Build)
            {
                m_BuildingPlacement.m_IsActive = true;
                m_BuildingPlacement.m_BuildingDefId = m_Db->HashString(cmd.m_TargetBuildingName);

                KLS_INFO("Entering Build Mode for {0}", cmd.m_TargetBuildingName);
            }
            else if (cmd.m_Type == KLS::core::KLS_CommandType::Stop)
            {
                m_CmdSys->QueueStopCommand(m_SelectedUnits);
            }
            else if (cmd.m_Type == KLS::core::KLS_CommandType::Train)
            {
                uint32_t unitDefId = m_Db->HashString(cmd.m_TargetUnitName);
                m_CmdSys->QueueTrainCommand(m_SelectedUnits, unitDefId);
            }
        }

        void Level_Game::DrawDebugEntityBounds()
        {
            auto* world = getECSWorld();

            if (!world)
                return;

            KLSC_Transform camT;
            KLSC_Camera camComp;

            if (!world->getComponent(m_CameraEntity, camT) ||
                !world->getComponent(m_CameraEntity, camComp))
            {
                return;
            }

            ImGuiViewport* vp = ImGui::GetMainViewport();

            glm::mat4 vp_mat = glm::perspective(
                camComp.m_VerticalFovRadians,
                vp->Size.x / vp->Size.y,
                camComp.m_NearPlane,
                camComp.m_FarPlane);

            glm::quat q(
                camT.m_Rotation[3],
                camT.m_Rotation[0],
                camT.m_Rotation[1],
                camT.m_Rotation[2]);

            glm::mat4 view = glm::mat4_cast(glm::inverse(q));

            view = glm::translate(
                view,
                -glm::vec3(
                    camT.m_Translation[0],
                    camT.m_Translation[1],
                    camT.m_Translation[2]));

            vp_mat = vp_mat * view;

            ImDrawList* draw = ImGui::GetForegroundDrawList();

            world->forEach<KLSC_Transform, KLSC_Selectable>(
                [&](KLS_Entity entity, KLSC_Transform& t, KLSC_Selectable&)
                {
                    // Half-extent by component type
                    float hx = 0.5f, hy = 1.0f, hz = 0.5f;
                    ImU32 color = IM_COL32(255, 255, 255, 255); // white default (unit)

                    if (KLSC_Building b; world->getComponent(entity, b))
                    {
                        hx = 3.0f;
                        hy = 2.0f;
                        hz = 3.0f;
                        color = IM_COL32(255, 60, 60, 255); // red = building
                    }
                    else if (KLSC_ResourceNode r; world->getComponent(entity, r))
                    {
                        hx = 1.5f;
                        hy = 1.0f;
                        hz = 1.5f;

                        color = (r.m_Type == KLS_ResourceType::Gold)
                            ? IM_COL32(255, 220, 0, 255)   // yellow = gold
                            : IM_COL32(60, 200, 60, 255);  // green = tree
                    }

                    // 8 corners of the AABB
                    glm::vec3 corners[8];
                    int idx = 0;

                    for (int ix = 0; ix < 2; ++ix)
                    {
                        for (int iy = 0; iy < 2; ++iy)
                        {
                            for (int iz = 0; iz < 2; ++iz)
                            {
                                corners[idx++] = glm::vec3(
                                    t.m_Translation[0] + (ix ? hx : -hx),
                                    t.m_Translation[1] + (iy ? hy : -hy) + hy, // base at y, top at y + 2*hy
                                    t.m_Translation[2] + (iz ? hz : -hz));
                            }
                        }
                    }

                    // Project to screen
                    glm::vec2 s[8];
                    bool ok = true;

                    for (int i = 0; i < 8; ++i)
                    {
                        glm::vec4 clip = vp_mat * glm::vec4(corners[i], 1.0f);

                        if (clip.w <= 0.0f)
                        {
                            ok = false;
                            break;
                        }

                        glm::vec3 ndc = glm::vec3(clip) / clip.w;

                        s[i] = glm::vec2(
                            (ndc.x * 0.5f + 0.5f) * vp->Size.x,
                            (1.0f - (ndc.y * 0.5f + 0.5f)) * vp->Size.y);
                    }

                    if (!ok)
                        return;

                    // 12 edges: bottom 4, top 4, 4 verticals
                    // Corners indexed as: i = ix*4 + iy*2 + iz
                    const int edges[12][2] =
                    {
                        { 0,1 },{ 1,3 },{ 3,2 },{ 2,0 }, // bottom (iy=0)
                        { 4,5 },{ 5,7 },{ 7,6 },{ 6,4 }, // top (iy=1)
                        { 0,4 },{ 1,5 },{ 2,6 },{ 3,7 }  // verticals
                    };

                    for (const auto& e : edges)
                    {
                        draw->AddLine(
                            ImVec2(s[e[0]].x, s[e[0]].y),
                            ImVec2(s[e[1]].x, s[e[1]].y),
                            color,
                            1.5f);
                    }
                });
        }

        void Level_Game::DrawRallyOverlay()
        {
            if (m_SelectedUnits.empty())
                return;

            auto* world = getECSWorld();

            if (!world)
                return;

            KLS_Entity primary = m_SelectedUnits.front();

            KLSC_ProductionQueue pq;

            if (!world->getComponent(primary, pq) || !pq.m_HasRallyPoint)
                return;

            KLSC_Transform buildingT;

            if (!world->getComponent(primary, buildingT))
                return;

            KLSC_Transform camT;
            KLSC_Camera camComp;

            if (!world->getComponent(m_CameraEntity, camT) ||
                !world->getComponent(m_CameraEntity, camComp))
            {
                return;
            }

            ImGuiViewport* vp = ImGui::GetMainViewport();

            glm::mat4 vp_mat = glm::perspective(
                camComp.m_VerticalFovRadians,
                vp->Size.x / vp->Size.y,
                camComp.m_NearPlane,
                camComp.m_FarPlane);

            glm::quat q(
                camT.m_Rotation[3],
                camT.m_Rotation[0],
                camT.m_Rotation[1],
                camT.m_Rotation[2]);

            glm::mat4 view = glm::mat4_cast(glm::inverse(q));

            view = glm::translate(
                view,
                -glm::vec3(
                    camT.m_Translation[0],
                    camT.m_Translation[1],
                    camT.m_Translation[2]));

            vp_mat = vp_mat * view;

            auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
                {
                    glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);

                    if (clip.w <= 0.0f)
                        return false;

                    glm::vec3 ndc = glm::vec3(clip) / clip.w;

                    out = ImVec2(
                        (ndc.x * 0.5f + 0.5f) * vp->Size.x,
                        (1.0f - (ndc.y * 0.5f + 0.5f)) * vp->Size.y);

                    return true;
                };

            // Both endpoints snap to the terrain surface so the line lies on the
            // ground regardless of the building's elevation or the rally's elevation.
            const float bx = buildingT.m_Translation[0];
            const float bz = buildingT.m_Translation[2];

            const float rx = static_cast<float>(pq.m_RallyPoint.m_x) / KLS::COORD_SCALE;
            const float rz = static_cast<float>(pq.m_RallyPoint.m_z) / KLS::COORD_SCALE;

            const float by = GetTerrainHeight(bx, bz);
            const float ry = GetTerrainHeight(rx, rz);

            glm::vec3 building_world(bx, by, bz);
            glm::vec3 rally_world(rx, ry, rz);

            ImVec2 sb, sr;

            const bool have_b = project(building_world, sb);
            const bool have_r = project(rally_world, sr);

            ImDrawList* draw = ImGui::GetForegroundDrawList();

            if (have_b && have_r)
            {
                const float dx = sr.x - sb.x;
                const float dz = sr.y - sb.y;
                const float len = std::sqrt(dx * dx + dz * dz);

                const float dash = 8.0f;
                const float gap = 4.0f;
                const float step = dash + gap;

                const int segments = static_cast<int>(len / step);

                for (int i = 0; i < segments; ++i)
                {
                    const float t0 = (static_cast<float>(i) * step) / len;
                    const float t1 = (static_cast<float>(i) * step + dash) / len;

                    ImVec2 a(sb.x + dx * t0, sb.y + dz * t0);
                    ImVec2 b(sb.x + dx * t1, sb.y + dz * t1);

                    draw->AddLine(a, b, IM_COL32(255, 220, 0, 180), 2.0f);
                }
            }

            if (have_r)
            {
                draw->AddCircleFilled(sr, 6.0f, IM_COL32(255, 220, 0, 220));
                draw->AddCircle(sr, 10.0f, IM_COL32(255, 220, 0, 255), 16, 2.0f);
            }
        }

        bool Level_Game::FootprintTooSteep(const KLS::KLS_AABB& bounds) const
        {
            if (!m_TerrainMgr) return true;

            const KLS::KLS_WorldPos corners[4] = {
                bounds.m_min,
                KLS::KLS_WorldPos(bounds.m_max.m_x, 0, bounds.m_min.m_z),
                bounds.m_max,
                KLS::KLS_WorldPos(bounds.m_min.m_x, 0, bounds.m_max.m_z) };

            int32_t min_h = INT32_MAX, max_h = INT32_MIN;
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
            return !terrain_valid || (max_h - min_h > 1000);
        }

        void Level_Game::DrawOccupancyDebugOverlay()
        {
            auto* world = getECSWorld();
            if (!world || !m_OccupancyMgr) return;

            float target_x = 0.0f, target_z = 0.0f;
            bool found_target = false;
            world->forEach<KLSC_CameraControl_RTS>([&](KLS_Entity, KLSC_CameraControl_RTS& c)
                {
                    target_x = c.m_TargetX;
                    target_z = c.m_TargetZ;
                    found_target = true;
                });
            if (!found_target) return;

            glm::mat4 vp_mat;
            ImVec2 vp_size;
            if (!BuildOverlayProjection(vp_mat, vp_size)) return;

            auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
                {
                    glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);
                    if (clip.w <= 0.0f) return false;
                    glm::vec3 ndc = glm::vec3(clip) / clip.w;
                    out = ImVec2((ndc.x * 0.5f + 0.5f) * vp_size.x,
                        (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
                    return true;
                };

            // Reference unit profile: primary selected unit if any, else Worker.
            KLS::KLS_MovementProfile refProfile = { 1.05f, 5.0f, 1.0f, 5.0f };   // Worker fallback
            if (!m_SelectedUnits.empty())
            {
                KLSC_Unit u;
                if (world->getComponent(m_SelectedUnits.front(), u))
                {
                    if (const KLS::core::KLS_UnitDef* udef = m_Db->GetUnitDef(u.m_DefId))
                        refProfile = udef->m_MoveProfile;
                }
            }

            // Reference building footprint for the "too steep to build" check:
            // the building currently being placed, else the Town Center.
            const KLS::core::KLS_BuildingDef* refBld = nullptr;
            if (m_BuildingPlacement.m_IsActive)
                refBld = m_Db->GetBuildingDef(m_BuildingPlacement.m_BuildingDefId);
            if (!refBld)
                refBld = m_Db->GetBuildingDefByName("TownCenter");

            const int64_t bld_half_x = refBld ? (static_cast<int64_t>(refBld->m_SizeX) * KLS::COORD_SCALE) / 2 : 0;
            const int64_t bld_half_z = refBld ? (static_cast<int64_t>(refBld->m_SizeZ) * KLS::COORD_SCALE) / 2 : 0;

            const int32_t tcx = static_cast<int32_t>(std::floor(target_x));
            const int32_t tcz = static_cast<int32_t>(std::floor(target_z));

            ImDrawList* draw = ImGui::GetForegroundDrawList();

            for (int32_t dz = -k_OverlayHalfExtent; dz <= k_OverlayHalfExtent; ++dz)
            {
                for (int32_t dx = -k_OverlayHalfExtent; dx <= k_OverlayHalfExtent; ++dx)
                {
                    const int32_t cx = tcx + dx;
                    const int32_t cz = tcz + dz;

                    ImU32 color = 0;
                    bool haveColor = false;

                    // 1) Occupied — building or resource reservation on this cell.
                    {
                        KLS::KLS_AABB cell_bounds;
                        cell_bounds.m_min = KLS::KLS_WorldPos(
                            static_cast<int64_t>(cx) * KLS::COORD_SCALE, 0,
                            static_cast<int64_t>(cz) * KLS::COORD_SCALE);
                        cell_bounds.m_max = KLS::KLS_WorldPos(
                            static_cast<int64_t>(cx + 1) * KLS::COORD_SCALE, 0,
                            static_cast<int64_t>(cz + 1) * KLS::COORD_SCALE);

                        if (m_OccupancyMgr->IsOccupied(cell_bounds, KLS::KLS_OccupancyCategory::NavigationObstacle, true))
                        {
                            color = IM_COL32(220, 40, 40, 140);   // red = occupied
                            haveColor = true;
                        }
                    }

                    // 2) Terrain / walkability from the navigator (real unit profile).
                    if (!haveColor)
                    {
                        const KLS::KLS_NavBlock block = m_NavMgr
                            ? m_NavMgr->EvaluateCell(cx, cz, refProfile)
                            : KLS::KLS_NavBlock::TerrainUnavailable;

                        switch (block)
                        {
                        case KLS::KLS_NavBlock::TerrainUnavailable:
                            color = IM_COL32(120, 120, 120, 90);  // grey = no terrain
                            haveColor = true;
                            break;
                        case KLS::KLS_NavBlock::TooSteep:
                            color = IM_COL32(230, 140, 30, 140);  // orange = too steep to walk
                            haveColor = true;
                            break;
                        case KLS::KLS_NavBlock::Occupied:
                            // EvaluateCell's occupancy check has the inset and may disagree
                            // with IsOccupied on edge cells; treat as occupied (red).
                            color = IM_COL32(220, 40, 40, 140);
                            haveColor = true;
                            break;
                        default:
                            break;                                // walkable — fall through to build check
                        }
                    }

                    // 3) Too steep to build the reference building centred on this cell.
                    if (!haveColor && refBld)
                    {
                        const KLS::KLS_WorldPos center(
                            static_cast<int64_t>(cx) * KLS::COORD_SCALE + KLS::COORD_SCALE / 2, 0,
                            static_cast<int64_t>(cz) * KLS::COORD_SCALE + KLS::COORD_SCALE / 2);

                        KLS::KLS_AABB bounds;
                        bounds.m_min = KLS::KLS_WorldPos(center.m_x - bld_half_x, 0, center.m_z - bld_half_z);
                        bounds.m_max = KLS::KLS_WorldPos(center.m_x + bld_half_x, 0, center.m_z + bld_half_z);

                        if (FootprintTooSteep(bounds))
                        {
                            color = IM_COL32(240, 220, 40, 140);  // yellow = too steep to build
                            haveColor = true;
                        }
                    }

                    // 4) Otherwise placeable + walkable.
                    if (!haveColor)
                        color = IM_COL32(40, 200, 60, 110);       // green

                    const float wx = static_cast<float>(cx) + 0.5f;
                    const float wz = static_cast<float>(cz) + 0.5f;
                    const float half = 0.45f;
                    glm::vec3 corners[4] = {
                        { wx - half, GetTerrainHeight(wx - half, wz - half), wz - half },
                        { wx + half, GetTerrainHeight(wx + half, wz - half), wz - half },
                        { wx + half, GetTerrainHeight(wx + half, wz + half), wz + half },
                        { wx - half, GetTerrainHeight(wx - half, wz + half), wz + half }
                    };

                    ImVec2 s[4];
                    bool ok = true;
                    for (int i = 0; i < 4; ++i) { if (!project(corners[i], s[i])) { ok = false; break; } }
                    if (!ok) continue;

                    draw->AddQuadFilled(s[0], s[1], s[2], s[3], color);
                    draw->AddQuad(s[0], s[1], s[2], s[3], color, 1.0f);
                }
            }
        }

        bool Level_Game::BuildOverlayProjection(
            glm::mat4& out_vp,
            ImVec2& out_viewport_size) const
        {
            auto* world = getECSWorld();

            if (!world)
                return false;

            KLSC_Transform camT;
            KLSC_Camera camComp;

            if (!world->getComponent(m_CameraEntity, camT) ||
                !world->getComponent(m_CameraEntity, camComp))
            {
                return false;
            }

            ImGuiViewport* vp = ImGui::GetMainViewport();

            glm::mat4 vp_mat = glm::perspective(
                camComp.m_VerticalFovRadians,
                vp->Size.x / vp->Size.y,
                camComp.m_NearPlane,
                camComp.m_FarPlane);

            glm::quat q(
                camT.m_Rotation[3],
                camT.m_Rotation[0],
                camT.m_Rotation[1],
                camT.m_Rotation[2]);

            glm::mat4 view = glm::mat4_cast(glm::inverse(q));

            view = glm::translate(
                view,
                -glm::vec3(
                    camT.m_Translation[0],
                    camT.m_Translation[1],
                    camT.m_Translation[2]));

            out_vp = vp_mat * view;
            out_viewport_size = vp->Size;

            return true;
        }

        void Level_Game::DrawHoveredCellOutline()
        {
            if (!m_Input.m_HasHoveredCell)
                return;

            glm::mat4 vp_mat;
            ImVec2 vp_size;

            if (!BuildOverlayProjection(vp_mat, vp_size))
                return;

            auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
                {
                    glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);

                    if (clip.w <= 0.0f)
                        return false;

                    glm::vec3 ndc = glm::vec3(clip) / clip.w;

                    out = ImVec2(
                        (ndc.x * 0.5f + 0.5f) * vp_size.x,
                        (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);

                    return true;
                };

            const float wx = static_cast<float>(m_Input.m_HoveredCellX) + 0.5f;
            const float wz = static_cast<float>(m_Input.m_HoveredCellZ) + 0.5f;

            const float half = 0.45f;

            glm::vec3 corners[4] =
            {
                { wx - half, GetTerrainHeight(wx - half, wz - half), wz - half },
                { wx + half, GetTerrainHeight(wx + half, wz - half), wz - half },
                { wx + half, GetTerrainHeight(wx + half, wz + half), wz + half },
                { wx - half, GetTerrainHeight(wx - half, wz + half), wz + half }
            };

            ImVec2 s[4];

            for (int i = 0; i < 4; ++i)
            {
                if (!project(corners[i], s[i]))
                    return;
            }

            ImDrawList* draw = ImGui::GetForegroundDrawList();

            draw->AddQuad(
                s[0],
                s[1],
                s[2],
                s[3],
                IM_COL32(255, 255, 255, 255),
                2.5f);
        }

        void Level_Game::DrawSelectionRectangle()
        {
            if (!m_Input.m_IsDraggingBox)
                return;

            ImDrawList* draw_list = ImGui::GetForegroundDrawList();

            const ImVec2 p1(
                std::min(m_Input.m_DragStart.x, m_Input.m_DragCurrent.x),
                std::min(m_Input.m_DragStart.y, m_Input.m_DragCurrent.y));

            const ImVec2 p2(
                std::max(m_Input.m_DragStart.x, m_Input.m_DragCurrent.x),
                std::max(m_Input.m_DragStart.y, m_Input.m_DragCurrent.y));

            draw_list->AddRectFilled(p1, p2, IM_COL32(0, 255, 0, 40));
            draw_list->AddRect(p1, p2, IM_COL32(0, 255, 0, 255));
        }
    }
}