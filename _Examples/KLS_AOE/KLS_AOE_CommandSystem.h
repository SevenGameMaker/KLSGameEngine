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
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <functional>
#include <variant>
#include <vector>

namespace KLS::core
{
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

    struct KLS_CmdAttack
    {
        std::vector<KLS_Entity> m_Entities;
        KLS_Entity m_TargetEntity = {};
        bool m_Append = false;
    };

    struct KLS_CmdAttackMove
    {
        std::vector<KLS_Entity> m_Entities;
        KLS::KLS_WorldPos m_TargetPos;
        bool m_Append = false;
    };

    using KLS_CommandPayload = std::variant<
        KLS_CmdMove,
        KLS_CmdStop,
        KLS_CmdGather,
        KLS_CmdTrain,
        KLS_CmdBuild,
        KLS_CmdPatrol,
        KLS_CmdAttack,
        KLS_CmdAttackMove>;

    struct KLS_Command
    {
        KLS_CommandPayload m_Payload;
    };

    class KLS_CommandSystem
    {
    public:
        using SpawnUnitCallback = std::function<KLS_Entity(const std::string&, float, float, uint8_t)>;

        KLS_CommandSystem();
        ~KLS_CommandSystem();

        void Initialize(
            KLS_ECSWorld* world,
            KLS::KLS_NavigationManager* nav_mgr,
            KLS::KLS_TerrainManager* terrain_mgr,
            KLS_GameDatabase* db,
            KLS_AOE_PlayerManager* players,
            SpawnUnitCallback spawnUnitCallback);

        void SetOccupancyManager(KLS::KLS_OccupancyManager* occ) { m_OccupancyMgr = occ; }

        void Tick(float delta_time);

        // Queue API — player/AI-facing. These append a payload to the command queue;
        // ProcessCommands drains it at the top of Tick and pushes onto unit stacks.
        void QueueMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target_pos, bool append = false);
        void QueueStopCommand(const std::vector<KLS_Entity>& entities);
        void QueuePatrolCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& point_a, const KLS::KLS_WorldPos& point_b, bool append = false);
        void QueueGatherCommand(const std::vector<KLS_Entity>& entities, KLS_Entity resource_entity, bool append = false);
        void QueueTrainCommand(const std::vector<KLS_Entity>& entities, uint32_t unitDefId);
        void QueueBuildCommand(const std::vector<KLS_Entity>& entities, KLS_Entity building_entity, bool append = false);
        void QueueAttackCommand(const std::vector<KLS_Entity>& entities, KLS_Entity target_entity, bool append = false);
        void QueueAttackMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target_pos, bool append = false);

        // --- Handler entry points (one per command payload type) ---
        void HandleCommand(const KLS_CmdMove& cmd);
        void HandleCommand(const KLS_CmdStop& cmd);
        void HandleCommand(const KLS_CmdGather& cmd);
        void HandleCommand(const KLS_CmdTrain& cmd);
        void HandleCommand(const KLS_CmdBuild& cmd);
        void HandleCommand(const KLS_CmdPatrol& cmd);
        void HandleCommand(const KLS_CmdAttack& cmd);
        void HandleCommand(const KLS_CmdAttackMove& cmd);

        // --- State machine ---
        struct StateOps
        {
            bool (*m_Enter)(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
            void (*m_Update)(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
            void (*m_Exit)(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);
        };

        bool SetState(KLS_Entity e, KLSC_UnitCommand& cmd, KLS_UnitState next, const KLS_UnitOrder& order = {});
        static bool IsLegalTransition(KLS_UnitState from, KLS_UnitState to);

        // --- Stack helpers ---
        bool PushStack(KLS_Entity e, const KLS_UnitOrder& order, bool clearFirst = false);
        bool PushSubStack(KLS_Entity e, const KLS_UnitOrder& order);
        bool PopStack(KLS_Entity e, KLS_UnitOrder* out = nullptr);
        void ClearStack(KLS_Entity e);
        void InterruptCurrent(KLS_Entity e);

        // --- Path helpers (used by Enter_Move and approach computation) ---
        bool PathTo(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
            const KLS::KLS_WorldPos& destination);
        KLS::KLS_WorldPos ComputeApproachPoint(const KLS::KLS_WorldPos& target_pos,
            float target_half_extent_m,
            const KLSC_Transform& transform,
            float desired_distance_m) const;
        float DistanceMeters(const KLSC_Transform& a, const KLS::KLS_WorldPos& b) const;
        float DistanceMeters(const KLSC_Transform& a, const KLSC_Transform& b) const;

        // --- Queries ---
        KLS_Entity FindNearestHostile(KLS_Entity self, uint8_t selfOwner, float max_radius_m) const;
        uint8_t GetOwnerId(KLS_Entity e) const;
        bool IsHostile(KLS_Entity a, KLS_Entity b) const;

        // --- Per-state ops (implemented across the per-command cpp files) ---
        static bool Enter_Idle(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_Idle(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_Idle(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        static bool Enter_Move(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_Move(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_Move(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        static bool Enter_Attack(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_Attack(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_Attack(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        static bool Enter_Gather(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_Gather(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_Gather(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        static bool Enter_Harvest(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_Harvest(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_Harvest(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        static bool Enter_Deposit(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_Deposit(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_Deposit(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        static bool Enter_Build(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_Build(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_Build(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        static bool Enter_AttackMove(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_AttackMove(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_AttackMove(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        static bool Enter_Patrol(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, const KLS_UnitOrder&);
        static void Update_Patrol(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&, float);
        static void Exit_Patrol(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand&);

        // --- Production (not a unit state) ---
        void UpdateProduction(float delta_time);
        void SweepDeadEntities();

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
        SpawnUnitCallback m_SpawnUnitCallback;
        std::vector<KLS_Command> m_CommandQueue;

        static const StateOps k_StateOps[(int)KLS_UnitState::Count];

        float SampleTerrainHeight(float x, float z) const;
        bool IsSpawnCellBlocked(const KLS::KLS_AABB& box, KLS_Entity ignore_entity) const;

        void ProcessCommands();
        void AdvanceCommandStacks();
        void UpdateUnits(float delta_time);
        void BeginOrder(KLS_Entity e, KLSC_UnitCommand& cmd, const KLS_UnitOrder& order);

        KLS::KLS_WorldPos FindNearestFreeApproach(const KLS::KLS_WorldPos& desired, int32_t search_radius_cells, KLS_Entity ignore_entity) const;
    };
}