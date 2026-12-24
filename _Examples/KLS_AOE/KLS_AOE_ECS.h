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

    struct KLSC_Health
    {
        float m_Current = 100.0f;
        float m_Max = 100.0f;
    };

    enum class KLS_BuildingState : uint8_t
    {
        Site,
        UnderConstruction,
        Constructed,
    };

    struct KLSC_Building
    {
        uint32_t m_DefId = 0;
        uint64_t m_OccupancyReservation = 0;

        KLS_BuildingState m_BuildState = KLS_BuildingState::Constructed;
        float m_BuildProgress = 0.0f;
        float m_BuildTime = 0.0f;
    };

    enum class KLS_UnitState : uint8_t
    {
        Idle,
        Move,
        Attack,
        Gather,
        Harvest,
        Deposit,
        Build,
        AttackMove,
        Patrol,
        Count
    };

    constexpr int MAX_PATH_WAYPOINTS = 256;

    struct KLSC_UnitCommand
    {
        KLS_UnitState m_State = KLS_UnitState::Idle;

        KLS::KLS_WorldPos m_Destination;
        KLS::KLS_WorldPos m_Path[MAX_PATH_WAYPOINTS];
        uint32_t m_PathLength = 0;
        uint32_t m_CurrentPathIndex = 0;

        // Current state's target (attack/gather/build).
        KLS_Entity m_TargetEntity = {};

        // Gather/harvest/deposit.
        KLS_Entity m_TargetDropOffEntity = {};
        KLS_ResourceType m_CarriedType = KLS_ResourceType::None;
        float m_CarriedAmount = 0.0f;

        // Shared timer (attack cooldown, harvest tick, etc.).
        float m_Timer = 0.0f;

        // Dispatcher protocol — handlers must not write these directly.
        KLS_UnitState m_PendingState = KLS_UnitState::Idle;
        bool m_HasPendingState = false;
        bool m_Done = false;
    };

    // One queued unit order. POD.
    struct KLS_UnitOrder
    {
        enum class Type : uint8_t { Move, Stop, Gather, Patrol, Build, Attack, AttackMove };
        Type m_Type = Type::Move;
        KLS::KLS_WorldPos m_TargetPos = {};
        KLS::KLS_WorldPos m_TargetPos2 = {};
        KLS_Entity m_TargetEntity = {};
        bool m_PatrolHeadingToB = false;
        bool m_IsSub = false;
    };

    struct KLSC_UnitCommandStack
    {
        static constexpr uint8_t MAX_DEPTH = 8;
        KLS_UnitOrder m_Pending[MAX_DEPTH];
        uint8_t m_Count = 0;
    };

    struct KLSC_ResourceNode
    {
        uint32_t m_DefId = 0;
        KLS_ResourceType m_Type = KLS_ResourceType::Wood;
        float m_RemainingAmount = 1000.0f;
        bool m_Infinite = false;
        uint64_t m_OccupancyReservation = 0;
    };

    struct KLSC_Gatherer
    {
        float m_GatherRate = 0.5f;
        float m_CarryCapacity = 10.0f;
        KLS_Entity m_CarryVisual = {};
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

    enum class KLS_UnitStance : uint8_t
    {
        Aggressive,
        Defensive,
        StandGround,
        NoAttack
    };

    struct KLSC_Stance
    {
        KLS_UnitStance m_Stance = KLS_UnitStance::Defensive;
    };
}