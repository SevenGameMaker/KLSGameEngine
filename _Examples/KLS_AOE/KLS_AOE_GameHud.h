#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include "KLS_AOE_GameState.h"
#include "KLS_AOE_GameDatabase.h"
#include "KLS_AOE_CommandSystem.h"

#include <functional>
#include <vector>

namespace KLS::core
{
    // Player-facing HUD: resource bar, selection panel (unit portraits), command
    // grid. Purely presentational — it draws state and reports button clicks via
    // the callback; the level decides what a click does.
    class KLS_AOE_GameHud
    {
    public:
        using CommandClickedFn = std::function<void(const KLS_CommandDef&)>;

        KLS_AOE_GameHud(KLS_ECSWorld* world,
            KLS_GameDatabase* db,
            const std::vector<KLS_Entity>* selectedUnits,
            KLS_PlayerResources* resources,
            KLS::core::KLS_AssetManager* assetMgr,
            KLS::core::KLS_DerivedAssetManager* derived,
            KLS::core::KLS_ImGui* imgui,
            KLS_AOE_GuiResourceState* guiResources,
            CommandClickedFn onCommandClicked);

        // Draw the command panel (only visible when something is selected).
        void Draw();

    private:
        void DrawResourceBar();
        void DrawSelectionPanel();
        void DrawCommandGrid(const KLS_UnitDef* primaryDef);
        void DrawUnitPortrait(const KLS_UnitDef* def, int count, bool isSelected);

        KLS_ECSWorld* m_World = nullptr;
        KLS_GameDatabase* m_Db = nullptr;
        const std::vector<KLS_Entity>* m_SelectedUnits = nullptr;
        KLS_PlayerResources* m_Resources = nullptr;
        KLS::core::KLS_AssetManager* m_AssetMgr = nullptr;
        KLS::core::KLS_DerivedAssetManager* m_Derived = nullptr;
        KLS::core::KLS_ImGui* m_ImGui = nullptr;
        KLS_AOE_GuiResourceState* m_GuiResources = nullptr;
        CommandClickedFn m_OnCommandClicked;
    };
}