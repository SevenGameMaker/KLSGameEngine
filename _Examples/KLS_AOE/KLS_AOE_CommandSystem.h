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
        enum class Type { Move, Stop, Gather, Train } m_Type;
        std::vector<KLS_Entity> m_Entities;
        KLS::KLS_WorldPos m_TargetPos;
        KLS_Entity m_TargetResourceEntity;
        uint32_t m_TrainUnitDefId = 0;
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

        void QueueMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target_pos);
        void QueueGatherCommand(const std::vector<KLS_Entity>& entities, KLS_Entity resource_entity);
        void QueueStopCommand(const std::vector<KLS_Entity>& entities);
        void QueueTrainCommand(const std::vector<KLS_Entity>& entities, uint32_t unitDefId);

        void Tick(float delta_time);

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
    };
}