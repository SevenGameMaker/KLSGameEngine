#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h>
#include "KLS_AOE_ECS.h"
#include "KLS_AOE_GameDatabase.h"
#include "KLS_AOE_GameState.h"
#include "KLS_AOE_PlayerManager.h"
#include <functional>
#include <variant>
#include <vector>

namespace KLS::core
{
    // ---------------------------------------------------------------------
    // Issued command payloads. One struct per command type.
    // ---------------------------------------------------------------------

    struct KLS_CmdMove
    {
        std::vector<KLS_Entity> m_Entities;
        KLS::KLS_WorldPos m_TargetPos;
        bool m_Append = false;
    };

    struct KLS_CmdStop
    {
        std::vector<KLS_Entity> m_Entities;
    };

    struct KLS_CmdGather
    {
        std::vector<KLS_Entity> m_Entities;
        KLS_Entity m_TargetResourceEntity = {};
        bool m_Append = false;
    };

    struct KLS_CmdTrain
    {
        std::vector<KLS_Entity> m_Entities;
        uint32_t m_TrainUnitDefId = 0;
    };

    struct KLS_CmdBuild
    {
        std::vector<KLS_Entity> m_Entities;
        KLS_Entity m_TargetBuildingEntity = {};
        bool m_Append = false;
    };

    struct KLS_CmdPatrol
    {
        std::vector<KLS_Entity> m_Entities;
        KLS::KLS_WorldPos m_PointA;
        KLS::KLS_WorldPos m_PointB;
        bool m_Append = false;
    };

    using KLS_CommandPayload = std::variant<
        KLS_CmdMove,
        KLS_CmdStop,
        KLS_CmdGather,
        KLS_CmdTrain,
        KLS_CmdBuild,
        KLS_CmdPatrol>;

    struct KLS_Command
    {
        KLS_CommandPayload m_Payload;
    };

    class KLS_CommandSystem
    {
    public:
        KLS_CommandSystem();
        ~KLS_CommandSystem();

        void Initialize(
            KLS_ECSWorld* world,
            KLS::KLS_NavigationManager* nav_mgr,
            KLS::KLS_TerrainManager* terrain_mgr,
            KLS_GameDatabase* db,
            KLS_AOE_PlayerManager* players,
            std::function<KLS_Entity(const std::string&, float, float, uint8_t)> spawnUnitCallback);

        void SetOccupancyManager(KLS::KLS_OccupancyManager* occ) { m_OccupancyMgr = occ; }

        void QueueMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target_pos, bool append = false);
        void QueueGatherCommand(const std::vector<KLS_Entity>& entities, KLS_Entity resource_entity, bool append = false);
        void QueueStopCommand(const std::vector<KLS_Entity>& entities);
        void QueueTrainCommand(const std::vector<KLS_Entity>& entities, uint32_t unitDefId);
        void QueueBuildCommand(const std::vector<KLS_Entity>& entities, KLS_Entity building_entity, bool append = false);
        void QueuePatrolCommand(const std::vector<KLS_Entity>& entities,
            const KLS::KLS_WorldPos& point_a,
            const KLS::KLS_WorldPos& point_b,
            bool append = false);

        void Tick(float delta_time);

        static constexpr float k_SiteScaleFraction = 0.2f;
        static constexpr float k_ConstructStartFraction = 0.2f;

        static void WriteBuildingVisualScale(KLSC_Building& b, KLSC_Transform& t, const KLS_BuildingDef& bdef);

    private:
        KLS_ECSWorld* m_World = nullptr;
        KLS::KLS_NavigationManager* m_NavMgr = nullptr;
        KLS::KLS_TerrainManager* m_TerrainMgr = nullptr;
        KLS::KLS_OccupancyManager* m_OccupancyMgr = nullptr;
        KLS_GameDatabase* m_Db = nullptr;
        KLS_AOE_PlayerManager* m_Players = nullptr;
        std::function<KLS_Entity(const std::string&, float, float, uint8_t)> m_SpawnUnitCallback;

        std::vector<KLS_Command> m_CommandQueue;

        void ProcessCommands();

        void HandleCommand(const KLS_CmdMove& cmd);
        void HandleCommand(const KLS_CmdStop& cmd);
        void HandleCommand(const KLS_CmdGather& cmd);
        void HandleCommand(const KLS_CmdTrain& cmd);
        void HandleCommand(const KLS_CmdBuild& cmd);
        void HandleCommand(const KLS_CmdPatrol& cmd);

        void UpdateMovement(float delta_time);
        void UpdateGathering(float delta_time);
        void UpdateProduction(float delta_time);
        void UpdateBuilding(float delta_time);

        float SampleTerrainHeight(float x, float z) const;
        bool IsSpawnCellBlocked(const KLS::KLS_AABB& box, KLS_Entity ignore_entity) const;

        bool StartGoingToResource(KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
            const KLSC_Transform& transform, KLS_Entity resourceEntity);

        void AdvanceCommandQueues();

        void StartOrder(KLS_Entity entity, KLS_UnitOrder& order);

        bool StartMove(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
            const KLS::KLS_WorldPos& destination);
        bool StartBuildOrder(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
            KLS_Entity buildingEntity);
        bool StartPatrol(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
            const KLS::KLS_WorldPos& point_a, const KLS::KLS_WorldPos& point_b);
    };
}