#include "KLS_AOE_GameHud.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include "KLS_AOE_ECS.h"

#include <algorithm>

namespace KLS::core
{
    KLS_AOE_GameHud::KLS_AOE_GameHud(
        KLS_ECSWorld* world,
        KLS_GameDatabase* db,
        const std::vector<KLS_Entity>* selectedUnits,
        KLS_AOE_PlayerManager* players,
        uint8_t localPlayerId,
        KLS::core::KLS_AssetManager* assetMgr,
        KLS::core::KLS_DerivedAssetManager* derived,
        KLS::core::KLS_ImGui* imgui,
        KLS_AOE_GuiResourceState* guiResources,
        CommandClickedFn onCommandClicked)
        : m_World(world)
        , m_Db(db)
        , m_SelectedUnits(selectedUnits)
        , m_Players(players)
        , m_LocalPlayerId(localPlayerId)
        , m_AssetMgr(assetMgr)
        , m_Derived(derived)
        , m_ImGui(imgui)
        , m_GuiResources(guiResources)
        , m_OnCommandClicked(std::move(onCommandClicked))
    {}

    void KLS_AOE_GameHud::Draw()
    {
        if (!m_World || !m_SelectedUnits || m_SelectedUnits->empty()) return;

        const KLS_UnitDef* primary_unit_def = nullptr;
        {
            KLSC_Unit u;
            if (m_World->getComponent(m_SelectedUnits->front(), u))
                primary_unit_def = m_Db ? m_Db->GetUnitDef(u.m_DefId) : nullptr;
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

    void KLS_AOE_GameHud::DrawResourceBar()
    {
        if (!m_Players) return;
        const KLS_AOE_PlayerState* player = m_Players->GetPlayer(m_LocalPlayerId);
        if (!player) return;

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.84f, 0.0f, 1.0f));
        ImGui::Text("Gold: %d", player->m_Resources.m_Gold); ImGui::SameLine(150);
        ImGui::Text("Wood: %d", player->m_Resources.m_Wood); ImGui::SameLine(300);
        ImGui::Text("Food: %d", player->m_Resources.m_Food);
        ImGui::PopStyleColor();
        ImGui::Separator();
    }

    void KLS_AOE_GameHud::DrawSelectionPanel()
    {
        struct Group
        {
            const char* m_Name = "";
            const KLS_UnitDef* m_Unit = nullptr;
            const KLS_BuildingDef* m_Building = nullptr;
            const KLS_ResourceDef* m_Resource = nullptr;
            uint32_t m_Count = 0;
            bool m_IsPrimary = false;
            float m_RemainingAmount = 0.0f;
            float m_BuildProgress = 0.0f;
            uint8_t m_BuildState = 0;
            float m_HealthFrac = 1.0f;
        };

        std::vector<Group> groups;

        if (!m_SelectedUnits || m_SelectedUnits->empty()) return;

        uint32_t primary_def_id = 0;
        uint8_t primary_kind = 0;
        {
            KLS_Entity front = m_SelectedUnits->front();
            KLSC_Unit u;
            KLSC_Building b;
            KLSC_ResourceNode r;

            if (m_World->getComponent(front, u)) { primary_def_id = u.m_DefId; primary_kind = 0; }
            else if (m_World->getComponent(front, b)) { primary_def_id = b.m_DefId; primary_kind = 1; }
            else if (m_World->getComponent(front, r)) { primary_def_id = r.m_DefId; primary_kind = 2; }
        }

        for (KLS_Entity e : *m_SelectedUnits)
        {
            KLSC_Unit u;
            KLSC_Building b;
            KLSC_ResourceNode r;

            if (m_World->getComponent(e, u))
            {
                auto it = std::find_if(groups.begin(), groups.end(),
                    [&](const Group& g) { return g.m_Unit && g.m_Unit->m_Id == u.m_DefId; });

                if (it != groups.end())
                {
                    it->m_Count++;
                }
                else if (const KLS_UnitDef* d = m_Db->GetUnitDef(u.m_DefId))
                {
                    Group g;
                    g.m_Name = d->m_Name.c_str();
                    g.m_Unit = d;
                    g.m_Count = 1;
                    g.m_IsPrimary = (u.m_DefId == primary_def_id && primary_kind == 0);
                    KLSC_Health health;
                    if (m_World->getComponent(e, health) && health.m_Max > 0.0f)
                        g.m_HealthFrac = std::clamp(health.m_Current / health.m_Max, 0.0f, 1.0f);
                    groups.push_back(g);
                }
            }
            else if (m_World->getComponent(e, b))
            {
                auto it = std::find_if(groups.begin(), groups.end(),
                    [&](const Group& g) { return g.m_Building && g.m_Building->m_Id == b.m_DefId; });

                if (it != groups.end())
                {
                    it->m_Count++;
                }
                else if (const KLS_BuildingDef* d = m_Db->GetBuildingDef(b.m_DefId))
                {
                    Group g;
                    g.m_Name = d->m_Name.c_str();
                    g.m_Building = d;
                    g.m_Count = 1;
                    g.m_IsPrimary = (b.m_DefId == primary_def_id && primary_kind == 1);
                    g.m_BuildProgress = b.m_BuildProgress;
                    g.m_BuildState = static_cast<uint8_t>(b.m_BuildState);
                    KLSC_Health health;
                    if (m_World->getComponent(e, health) && health.m_Max > 0.0f)
                        g.m_HealthFrac = std::clamp(health.m_Current / health.m_Max, 0.0f, 1.0f);
                    groups.push_back(g);
                }
            }
            else if (m_World->getComponent(e, r))
            {
                auto it = std::find_if(groups.begin(), groups.end(),
                    [&](const Group& g) { return g.m_Resource && g.m_Resource->m_Id == r.m_DefId; });

                if (it != groups.end())
                {
                    it->m_Count++;
                    it->m_RemainingAmount = std::max(it->m_RemainingAmount, r.m_RemainingAmount);
                }
                else if (const KLS_ResourceDef* d = m_Db->GetResourceDef(r.m_DefId))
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
                DrawUnitPortrait(groups[i].m_Unit, static_cast<int>(groups[i].m_Count), groups[i].m_IsPrimary, groups[i].m_HealthFrac);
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

                if (groups[i].m_Building)
                {
                    const KLS_BuildingState bs = static_cast<KLS_BuildingState>(groups[i].m_BuildState);
                    if (bs == KLS_BuildingState::Site)
                        ImGui::Text("Waiting for builder");
                    else if (bs == KLS_BuildingState::UnderConstruction)
                        ImGui::ProgressBar(groups[i].m_BuildProgress, ImVec2(64, 12));
                    else if (groups[i].m_HealthFrac < 0.999f)
                        ImGui::ProgressBar(groups[i].m_HealthFrac, ImVec2(64, 12));
                }

                ImGui::EndGroup();
            }

            if ((i + 1) % 3 != 0)
                ImGui::SameLine();
        }

        ImGui::EndChild();
    }

    uint8_t KLS_AOE_GameHud::PrimaryOwnerId() const
    {
        if (m_World && m_SelectedUnits && !m_SelectedUnits->empty())
        {
            KLSC_PlayerOwner owner;
            if (m_World->getComponent(m_SelectedUnits->front(), owner))
                return owner.m_PlayerId;
        }
        return m_LocalPlayerId;
    }

    bool KLS_AOE_GameHud::ResolveCommandCost(const KLS_CommandDef& cmd, KLS_CostDef& outCost) const
    {
        outCost = KLS_CostDef{};
        if (!m_Db) return false;

        if (cmd.m_Type == KLS_CommandType::Train && !cmd.m_TargetUnitName.empty())
        {
            if (const KLS_UnitDef* d = m_Db->GetUnitDefByName(cmd.m_TargetUnitName))
            {
                outCost = d->m_Cost;
                return true;
            }
        }
        else if (cmd.m_Type == KLS_CommandType::Build && !cmd.m_TargetBuildingName.empty())
        {
            if (const KLS_BuildingDef* d = m_Db->GetBuildingDefByName(cmd.m_TargetBuildingName))
            {
                outCost = d->m_Cost;
                return true;
            }
        }
        return false;
    }

    void KLS_AOE_GameHud::DrawCommandGrid(const KLS_UnitDef* primaryUnitDef)
    {
        float remaining_height = ImGui::GetContentRegionAvail().y;
        ImGui::BeginChild("Commands", ImVec2(0, remaining_height), true);

        const std::vector<KLS_CommandDef>* commands = nullptr;
        const KLS_BuildingDef* primaryBuildingDef = nullptr;

        if (primaryUnitDef)
        {
            commands = &primaryUnitDef->m_Commands;
        }
        else if (m_SelectedUnits && !m_SelectedUnits->empty())
        {
            KLSC_Building b;
            if (m_World->getComponent(m_SelectedUnits->front(), b))
            {
                primaryBuildingDef = m_Db->GetBuildingDef(b.m_DefId);
                if (primaryBuildingDef)
                    commands = &primaryBuildingDef->m_Commands;
            }
        }

        if (!commands || commands->empty())
        {
            ImGui::EndChild();
            return;
        }

        bool commandsLocked = false;
        if (primaryBuildingDef && m_SelectedUnits && !m_SelectedUnits->empty())
        {
            KLSC_Building b;
            if (m_World->getComponent(m_SelectedUnits->front(), b))
                commandsLocked = (b.m_BuildState != KLS_BuildingState::Constructed);
        }

        if (primaryBuildingDef)
        {
            KLSC_ProductionQueue pq;
            if (m_World->getComponent(m_SelectedUnits->front(), pq))
            {
                if (pq.m_QueuedCount > 0 || pq.m_CurrentUnitDefId != 0)
                {
                    ImGui::Text("Queue: %d",
                        static_cast<int>(pq.m_QueuedCount) +
                        (pq.m_CurrentUnitDefId != 0 ? 1 : 0));

                    if (pq.m_CurrentUnitDefId != 0)
                    {
                        if (const KLS_UnitDef* cur = m_Db->GetUnitDef(pq.m_CurrentUnitDefId))
                        {
                            float pct = (cur->m_BuildTime > 0.0f) ? (pq.m_Progress / cur->m_BuildTime) : 0.0f;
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

        ImGui::BeginGroup();
        if (commandsLocked) ImGui::BeginDisabled(true);

        const uint8_t ownerId = PrimaryOwnerId();

        int col = 0;
        for (const auto& cmd : *commands)
        {
            ImTextureID imguiTex = 0;

            if (cmd.m_IconAsset.isValid())
            {
                if (m_ImGui && m_Derived && cmd.m_IconDerivedUuid != 0)
                {
                    auto cacheIt = m_GuiResources->m_IconTextureTokens.find(cmd.m_IconAsset);

                    if (cacheIt != m_GuiResources->m_IconTextureTokens.end())
                    {
                        imguiTex = cacheIt->second;
                    }
                    else if (m_Derived->getStatus(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, cmd.m_IconDerivedUuid) == KLS_ASSET_STATUS::KLSAS_LOADED)
                    {
                        if (auto asset = m_Derived->get(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, cmd.m_IconDerivedUuid))
                        {
                            if (auto gpuTex = std::dynamic_pointer_cast<const KLS_Texture_GPU>(asset))
                            {
                                ImTextureID token = m_ImGui->registerTexture(gpuTex);
                                if (token != 0)
                                {
                                    m_GuiResources->m_IconTextureTokens[cmd.m_IconAsset] = token;
                                    imguiTex = token;
                                }
                            }
                        }
                    }
                }
            }

            // Per-button affordability.
            KLS_CostDef cost;
            const bool hasCost = ResolveCommandCost(cmd, cost);
            const bool affordable = !hasCost || !m_Players || m_Players->CanAfford(ownerId, cost);
            const bool disabled = commandsLocked || !affordable;

            if (disabled && !commandsLocked) ImGui::BeginDisabled(true);

            bool clicked = false;
            if (imguiTex != 0)
                clicked = ImGui::ImageButton(cmd.m_Name.c_str(), imguiTex, ImVec2(button_size, button_size));
            else
                clicked = ImGui::Button(cmd.m_Name.c_str(), ImVec2(button_size, button_size));

            if (disabled && !commandsLocked) ImGui::EndDisabled();

            if (clicked && !disabled && m_OnCommandClicked)
                m_OnCommandClicked(cmd);

            if (ImGui::IsItemHovered())
            {
                if (hasCost)
                    ImGui::SetTooltip("%s\nGold %d  Wood %d  Food %d", cmd.m_Tooltip.c_str(), cost.m_Gold, cost.m_Wood, cost.m_Food);
                else
                    ImGui::SetTooltip("%s", cmd.m_Tooltip.c_str());
            }

            col++;
            if (col % 3 != 0) ImGui::SameLine(0, button_spacing);
        }

        if (commandsLocked) ImGui::EndDisabled();
        ImGui::EndGroup();
        ImGui::EndChild();
    }

    void KLS_AOE_GameHud::DrawUnitPortrait(const KLS_UnitDef* def, int count, bool isSelected, float healthFrac)
    {
        if (!def) return;

        ImGui::BeginGroup();

        if (isSelected)
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.4f, 0.8f, 1.0f));

        ImGui::Button(def->m_Name.c_str(), ImVec2(64, 64));

        if (isSelected)
            ImGui::PopStyleColor();

        ImGui::Text("%s", def->m_Name.c_str());
        ImGui::ProgressBar(healthFrac, ImVec2(64, 12));

        if (count > 1)
        {
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 70.0f);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 40.0f);
            ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "x%d", count);
        }

        ImGui::EndGroup();
    }
}