#pragma once

#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include "KLS_Level_Game_Types.h"

#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_GameDatabase.h"

#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
namespace KLS
{
    namespace core
    {
        class Level_Game : public KLS_Level
        {
        public:
            static constexpr KLS::core::KLS_ViewId k_GameViewId = 1;

            std::unordered_map<KLS::core::KLS_AssetId, ImTextureID> m_IconImGuiTokens;

            // Level_Game.cpp
            Level_Game();
            ~Level_Game() override;
            bool create(KLS_Application* app, int id, std::string name) override;
            void load() override;
            void unload() override;
            bool preFrame(const KLS_SystemUpdateContext& context, std::string& error) override;
            bool cleanup() override;

            // Level_Game_Events.cpp
            bool onEvent(const KLS_Event& event) override;
            bool onLMousePressed(const KLS_Event& e) override;
            bool onLMouseReleased(const KLS_Event& e) override;
            bool onMMousePressed(const KLS_Event& e) override;
            bool onMouseMoved(const KLS_Event& e) override;
            bool onKeyDown(const KLS_Event& e) override;
            bool onKeyUp(const KLS_Event& e) override;
            bool onMouseWheel(const KLS_Event& e) override;

            // Level_Game_Events.cpp (extracted helpers)
            bool HandleBuildingPlacementClick();
            bool HandleSingleClickSelect(KLS_ECSWorld* world, const KLSC_Transform& camTransform, const KLSC_Camera& camComp, const glm::vec4& viewportRect, const glm::vec2& mousePos);
            bool HandleBoxSelection(KLS_ECSWorld* world, const KLSC_Transform& camTransform, const KLSC_Camera& camComp, const glm::vec4& viewportRect);
            bool HandleResourceClick(KLS::KLS_WorldPos hitPos);

            // Level_Game_Creation.cpp
            bool createCamera();
            bool spawnUnit(const std::string& typeName);
            KLS::core::KLS_Entity spawnUnitAt(const std::string& typeName, float x, float z);
            void spawnResourceNode(const std::string& typeName, float x, float z);
            bool placeBuilding(const std::string& typeName, float x, float z);

            void spawnTerrainVisuals();
            float GetTerrainHeight(float x, float z) const;

            // Level_Game_GUI.cpp
            void ImGuiPreFrame(const double& elapsedtime) override;
            void DrawCommandPanel();
            void DrawUnitPortrait(const KLS::core::KLS_UnitDef* def, int count, bool isSelected);
            void OnCommandButtonClicked(const KLS::core::KLS_CommandDef& cmd);

            // Extracted GUI helpers
            void DrawResourceBar();
            void DrawSelectionPanel();
            void DrawCommandGrid(const KLS::core::KLS_UnitDef* primaryDef);
            void DrawDebugEntityBounds();
            void DrawGhostOverlay();
            void DrawRallyOverlay();
            void DrawOccupancyDebugOverlay();

            struct OccupancyDebugCell { int32_t m_x; int32_t m_z; bool m_occupied; bool m_walkable; };
            int32_t m_OccDebugTargetCellX = INT32_MIN;
            int32_t m_OccDebugTargetCellZ = INT32_MIN;
            std::vector<OccupancyDebugCell> m_OccDebugCells;

            // Build-placement overlay (shown while m_IsPlacingBuilding). Same ±20-cell grid as
            // the occupancy debug overlay, but colored by whether the building being placed
            // fits at each cell. Cached per (building def, target cell).
            static constexpr int32_t k_OverlayHalfExtent = 20;   // ±cells around the camera target (40 breaks the imgui rendering count!)
            struct BuildPlacementCell { int32_t m_x; int32_t m_z; uint8_t m_state; };
            // m_state: 0 = placeable, 1 = occupied, 2 = slope/terrain
            int32_t m_BuildOverlayBuildingDef = 0;
            int32_t m_BuildOverlayCellX = INT32_MIN;
            int32_t m_BuildOverlayCellZ = INT32_MIN;
            std::vector<BuildPlacementCell> m_BuildOverlayCells;

            // Cell the cursor is currently over, for the always-visible white outline.
            // While placing this is the ghost's snapped cell; otherwise it comes from a
            // ScreenToTerrain hit floored to a whole meter.
            bool m_HasHoveredCell = false;
            int32_t m_HoveredCellX = 0;
            int32_t m_HoveredCellZ = 0;

            void DrawBuildPlacementOverlay();
            void DrawHoveredCellOutline();
            void DrawSelectionRectangle();
            void InvalidateBuildPlacementOverlay()
            {
                m_BuildOverlayCellX = INT32_MIN;
                m_BuildOverlayCellZ = INT32_MIN;
                m_BuildOverlayBuildingDef = 0;
                m_HasHoveredCell = false;
            }
            void InvalidateOccupancyOverlay()
            {
                m_OccDebugTargetCellX = INT32_MIN;
                m_OccDebugTargetCellZ = INT32_MIN;
            }

            // Shared camera VP matrix + viewport size for overlay drawing.
            bool BuildOverlayProjection(glm::mat4& out_vp, ImVec2& out_viewport_size) const;


            std::unordered_map<std::string, KLS::core::KLS_AssetId> m_MeshAssetCache;
            KLS::core::KLS_AssetId GetMeshAsset(const std::string& meshPath);

            void preloadAssets();
        private:
            KLS::core::KLS_AssetId m_SoldierMeshAsset;
            KLS::core::KLS_AssetId m_SoldierMaterialAsset;
            KLS::core::KLS_AssetId m_BuildingMeshAsset;

            // gui button images
            KLS::core::KLS_AssetId m_GUI_Asset_Move;

            KLS::KLS_TerrainManager* m_TerrainMgr = nullptr;
            KLS::KLS_ModificationManager* m_ModMgr = nullptr;
            KLS::KLS_NavigationManager* m_NavMgr = nullptr;
            KLS::KLS_OccupancyManager* m_OccupancyMgr = nullptr;
            KLS::core::KLS_CommandSystem* m_CmdSys = nullptr;
            KLS::core::KLS_GameDatabase* m_Db = nullptr;
            KLS::core::KLS_PlayerResources m_PlayerResources;

            std::vector<KLS::core::KLS_Entity> m_SelectedUnits;
            KLS::core::KLS_Entity m_CameraEntity = {};

            // Entities we own and must destroy in unload()
            std::vector<KLS::core::KLS_Entity> m_OwnedEntities;

            uint32_t m_NextEntityId = 1;
            float m_TimeAccumulator = 0.0f;

            // Box Selection State
            bool m_IsDraggingBox = false;
            glm::vec2 m_DragStart = { 0.0f, 0.0f };
            glm::vec2 m_DragCurrent = { 0.0f, 0.0f };

            // Building Placement State
            bool m_IsPlacingBuilding = false;
            uint32_t m_BuildingToPlace = 0;
            KLS::core::KLS_Entity m_GhostEntity = {};
            float m_GhostValid = 0.0f;

            std::unordered_map<KLS::KLS_TerrainTileCoord, KLS::core::KLS_Entity> m_TerrainVisualEntities;

            // Rebuild the visual mesh for a terrain tile (used after ModifyElevation).
            void RefreshTerrainVisual(const KLS::KLS_TerrainTileCoord& coord);
            KLS::core::KLS_Entity TrackEntity(KLS::core::KLS_Entity e);
        };
    }
}