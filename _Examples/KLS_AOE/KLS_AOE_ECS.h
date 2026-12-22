#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include "KLS_AOE_DataDefinitions.h"

namespace KLS::core
{
    struct KLSC_PlayerOwner
    {
        uint8_t m_PlayerId = 0;
    };

    struct KLSC_Unit
    {
        float m_MoveSpeed = 10.0f;
        float m_Radius = 0.5f;
        KLS::KLS_MovementProfile m_MoveProfile;
        uint32_t m_DefId = 0;
    };

    enum class KLS_BuildingState : uint8_t
    {
        Site,               // placed; no worker has arrived yet
        UnderConstruction,  // a worker arrived and progress is advancing
        Constructed,        // done, functional
    };


    struct KLSC_Building
    {
        uint32_t m_DefId = 0;
        uint64_t m_OccupancyReservation = 0;

        KLS_BuildingState m_BuildState = KLS_BuildingState::Constructed;   // default = functional
        float m_BuildProgress = 0.0f;    // 0..1
        float m_BuildTime = 0.0f;        // total seconds for one worker; copied from def at placement
    };

    enum class KLS_UnitState : uint8_t
    {
        Idle,
        Moving,
        Attacking,
        Building,
        Gathering,
        Patrolling
    };

    enum class KLS_GatherPhase : uint8_t
    {
        None,
        GoingToResource,
        Harvesting,
        ReturningToDropOff,
        Depositing
    };

    constexpr int MAX_PATH_WAYPOINTS = 256;

    struct KLSC_UnitCommand
    {
        KLS_UnitState m_State = KLS_UnitState::Idle;
        KLS::KLS_WorldPos m_Destination;

        KLS::KLS_WorldPos m_Path[MAX_PATH_WAYPOINTS];
        uint32_t m_PathLength = 0;
        uint32_t m_CurrentPathIndex = 0;

        // Gathering state
        KLS_GatherPhase m_GatherPhase = KLS_GatherPhase::None;
        KLS_Entity m_TargetResourceEntity = {};
        KLS_Entity m_TargetDropOffEntity = {};

        KLS_ResourceType m_CarriedType = KLS_ResourceType::None;
        float m_CarriedAmount = 0.0f;
        float m_GatherTimer = 0.0f;

        // Building state — which building a worker in KLS_UnitState::Building is constructing.
        KLS_Entity m_TargetBuildingEntity = {};

        // Patrol state — two waypoints, alternating. m_PatrolHeadingToB true = heading to B,
        // false = heading to A. m_Destination / m_Path hold the current leg.
        KLS::KLS_WorldPos m_PatrolPointA = {};
        KLS::KLS_WorldPos m_PatrolPointB = {};
        bool m_PatrolHeadingToB = false;
    };

    // One queued unit order — the per-unit pending command. POD (no vector).
    struct KLS_UnitOrder
    {
        enum class Type : uint8_t { Move, Stop, Gather, Patrol, Build };
        Type m_Type = Type::Move;
        KLS::KLS_WorldPos m_TargetPos = {};    // Move / Patrol A
        KLS::KLS_WorldPos m_TargetPos2 = {};   // Patrol B (reserved)
        KLS_Entity m_TargetEntity = {};        // Gather (node) / Build (building) / Attack
    };

    // Per-unit pending order queue. POD — fixed array, valid component.
    struct KLSC_UnitCommandQueue
    {
        static constexpr uint8_t MAX_PENDING = 8;
        KLS_UnitOrder m_Pending[MAX_PENDING];
        uint8_t m_Count = 0;
    };

    struct KLSC_ResourceNode
    {
        uint32_t m_DefId = 0;
        KLS_ResourceType m_Type = KLS_ResourceType::Wood;
        float m_RemainingAmount = 1000.0f;
        bool m_Infinite = false;              // Farm — never depletes; harvest skips the depletion check
        uint64_t m_OccupancyReservation = 0;
    };

    struct KLSC_Gatherer
    {
        float m_GatherRate = 0.5f;
        float m_CarryCapacity = 10.0f;
        KLS_Entity m_CarryVisual = {};   // small sphere above the worker while carrying
    };

    struct KLSC_ProductionQueue
    {
        static constexpr int MAX_QUEUED = 100;
        uint32_t m_UnitDefIds[MAX_QUEUED] = {};
        uint8_t m_QueuedCount = 0;
        uint32_t m_CurrentUnitDefId = 0;
        float m_Progress = 0.0f;

        KLS::KLS_WorldPos m_RallyPoint;
        bool m_HasRallyPoint = false;
        KLS_Entity m_RallyResourceEntity = {};
    };
}