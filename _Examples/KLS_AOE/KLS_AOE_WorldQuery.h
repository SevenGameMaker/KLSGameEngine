#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>

#include "KLS_AOE_ECS.h"
#include "KLS_AOE_GameDatabase.h"

#include <vector>

namespace KLS::core
{
    class KLS_WorldQuery
    {
    public:
        // Nearest entity with Components within max_radius_m of center (XZ distance).
        // `Predicate` (optional) receives the entity and its components; return true to accept.
        // The predicate is a raw callable, no std::function allocation.
        template<typename... Components, typename Predicate>
        static KLS_Entity FindNearest(
            KLS_ECSWorld* world,
            const KLS::KLS_WorldPos& center,
            float max_radius_m,
            Predicate&& predicate)
        {
            KLS_Entity best = {};
            if (!world) return best;

            const float center_x = static_cast<float>(center.m_x) / KLS::COORD_SCALE;
            const float center_z = static_cast<float>(center.m_z) / KLS::COORD_SCALE;
            float best_dist_sq = max_radius_m * max_radius_m;

            world->forEach<KLSC_Transform, Components...>(
                [&](KLS_Entity entity, KLSC_Transform& t, Components&... comps)
                {
                    const float dx = center_x - t.m_Translation[0];
                    const float dz = center_z - t.m_Translation[2];
                    const float dist_sq = dx * dx + dz * dz;
                    if (dist_sq >= best_dist_sq) return;
                    if (!predicate(entity, comps...)) return;
                    best_dist_sq = dist_sq;
                    best = entity;
                });

            return best;
        }

        // Overload without predicate — accept any entity with Components.
        template<typename... Components>
        static KLS_Entity FindNearest(
            KLS_ECSWorld* world,
            const KLS::KLS_WorldPos& center,
            float max_radius_m)
        {
            return FindNearest<Components...>(world, center, max_radius_m,
                [](KLS_Entity, Components&...) { return true; });
        }

        template<typename... Components>
        static std::vector<KLS_Entity> FindAllInRadius(
            KLS_ECSWorld* world,
            const KLS::KLS_WorldPos& center,
            float max_radius_m)
        {
            std::vector<KLS_Entity> result;
            if (!world) return result;

            const float center_x = static_cast<float>(center.m_x) / KLS::COORD_SCALE;
            const float center_z = static_cast<float>(center.m_z) / KLS::COORD_SCALE;
            const float max_dist_sq = max_radius_m * max_radius_m;

            world->forEach<KLSC_Transform, Components...>(
                [&](KLS_Entity entity, KLSC_Transform& t, Components&...)
                {
                    const float dx = center_x - t.m_Translation[0];
                    const float dz = center_z - t.m_Translation[2];
                    if (dx * dx + dz * dz <= max_dist_sq)
                    {
                        result.push_back(entity);
                    }
                });

            return result;
        }

        static KLS_Entity FindNearestResource(
            KLS_ECSWorld* world,
            const KLS::KLS_WorldPos& center,
            KLS_ResourceType type,
            float max_radius_m = 100.0f);

        static KLS_Entity FindNearestDropOff(
            KLS_ECSWorld* world,
            KLS_GameDatabase* db,
            const KLS::KLS_WorldPos& center,
            KLS_ResourceType type,
            float max_radius_m = 100.0f);

        static bool AnyUnitWithin(KLS_ECSWorld* world, const KLS::KLS_AABB& bounds);
    };
}