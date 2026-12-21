#include "KLS_AOE_WorldQuery.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSWorldQuery.h>

namespace KLS::core
{
    KLS_Entity KLS_WorldQuery::FindNearestResource(
        KLS_ECSWorld* world,
        const KLS::KLS_WorldPos& center,
        KLS_ResourceType type,
        float max_radius_m)
    {
        return KLS_ECSWorldQuery::FindNearest<KLSC_ResourceNode>(world, center, max_radius_m,
            [type](KLS_Entity, KLSC_ResourceNode& node) -> bool
            {
                return node.m_Type == type && node.m_RemainingAmount > 0;
            });
    }

    KLS_Entity KLS_WorldQuery::FindNearestDropOff(
        KLS_ECSWorld* world,
        KLS_GameDatabase* db,
        const KLS::KLS_WorldPos& center,
        KLS_ResourceType type,
        float max_radius_m)
    {
        if (!db) return {};

        // Resource type bitmask: 1=Gold, 2=Wood, 4=Food.
        // The enum has None=0, Gold=1, Wood=2, Food=3, so shift by (type - 1).
        if (type == KLS_ResourceType::None) return {};
        const uint8_t bit = static_cast<uint8_t>(1u << (static_cast<uint8_t>(type) - 1));

        return KLS_ECSWorldQuery::FindNearest<KLSC_Building>(world, center, max_radius_m,
            [db, bit](KLS_Entity, KLSC_Building& building) -> bool
            {
                if (building.m_BuildState != KLS_BuildingState::Constructed) return false;
                const KLS::core::KLS_BuildingDef* def = db->GetBuildingDef(building.m_DefId);
                if (!def) return false;
                return (def->m_AcceptsResources & bit) != 0;
            });
    }

    bool KLS_WorldQuery::AnyUnitWithin(KLS_ECSWorld* world, const KLS::KLS_AABB& bounds)
    {
        if (!world) return false;

        // Convert the AABB to world meters (bounds are in coordinate units, 1e6/m).
        const float min_x = static_cast<float>(bounds.m_min.m_x) / KLS::COORD_SCALE;
        const float max_x = static_cast<float>(bounds.m_max.m_x) / KLS::COORD_SCALE;
        const float min_z = static_cast<float>(bounds.m_min.m_z) / KLS::COORD_SCALE;
        const float max_z = static_cast<float>(bounds.m_max.m_z) / KLS::COORD_SCALE;

        bool found = false;
        world->forEach<KLSC_Transform, KLSC_Unit>(
            [&](KLS_Entity, KLSC_Transform& t, KLSC_Unit&)
            {
                if (found) return;  // short-circuit the scan once we've found one
                const float x = t.m_Translation[0];
                const float z = t.m_Translation[2];
                if (x >= min_x && x <= max_x && z >= min_z && z <= max_z)
                {
                    found = true;
                }
            });

        return found;
    }
}