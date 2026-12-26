#pragma once
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include "KLS_AOE_ECS.h"
#include "KLS_AOE_GameDatabase.h"
#include "KLS_AOE_GameState.h"
#include "KLS_AOE_PlayerManager.h"
#include <functional>
#include <variant>
#include <vector>
namespace KLS::core
{
    struct KLS_CmdMove { std::vector<KLS_Entity> m_Entities; KLS::KLS_WorldPos m_TargetPos; bool m_Append = false; };
    struct KLS_CmdStop { std::vector<KLS_Entity> m_Entities; };
    struct KLS_CmdGather { std::vector<KLS_Entity> m_Entities; KLS_Entity m_TargetResourceEntity = {}; bool m_Append = false; };
    struct KLS_CmdTrain { std::vector<KLS_Entity> m_Entities; uint32_t m_TrainUnitDefId = 0; };
    struct KLS_CmdBuild { std::vector<KLS_Entity> m_Entities; KLS_Entity m_TargetBuildingEntity = {}; bool m_Append = false; };
    struct KLS_CmdPatrol { std::vector<KLS_Entity> m_Entities; KLS::KLS_WorldPos m_PointA; KLS::KLS_WorldPos m_PointB; bool m_Append = false; };
    struct KLS_CmdAttack { std::vector<KLS_Entity> m_Entities; KLS_Entity m_TargetEntity = {}; bool m_Append = false; };
    struct KLS_CmdAttackMove { std::vector<KLS_Entity> m_Entities; KLS::KLS_WorldPos m_TargetPos; bool m_Append = false; };
    using KLS_CommandPayload = std::variant<KLS_CmdMove, KLS_CmdStop, KLS_CmdGather, KLS_CmdTrain, KLS_CmdBuild, KLS_CmdPatrol, KLS_CmdAttack, KLS_CmdAttackMove>;
    struct KLS_Command { KLS_CommandPayload m_Payload; };
    class KLS_CommandSystem
    {
    public:
        using SpawnUnitCallback = std::function<KLS_Entity(const std::string&, float, float, uint8_t)>;
        KLS_CommandSystem(); ~KLS_CommandSystem();
        void Initialize(KLS_ECSWorld*, KLS::KLS_NavigationManager*, KLS::KLS_TerrainManager*, KLS_GameDatabase*, KLS_AOE_PlayerManager*, SpawnUnitCallback);
        void SetOccupancyManager(KLS::KLS_OccupancyManager* occ) { m_OccupancyMgr = occ; }
        void Tick(float delta_time);
        void QueueMoveCommand(const std::vector<KLS_Entity>&, const KLS::KLS_WorldPos&, bool append = false);
        void QueueStopCommand(const std::vector<KLS_Entity>&);
        void QueuePatrolCommand(const std::vector<KLS_Entity>&, const KLS::KLS_WorldPos&, const KLS::KLS_WorldPos&, bool append = false);
        void QueueGatherCommand(const std::vector<KLS_Entity>&, KLS_Entity, bool append = false);
        void QueueTrainCommand(const std::vector<KLS_Entity>&, uint32_t);
        void QueueBuildCommand(const std::vector<KLS_Entity>&, KLS_Entity, bool append = false);
        void QueueAttackCommand(const std::vector<KLS_Entity>&, KLS_Entity, bool append = false);
        void QueueAttackMoveCommand(const std::vector<KLS_Entity>&, const KLS::KLS_WorldPos&, bool append = false);
        void HandleCommand(const KLS_CmdMove&); void HandleCommand(const KLS_CmdStop&); void HandleCommand(const KLS_CmdGather&); void HandleCommand(const KLS_CmdTrain&);
        void HandleCommand(const KLS_CmdBuild&); void HandleCommand(const KLS_CmdPatrol&); void HandleCommand(const KLS_CmdAttack&); void HandleCommand(const KLS_CmdAttackMove&);
        bool PushStack(KLS_Entity, const KLS_UnitOrder&, bool clearFirst = false);
        bool PopStack(KLS_Entity, KLS_UnitOrder* out = nullptr);
        void ClearStack(KLS_Entity); void InterruptCurrent(KLS_Entity);
        bool PathTo(KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, const KLS::KLS_WorldPos&);
        KLS::KLS_WorldPos ComputeApproachPoint(const KLS::KLS_WorldPos&, float, const KLSC_Transform&, float) const;
        float DistanceMeters(const KLSC_Transform&, const KLS::KLS_WorldPos&) const;
        float DistanceMeters(const KLSC_Transform&, const KLSC_Transform&) const;
        KLS_Entity FindNearestHostile(KLS_Entity, uint8_t, float) const;
        uint8_t GetOwnerId(KLS_Entity) const; bool IsHostile(KLS_Entity, KLS_Entity) const;
        void ProcessCommands();
        void AdvanceCommandStacks();
        void UpdateUnits(float);
        void UpdateProduction(float);
        void SweepDeadEntities();
        static constexpr float k_SiteScaleFraction = 0.2f, k_ConstructStartFraction = 0.2f;
        static void WriteBuildingVisualScale(KLSC_Building&, KLSC_Transform&, KLSC_TransformOffset&, const KLS_BuildingDef&);
    private:
        enum class MoveResult : uint8_t { Moving, Arrived, Failed };
        KLS_ECSWorld* m_World = nullptr; KLS::KLS_NavigationManager* m_NavMgr = nullptr; KLS::KLS_TerrainManager* m_TerrainMgr = nullptr;
        KLS::KLS_OccupancyManager* m_OccupancyMgr = nullptr; KLS_GameDatabase* m_Db = nullptr; KLS_AOE_PlayerManager* m_Players = nullptr;
        SpawnUnitCallback m_SpawnUnitCallback; std::vector<KLS_Command> m_CommandQueue;
        float SampleTerrainHeight(float, float) const; bool IsSpawnCellBlocked(const KLS::KLS_AABB&, KLS_Entity) const;
        KLS::KLS_WorldPos FindNearestFreeApproach(const KLS::KLS_WorldPos&, int32_t, KLS_Entity) const;
        void BeginOrder(KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        void UpdateOrder(KLS_Entity, KLSC_UnitCommand&, float); void UpdateIdle(KLS_Entity, KLSC_UnitCommand&);
        void UpdateMove(KLS_Entity, KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, float);
        void UpdateAttack(KLS_Entity, KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, float);
        void UpdateAttackMove(KLS_Entity, KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, float);
        void UpdateGather(KLS_Entity, KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, float);
        void UpdateBuild(KLS_Entity, KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, float);
        void UpdatePatrol(KLS_Entity, KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, float);
        void UpdateHarvest(KLS_Entity, KLSC_UnitCommand&, float);
        MoveResult MoveToward(KLS_Entity, KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, const KLS::KLS_WorldPos&, float);
        MoveResult AdvanceMove(KLS_Entity, KLSC_UnitCommand&, const KLSC_Unit&, const KLSC_Transform&, float);
        void FinishOrder(KLSC_UnitCommand&); float TargetHalfExtent(KLS_Entity) const;
    };
}
