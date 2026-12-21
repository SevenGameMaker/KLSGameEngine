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
    // AOE-specific world queries. The generic component-spatial queries live in
    // KLS_ECSWorldQuery (KLS_ECS); these compose them with AOE definitions/components.
    class KLS_WorldQuery
    {
    public:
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