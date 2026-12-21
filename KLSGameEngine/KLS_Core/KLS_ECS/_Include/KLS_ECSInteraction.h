#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace KLS::core
{
    // Generic screen/ray helpers: turn a mouse position into a terrain point, or a
    // world-space ray into the entity under the cursor. No game-specific component
    // knowledge beyond Transform / Camera / Selectable / PickBounds (all engine
    // components).
    class KLS_ECSInteraction
    {
    public:
        static bool ScreenToTerrain(
            const glm::vec2& screen_pos,
            const glm::vec4& viewport_rect, // (X, Y, Width, Height)
            const KLSC_Transform& camera_transform,
            const KLSC_Camera& camera,
            KLS::KLS_TerrainManager* terrain,
            KLS::KLS_WorldPos& out_world_pos);

        static KLS_Entity PickEntityFromRay(
            KLS_ECSWorld* world,
            const glm::vec3& ray_origin,
            const glm::vec3& ray_dir,
            float max_distance_m);
    };
}