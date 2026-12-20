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

            // Half-extent, in 1 m cells, of the debug overlays around the RTS camera target.
            // Kept modest on purpose: the occupancy/placement overlays push two quads per
            // cell (fill + outline) onto the foreground draw list; raising this well above
            // 20 (e.g. 40) overflows ImGui's draw-list capacity and subsequent prims stop
            // rendering.
            static constexpr int32_t k_OverlayHalfExtent = 20;

            // ---------------------------------------------------------------------
            // Lifecycle
            // ---------------------------------------------------------------------
            Level_Game();
            ~Level_Game() override;

            bool create(KLS_Application* app, int id, std::string name) override;
            void load() override;
            void unload() override;
            bool preFrame(const KLS_SystemUpdateContext& context, std::string& error) override;
            bool cleanup() override;

            // ---------------------------------------------------------------------
            // Events
            // ---------------------------------------------------------------------
            bool onEvent(const KLS_Event& event) override;
            bool onLMousePressed(const KLS_Event& e) override;
            bool onLMouseReleased(const KLS_Event& e) override;
            bool onMMousePressed(const KLS_Event& e) override;
            bool onMouseMoved(const KLS_Event& e) override;
            bool onKeyDown(const KLS_Event& e) override;
            bool onKeyUp(const KLS_Event& e) override;
            bool onMouseWheel(const KLS_Event& e) override;

            bool HandleBuildingPlacementClick();
            bool HandleSingleClickSelect(
                KLS_ECSWorld* world,
                const KLSC_Transform& camTransform,
                const KLSC_Camera& camComp,
                const glm::vec4& viewportRect,
                const glm::vec2& mousePos);
            bool HandleBoxSelection(
                KLS_ECSWorld* world,
                const KLSC_Transform& camTransform,
                const KLSC_Camera& camComp,
                const glm::vec4& viewportRect);
            bool HandleResourceClick(KLS::KLS_WorldPos hitPos);

            // ---------------------------------------------------------------------
            // Creation and gameplay
            // ---------------------------------------------------------------------
            bool createCamera();
            bool spawnUnit(const std::string& typeName);
            KLS::core::KLS_Entity spawnUnitAt(const std::string& typeName, float x, float z);
            void spawnResourceNode(const std::string& typeName, float x, float z);
            bool placeBuilding(const std::string& typeName, float x, float z);

            void spawnTerrainVisuals();
            float GetTerrainHeight(float x, float z) const;

            // ---------------------------------------------------------------------
            // GUI
            // ---------------------------------------------------------------------
            void ImGuiPreFrame(const double& elapsedtime) override;
            void DrawCommandPanel();
            void DrawUnitPortrait(const KLS::core::KLS_UnitDef* def, int count, bool isSelected);
            void OnCommandButtonClicked(const KLS::core::KLS_CommandDef& cmd);

            void DrawResourceBar();
            void DrawSelectionPanel();
            void DrawCommandGrid(const KLS::core::KLS_UnitDef* primaryDef);
            void DrawDebugEntityBounds();

			bool m_RenderDebugInfo = false;

            void DrawGhostOverlay();
            void DrawRallyOverlay();
            void DrawOccupancyDebugOverlay();
            void DrawHoveredCellOutline();
            void DrawSelectionRectangle();
            bool BuildOverlayProjection(glm::mat4& out_vp, ImVec2& out_viewport_size) const;

            // Shared placement/steepness test used by the ghost and the placement overlay
            // so they can never disagree. True if any footprint corner has no terrain or
            // the height spread across the footprint exceeds 1 m.
            bool FootprintTooSteep(const KLS::KLS_AABB& bounds) const;

            // ---------------------------------------------------------------------
            // Asset access
            // ---------------------------------------------------------------------
            KLS::core::KLS_AssetId GetMeshAsset(const std::string& meshPath);
            void preloadAssets();

        private:
            // ---------------------------------------------------------------------
            // State groups
            // ---------------------------------------------------------------------
            struct AssetState
            {
                KLS::core::KLS_AssetId m_SoldierMesh;
                KLS::core::KLS_AssetId m_SoldierMaterial;
                KLS::core::KLS_AssetId m_BuildingMesh;
                KLS::core::KLS_AssetId m_GuiMove;
                std::unordered_map<std::string, KLS::core::KLS_AssetId> m_MeshCache;
            };

            struct GuiResourceState
            {
                std::unordered_map<KLS::core::KLS_AssetId, ImTextureID> m_IconTextureTokens;
            };

            struct InputState
            {
                bool m_IsDraggingBox = false;
                glm::vec2 m_DragStart = { 0.0f, 0.0f };
                glm::vec2 m_DragCurrent = { 0.0f, 0.0f };

                bool m_HasHoveredCell = false;
                int32_t m_HoveredCellX = 0;
                int32_t m_HoveredCellZ = 0;
            };

            struct BuildingPlacementState
            {
                bool m_IsActive = false;
                uint32_t m_BuildingDefId = 0;
                KLS::core::KLS_Entity m_GhostEntity = {};
                float m_GhostValidity = 0.0f;
            };

            AssetState m_Assets;
            GuiResourceState m_GuiResources;
            InputState m_Input;
            BuildingPlacementState m_BuildingPlacement;

            // ---------------------------------------------------------------------
            // Core gameplay state
            // ---------------------------------------------------------------------
            KLS::KLS_TerrainManager* m_TerrainMgr = nullptr;
            KLS::KLS_ModificationManager* m_ModMgr = nullptr;
            KLS::KLS_NavigationManager* m_NavMgr = nullptr;
            KLS::KLS_OccupancyManager* m_OccupancyMgr = nullptr;
            KLS::core::KLS_CommandSystem* m_CmdSys = nullptr;
            KLS::core::KLS_GameDatabase* m_Db = nullptr;

            KLS::core::KLS_PlayerResources m_PlayerResources;
            std::vector<KLS::core::KLS_Entity> m_SelectedUnits;
            KLS::core::KLS_Entity m_CameraEntity = {};
            std::vector<KLS::core::KLS_Entity> m_OwnedEntities;

            uint32_t m_NextEntityId = 1;
            float m_TimeAccumulator = 0.0f;

            std::unordered_map<KLS::KLS_TerrainTileCoord, KLS::core::KLS_Entity> m_TerrainVisualEntities;

            // ---------------------------------------------------------------------
            // Internal helpers
            // ---------------------------------------------------------------------
            void RefreshTerrainVisual(const KLS::KLS_TerrainTileCoord& coord);
            KLS::core::KLS_Entity TrackEntity(KLS::core::KLS_Entity e);
        };
    }
}