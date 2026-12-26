#pragma once

#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include "KLS_Level_Game_Types.h"

#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_PlacementQuery.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>

#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_CommandDispatchSystem.h"
#include "KLS_AOE_CommandPingSystem.h"
#include "KLS_AOE_SimulationSystems.h"
#include "KLS_AOE_GameDatabase.h"
#include "KLS_AOE_GameState.h"
#include "KLS_AOE_PlayerManager.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

namespace KLS
{
    namespace core
    {
        class KLS_AOE_GameHud;
        class KLS_AOE_GameDebugOverlay;

        class Level_Game : public KLS_Level
        {
        public:
            static constexpr KLS::core::KLS_ViewId k_GameViewId = 1;

            // ---------------------------------------------------------------------
            // Lifecycle
            // ---------------------------------------------------------------------
            Level_Game();
            ~Level_Game() override;

            bool create(KLS_Application* app, int id, std::string name) override;
            bool registerSystems(KLS_SystemRegistrar& registrar, std::string& error) override;
            void load() override;
            void unload() override;
            bool cleanup() override;

            // ---------------------------------------------------------------------
            // Events
            // ---------------------------------------------------------------------
            bool onEvent(const KLS_Event& event) override;
            bool onLMousePressed(const KLS_Event& e) override;
            bool onLMouseReleased(const KLS_Event& e) override;
            bool onRMousePressed(const KLS_Event& e) override;
            bool onRMouseReleased(const KLS_Event& e) override;
            bool onMMousePressed(const KLS_Event& e) override;
            bool onMMouseReleased(const KLS_Event& e) override;
            bool onMouseMoved(const KLS_Event& e) override;
            bool onKeyDown(const KLS_Event& e) override;
            bool onKeyUp(const KLS_Event& e) override;
            bool onMouseWheel(const KLS_Event& e) override;

            bool HandleBuildingPlacementClick();
            bool HandlePatrolPlacementClick();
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
            bool HandleResourceClick(KLS::KLS_WorldPos hitPos, bool append = false);
            bool HandleBuildingClick(KLS::KLS_WorldPos hitPos, bool append = false);
            bool HandleAttackClick(KLS::KLS_WorldPos hitPos, bool append = false);
            bool HandleAttackMoveClick(KLS::KLS_WorldPos hitPos, bool append = false);

            // ---------------------------------------------------------------------
            // Creation and gameplay
            // ---------------------------------------------------------------------
            bool createCamera();
            bool spawnUnit(const std::string& typeName);
            KLS::core::KLS_Entity spawnUnitAt(const std::string& typeName, float x, float z, uint8_t ownerId);
            void spawnResourceNode(const std::string& typeName, float x, float z);
            KLS::core::KLS_Entity placeBuilding(const std::string& typeName,
                const KLS::KLS_WorldPos& buildPos, uint8_t ownerId);

            void spawnTerrainVisuals();
            float GetTerrainHeight(float x, float z) const;

            void setupDefaultMap();
            void spawnDefaultUnits();
            void spawnDefaultTrees();
            void spawnDefaultGoldVeins();

            // ---------------------------------------------------------------------
            // GUI
            // ---------------------------------------------------------------------
            void ImGuiPreFrame(const double& elapsedtime) override;
            void OnCommandButtonClicked(const KLS::core::KLS_CommandDef& cmd);

            // ---------------------------------------------------------------------
            // Asset access
            // ---------------------------------------------------------------------
            KLS::core::KLS_AssetId GetMeshAsset(const std::string& meshPath);
            void preloadAssets();

            KLS::KLS_PlacementQuery MakePlacementQuery() const
            {
                return KLS::KLS_PlacementQuery(m_TerrainMgr, m_OccupancyMgr);
            }

            void SpawnCommandPing(const KLS::KLS_WorldPos& pos, ImU32 color);

        private:
            // ---------------------------------------------------------------------
            // State
            // ---------------------------------------------------------------------
            KLS_AOE_AssetState m_Assets;
            KLS_AOE_GuiResourceState m_GuiResources;
            KLS_AOE_InputState m_Input;
            KLS_AOE_BuildingPlacementState m_BuildingPlacement;
            KLS_AOE_PatrolPlacementState m_PatrolPlacement;

            KLS::KLS_TerrainManager* m_TerrainMgr = nullptr;
            KLS::KLS_ModificationManager* m_ModMgr = nullptr;
            KLS::KLS_NavigationManager* m_NavMgr = nullptr;
            KLS::KLS_OccupancyManager* m_OccupancyMgr = nullptr;
            KLS::core::KLS_CommandSystem* m_CmdSys = nullptr;
            friend class ::KLS::KLS_AOE_CommandPingSystem;
            KLS::core::KLS_GameDatabase* m_Db = nullptr;

            KLS_AOE_PlayerManager m_Players;
            uint8_t m_LocalPlayerId = 0;
            bool m_AttackTargeting = false;
            bool m_AttackMoveTargeting = false;

            std::vector<KLS::core::KLS_Entity> m_SelectedUnits;
            KLS::core::KLS_Entity m_CameraEntity = {};
            std::vector<KLS::core::KLS_Entity> m_OwnedEntities;

            uint32_t m_NextEntityId = 1;

            std::unordered_map<KLS::KLS_TerrainTileCoord, KLS::core::KLS_Entity> m_TerrainVisualEntities;

            std::unique_ptr<KLS_AOE_GameHud> m_Hud;
            std::unique_ptr<KLS_AOE_GameDebugOverlay> m_DebugOverlay;

            // ---------------------------------------------------------------------
            // Internal helpers
            // ---------------------------------------------------------------------
            void RefreshTerrainVisual(const KLS::KLS_TerrainTileCoord& coord);
            KLS::core::KLS_Entity TrackEntity(KLS::core::KLS_Entity e);
        };
    }
}
