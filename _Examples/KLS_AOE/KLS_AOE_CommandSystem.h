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
#include <functional>

namespace KLS::core
{
    struct KLS_PlayerResources
    {
        int32_t m_Gold = 0;
        int32_t m_Wood = 0;
        int32_t m_Food = 0;
    };

    struct KLS_Command
    {
        enum class Type { Move, Stop, Gather, Train, Build, Patrol } m_Type;
        std::vector<KLS_Entity> m_Entities;
        KLS::KLS_WorldPos m_TargetPos;      // Move / Patrol A
        KLS::KLS_WorldPos m_TargetPos2;     // Patrol B
        KLS_Entity m_TargetResourceEntity;
        uint32_t m_TrainUnitDefId = 0;
        KLS_Entity m_TargetBuildingEntity = {};
        bool m_Append = false;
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
            KLS_PlayerResources* resources,
            std::function<KLS_Entity(const std::string&, float, float)> spawnUnitCallback);

        // Optional dependency: used to find a free spot near the rally point at spawn time.
        // If null, UpdateProduction falls back to spawning at the raw rally position.
        void SetOccupancyManager(KLS::KLS_OccupancyManager* occ) { m_OccupancyMgr = occ; }

        void QueueMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target_pos, bool append = false);
        void QueueGatherCommand(const std::vector<KLS_Entity>& entities, KLS_Entity resource_entity, bool append = false);
        void QueueStopCommand(const std::vector<KLS_Entity>& entities);
        void QueueTrainCommand(const std::vector<KLS_Entity>& entities, uint32_t unitDefId);
        void QueueBuildCommand(const std::vector<KLS_Entity>& entities, KLS_Entity building_entity, bool append = false);
        void QueuePatrolCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& point_a, const KLS::KLS_WorldPos& point_b, bool append = false);

        void Tick(float delta_time);

        // Building construction visuals: fractions of the building def's m_ModelScale.
        static constexpr float k_SiteScaleFraction = 0.2f;
        static constexpr float k_ConstructStartFraction = 0.2f;

        // Single place that writes a building's visual scale. Computes
        // m_Scale = def.m_ModelScale * fraction where fraction depends on the
        // construction state (and, in future, damage). Construction (and any future
        // damage system) call this; nobody writes the building's m_Scale directly.
        static void WriteBuildingVisualScale(KLSC_Building& b, KLSC_Transform& t, const KLS_BuildingDef& bdef);


    private:
        KLS_ECSWorld* m_World = nullptr;
        KLS::KLS_NavigationManager* m_NavMgr = nullptr;
        KLS::KLS_TerrainManager* m_TerrainMgr = nullptr;
        KLS::KLS_OccupancyManager* m_OccupancyMgr = nullptr;
        KLS_GameDatabase* m_Db = nullptr;
        KLS_PlayerResources* m_Resources = nullptr;
        std::function<KLS_Entity(const std::string&, float, float)> m_SpawnUnitCallback;

        std::vector<KLS_Command> m_CommandQueue;

        void ProcessCommands();
        void UpdateMovement(float delta_time);
        void UpdateGathering(float delta_time);
        void UpdateProduction(float delta_time);

        float SampleTerrainHeight(float x, float z) const;
        bool IsSpawnCellBlocked(const KLS::KLS_AABB& box, KLS_Entity ignore_entity) const;

        void UpdateBuilding(float delta_time);

        // Approach cell + FindPath setup for a gather target; sets the command's
        // GoingToResource state. Returns false if no path. Used by the Gather command,
        // the Depositing -> GoingToResource leg, the debug deposit branch, and the
        // node-depleted retarget.
        bool StartGoingToResource(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform, KLS_Entity resourceEntity);

        void AdvanceCommandQueues();

        // Start an order on a unit — shared by ProcessCommands (replace) and
        // AdvanceCommandQueues (pop). Each dispatches to the corresponding Start*.
        void StartOrder(KLS_Entity entity, KLS_UnitOrder& order);

        // Per-order-type starters. Move / Build get the unit's slot / approach; Gather
        // uses StartGoingToResource (already exists).
        bool StartMove(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform, const KLS::KLS_WorldPos& destination);
        bool StartBuildOrder(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform, KLS_Entity buildingEntity);
        bool StartPatrol(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform, const KLS::KLS_WorldPos& point_a, const KLS::KLS_WorldPos& point_b);
        void UpdatePatrol(float delta_time);
    };
}