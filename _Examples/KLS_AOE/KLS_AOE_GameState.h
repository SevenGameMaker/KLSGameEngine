#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace KLS::core
{
    // ---------------------------------------------------------------------
    // Game state shared between Level_Game, KLS_AOE_GameHud and
    // KLS_AOE_GameDebugOverlay. Plain data — ownership lives on Level_Game.
    // ---------------------------------------------------------------------
   
    struct KLS_AOE_AssetState
    {
        KLS::core::KLS_AssetId m_SoldierMesh;
        KLS::core::KLS_AssetId m_SoldierMaterial;
        KLS::core::KLS_AssetId m_EnemySoldierMesh;
        KLS::core::KLS_AssetId m_EnemySoldierMaterial;
        KLS::core::KLS_AssetId m_BuildingMesh;
        KLS::core::KLS_AssetId m_TreeMesh1;
        KLS::core::KLS_AssetId m_TreeMesh2;
        KLS::core::KLS_AssetId m_TreeMesh3;
        KLS::core::KLS_AssetId m_TreeMesh4;
        KLS::core::KLS_AssetId m_TreeMesh5;
        KLS::core::KLS_AssetId m_TreeMesh6;
        KLS::core::KLS_AssetId m_TreeMesh7;
        KLS::core::KLS_AssetId m_TreeMesh8;
        KLS::core::KLS_AssetId m_GuiMove;
        std::unordered_map<std::string, KLS::core::KLS_AssetId> m_MeshCache;
    };
   
    struct KLS_AOE_GuiResourceState
    {
        std::unordered_map<KLS::core::KLS_AssetId, ImTextureID> m_IconTextureTokens;
    };

    enum class KLS_AOE_PlayerKind : uint8_t
    {
        Human,
        AI,
        Network,   // remote player over a connection — same record, different controller
    };

    struct KLS_PlayerResources
    {
        int32_t m_Gold = 0;
        int32_t m_Wood = 0;
        int32_t m_Food = 0;
    };

    struct KLS_AOE_PlayerState
    {
        uint8_t m_PlayerId = 0;
        KLS_AOE_PlayerKind m_Kind = KLS_AOE_PlayerKind::Human;
        KLS::core::KLS_PlayerResources m_Resources;   // gold / wood / food
    };

    // Short-lived "command ping" — a ring on the terrain at a click position, expands + fades.
    struct KLS_AOE_CommandPing
    {
        KLS::KLS_WorldPos m_Pos = {};
        float m_Age = 0.0f;
        float m_Duration = 0.5f;
        ImU32 m_Color = IM_COL32(0, 255, 0, 255);
    };

    struct KLS_AOE_InputState
    {
        bool m_IsDraggingBox = false;
        glm::vec2 m_DragStart = { 0.0f, 0.0f };
        glm::vec2 m_DragCurrent = { 0.0f, 0.0f };

        bool m_IsDraggingView = false;
        glm::vec2 m_ViewDragCurrent = { 0.0f, 0.0f };

        bool m_HasHoveredCell = false;
        int32_t m_HoveredCellX = 0;
        int32_t m_HoveredCellZ = 0;

        std::vector<KLS_AOE_CommandPing> m_CommandPings;
    };

    struct KLS_AOE_BuildingPlacementState
    {
        bool m_IsActive = false;
        uint32_t m_BuildingDefId = 0;
        KLS::core::KLS_Entity m_GhostEntity = {};
        KLS::KLS_WorldPos m_GhostPosition = {};
        bool m_HasGhostPosition = false;
        float m_GhostValidity = 0.0f;
    };

    struct KLS_AOE_PatrolPlacementState
    {
        bool m_IsActive = false;
        bool m_HasA = false;
        KLS::KLS_WorldPos m_A = {};
        KLS::KLS_WorldPos m_PreviewPos = {};   // cursor's terrain hit while placing (for the A→cursor line)
        bool m_HasPreview = false;
    };

    struct KLS_AOE_AttackPlacementState
    {
        bool m_IsActive = false;
    };

}
