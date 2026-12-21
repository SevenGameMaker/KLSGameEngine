#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <glm/glm.hpp>

namespace KLS::core
{
    class KLS_AOE_Interaction
    {
    public:
        // Nearest unit (KLSC_Transform + KLSC_Unit) to a world position.
        static KLS_Entity PickUnitAtPosition(
            KLS_ECSWorld* world,
            const KLS::KLS_WorldPos& pos,
            float pick_radius_m);
    };
}