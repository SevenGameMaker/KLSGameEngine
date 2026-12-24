#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include "KLS_AOE_GameState.h"
#include "KLS_AOE_GameDatabase.h"
#include "KLS_AOE_PlayerManager.h"

#include <functional>
#include <vector>

namespace KLS::core
{
    class KLS_AOE_GameHud
    {
    public:
        using CommandClickedFn = std::function<void(const KLS_CommandDef&)>;

        KLS_AOE_GameHud(KLS_ECSWorld* world,
            KLS_GameDatabase* db,
            const std::vector<KLS_Entity>* selectedUnits,
            KLS_AOE_PlayerManager* players,
            uint8_t localPlayerId,
            KLS::core::KLS_AssetManager* assetMgr,
            KLS::core::KLS_DerivedAssetManager* derived,
            KLS::core::KLS_ImGui* imgui,
            KLS_AOE_GuiResourceState* guiResources,
            CommandClickedFn onCommandClicked);

        void Draw();

    private:
        void DrawResourceBar();
        void DrawSelectionPanel();
        void DrawCommandGrid(const KLS_UnitDef* primaryDef);
        void DrawUnitPortrait(const KLS_UnitDef* def, int count, bool isSelected, float healthFrac);

        // Cost of a command's target (unit for Train, building for Build); false if none / free.
        bool ResolveCommandCost(const KLS_CommandDef& cmd, KLS_CostDef& outCost) const;

        // Owner id of the primary selected entity (fallback localPlayerId).
        uint8_t PrimaryOwnerId() const;

        KLS_ECSWorld* m_World = nullptr;
        KLS_GameDatabase* m_Db = nullptr;
        const std::vector<KLS_Entity>* m_SelectedUnits = nullptr;
        KLS_AOE_PlayerManager* m_Players = nullptr;
        uint8_t m_LocalPlayerId = 0;
        KLS::core::KLS_AssetManager* m_AssetMgr = nullptr;
        KLS::core::KLS_DerivedAssetManager* m_Derived = nullptr;
        KLS::core::KLS_ImGui* m_ImGui = nullptr;
        KLS_AOE_GuiResourceState* m_GuiResources = nullptr;
        CommandClickedFn m_OnCommandClicked;
    };
}