#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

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
        KLS::core::KLS_AssetId m_BuildingMesh;
        KLS::core::KLS_AssetId m_GuiMove;
        std::unordered_map<std::string, KLS::core::KLS_AssetId> m_MeshCache;
    };

    struct KLS_AOE_GuiResourceState
    {
        std::unordered_map<KLS::core::KLS_AssetId, ImTextureID> m_IconTextureTokens;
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
    };

    struct KLS_AOE_BuildingPlacementState
    {
        bool m_IsActive = false;
        uint32_t m_BuildingDefId = 0;
        KLS::core::KLS_Entity m_GhostEntity = {};
        float m_GhostValidity = 0.0f;
    };
}