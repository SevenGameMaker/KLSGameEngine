#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

#include "KLS_AOE_GameState.h"
#include "KLS_AOE_GameDatabase.h"

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

namespace KLS::core
{
    // Debug visualization layer for the AOE game: occupancy / placement grid,
    // hovered-cell outline, ghost outline, rally line, entity bounds, selection
    // rectangle. Each overlay is its own method with its own visibility flag so it
    // can be toggled independently (checkbox in DrawToggleWindow or via the flag).
    class KLS_AOE_GameDebugOverlay
    {
    public:
        KLS_AOE_GameDebugOverlay(KLS_ECSWorld* world,
            KLS_TerrainManager* terrain,
            KLS_NavigationManager* nav,
            KLS_OccupancyManager* occupancy,
            KLS_GameDatabase* db,
            KLS_Entity cameraEntity,
            const KLS_AOE_InputState* input,
            const KLS_AOE_BuildingPlacementState* placement,
            const std::vector<KLS_Entity>* selectedUnits,
            const KLS_AOE_PatrolPlacementState* patrolPlacement);

        // Draw every enabled overlay (call once per frame from ImGuiPreFrame).
        void Draw();

        // ImGui window with a checkbox per overlay.
        void DrawToggleWindow();

        // Visibility flags — one per overlay.
        bool m_ShowAll = false;
        bool m_HideAll = false;
        bool m_ShowEntityBounds = false;
        bool m_ShowGhost = true;
        bool m_ShowRally = true;
        bool m_ShowOccupancyGrid = true;
        bool m_ShowHoveredCell = true;
        bool m_ShowSelectionRect = true;
        bool m_ShowPatrolRoute = true;

    private:
        void showAll() { m_HideAll = false; m_ShowAll = true; m_ShowEntityBounds = true; m_ShowGhost = true; m_ShowRally = true; m_ShowOccupancyGrid = true; m_ShowHoveredCell = true; m_ShowSelectionRect = true; m_ShowPatrolRoute = true; }
        void hideAll() { m_ShowAll = false; m_HideAll = true; m_ShowEntityBounds = false; m_ShowGhost = false; m_ShowRally = false; m_ShowOccupancyGrid = false; m_ShowHoveredCell = false; m_ShowSelectionRect = false; m_ShowPatrolRoute = false; }
        void DrawEntityBounds();
        void DrawGhost();
        void DrawRally();
        void DrawOccupancyGrid();
        void DrawHoveredCell();
        void DrawSelectionRect();
        void DrawPatrolRoute();
        void DrawPatrolPlacementPreview();
        void DrawCommandPings();

        // Shared camera view-projection for the overlays. Returns false if the
        // camera transform/component is unavailable.
        bool BuildProjection(glm::mat4& out_vp, ImVec2& out_viewport_size) const;
        
        // Sample the terrain height (metres) at a world XZ position.
        float SampleTerrainHeight(float x, float z) const;

        // Cell cache for the occupancy grid (rebuilds only when the target cell
        // changes — keeps the per-frame cost bounded; the grid draws every frame).
        struct OccupancyCell { int32_t m_x; int32_t m_z; bool m_occupied; bool m_walkable; };
        int32_t m_OccTargetCellX = INT32_MIN;
        int32_t m_OccTargetCellZ = INT32_MIN;
        std::vector<OccupancyCell> m_OccCells;

        KLS_ECSWorld* m_World = nullptr;
        KLS_TerrainManager* m_TerrainMgr = nullptr;
        KLS_NavigationManager* m_NavMgr = nullptr;
        KLS_OccupancyManager* m_OccupancyMgr = nullptr;
        KLS_GameDatabase* m_Db = nullptr;
        KLS_Entity m_CameraEntity = {};

        const KLS_AOE_InputState* m_Input = nullptr;
        const KLS_AOE_BuildingPlacementState* m_Placement = nullptr;
        const std::vector<KLS_Entity>* m_SelectedUnits = nullptr;
        const KLS_AOE_PatrolPlacementState* m_PatrolPlacement = nullptr;
    };
}