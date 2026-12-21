#include "KLS_AOE_Interaction.h"
#include "KLS_AOE_ECS.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <cmath>
#include <limits>
#include <algorithm>

namespace KLS::core
{
    KLS_Entity KLS_AOE_Interaction::PickUnitAtPosition(
        KLS_ECSWorld* world,
        const KLS::KLS_WorldPos& pos,
        float pick_radius_m)
    {
        KLS_Entity found = {};
        float closest_dist = pick_radius_m * pick_radius_m;

        world->forEach<KLSC_Transform, KLSC_Unit>(
            [&](KLS_Entity entity, KLSC_Transform& transform, KLSC_Unit& unit)
            {
                float dx = (static_cast<float>(pos.m_x) / KLS::COORD_SCALE) - transform.m_Translation[0];
                float dz = (static_cast<float>(pos.m_z) / KLS::COORD_SCALE) - transform.m_Translation[2];
                float dist_sq = dx * dx + dz * dz;

                if (dist_sq < closest_dist)
                {
                    closest_dist = dist_sq;
                    found = entity;
                }
            });

        return found;
    }
}