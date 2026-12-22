#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include "KLS_AOE_Registry.h"
#include <string>
#include <vector>

namespace KLS::core
{
    enum class KLS_EntityType : uint8_t { Unit = 0, Building = 1, Resource = 2 };
    enum class KLS_CommandType : uint8_t { Move, Stop, Build, Gather, Attack, Patrol, Train };
    enum class KLS_ResourceType : uint8_t { None = 0, Gold = 1, Wood = 2, Food = 3 };

    struct KLS_CostDef
    {
        int32_t m_Gold = 0;
        int32_t m_Wood = 0;
        int32_t m_Food = 0;
    };

    struct KLS_CommandDef
    {
        KLS_CommandType m_Type = KLS_CommandType::Move;
        std::string m_Name;
        std::string m_Tooltip;
        std::string m_IconAssetPath;           // Designer-authored path (e.g. "Textures/gui/move.png")
        KLS::core::KLS_AssetId m_IconAsset;    // Resolved at database initialize()
        std::string m_TargetBuildingName;
        std::string m_TargetUnitName;
        KLS::core::KLS_UUID m_IconCpuUuid;       // runtime UUID of the source CPU texture (optional, for debugging)
        KLS::core::KLS_UUID m_IconDerivedUuid;   // derived UUID returned by request()
    };

    struct KLS_UnitDef : public KLSI_Definition
    {
        uint32_t m_MaxHealth = 100;
        float m_MoveSpeed = 10.0f;
        float m_Radius = 0.5f;
        float m_SightRadius = 10.0f;
        std::string m_MeshPath;

        float m_ModelScale = 1.0f;
        float m_ModelOffsetX = 0.0f;
        float m_ModelOffsetY = 0.0f;
        float m_ModelOffsetZ = 0.0f;

        KLS_CostDef m_Cost;
        float m_BuildTime = 0.2f;
        float m_GatherRate = 0.5f;
        float m_CarryCapacity = 10.0f;      // max resources carried before returning to drop-off

        std::vector<KLS_CommandDef> m_Commands;
        KLS::KLS_MovementProfile m_MoveProfile;
    };

    struct KLS_BuildingDef : public KLSI_Definition
    {
        int32_t m_SizeX = 1;
        int32_t m_SizeZ = 1;
        uint32_t m_MaxHealth = 500;
        std::string m_MeshPath;

        float m_ModelScale = 1.0f;
        float m_ModelOffsetX = 0.0f;
        float m_ModelOffsetY = 0.0f;
        float m_ModelOffsetZ = 0.0f;

        KLS_CostDef m_Cost;
        float m_BuildTime = 15.0f;

        // Bitmask of resources this building accepts as a drop-off:
        // 1 = Gold, 2 = Wood, 4 = Food. 0 = not a drop-off.
        uint8_t m_AcceptsResources = 0;

        std::vector<KLS_CommandDef> m_Commands;

        // If != None, this building is also a resource source of that type: placeBuilding
        // attaches an infinite KLSC_ResourceNode so gatherers can harvest from it. (Farm = Food.)
        KLS_ResourceType m_ProducesResource = KLS_ResourceType::None;
    };

    struct KLS_ResourceDef : public KLSI_Definition
    {
        KLS_ResourceType m_ResourceType = KLS_ResourceType::Wood;
        uint32_t m_MaxAmount = 1000;
        std::string m_MeshPath;
        std::vector<std::string> m_MeshPaths;
        float m_ModelScale = 1.0f;
        float m_ModelOffsetX = 0.0f;
        float m_ModelOffsetY = 0.0f;
        float m_ModelOffsetZ = 0.0f;

        // Footprint (meters) reserved as a NavigationObstacle so building placement
        // and pathing treat the node as a blocker.
        int32_t m_SizeX = 2;
        int32_t m_SizeZ = 2;
    };
}