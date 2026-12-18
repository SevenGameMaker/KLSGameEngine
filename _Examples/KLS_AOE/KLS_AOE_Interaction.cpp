#include "KLS_AOE_Interaction.h"
#include "KLS_AOE_ECS.h"
#include "KLS_AOE_DataDefinitions.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <cmath>
#include <limits>
#include <algorithm>

namespace KLS::core
{
    namespace
    {
        // Compute an approximate world AABB for pick testing. Half-extent in XZ and Y.
        void GetPickBounds(KLS_ECSWorld* world, KLS_Entity e, const KLSC_Transform& t,
            glm::vec3& out_center, glm::vec3& out_half)
        {
            out_center = glm::vec3(t.m_Translation[0], t.m_Translation[1], t.m_Translation[2]);
            out_half = glm::vec3(0.5f, 0.5f, 0.5f);

            if (world->hasComponent<KLSC_Unit>(e))
            {
                KLSC_Unit u;
                if (world->getComponent(e, u))
                {
                    float r = std::max(u.m_Radius, 0.3f);
                    out_half = glm::vec3(r, r, r);
                }
            }
            else if (world->hasComponent<KLSC_Building>(e))
            {
                KLSC_Building b;
                if (world->getComponent(e, b))
                {
                    // Building height approximated at 4m
                    out_half = glm::vec3(2.0f, 2.0f, 2.0f);
                }
            }
            else if (world->hasComponent<KLSC_ResourceNode>(e))
            {
                out_half = glm::vec3(1.5f, 1.0f, 1.5f);
            }
        }

        // Ray-AABB intersection via slab method. Returns t of entry if hit (>= 0), else -1.
        float RayAABB(const glm::vec3& origin, const glm::vec3& dir,
            const glm::vec3& center, const glm::vec3& half)
        {
            glm::vec3 minB = center - half;
            glm::vec3 maxB = center + half;

            float tmin = 0.0f;
            float tmax = std::numeric_limits<float>::max();

            for (int i = 0; i < 3; ++i)
            {
                float o = origin[i];
                float d = dir[i];
                if (std::abs(d) < 1e-6f)
                {
                    if (o < minB[i] || o > maxB[i]) return -1.0f;
                }
                else
                {
                    float t1 = (minB[i] - o) / d;
                    float t2 = (maxB[i] - o) / d;
                    if (t1 > t2) std::swap(t1, t2);
                    tmin = std::max(tmin, t1);
                    tmax = std::min(tmax, t2);
                    if (tmin > tmax) return -1.0f;
                }
            }
            return tmin;
        }
    }

    KLS_Entity KLS_AOE_Interaction::PickEntityFromRay(
        KLS_ECSWorld* world,
        const glm::vec3& ray_origin,
        const glm::vec3& ray_dir,
        float max_distance_m)
    {
        KLS_Entity best = {};
        float best_t = max_distance_m;

        world->forEach<KLSC_Transform, KLSC_Selectable>(
            [&](KLS_Entity e, KLSC_Transform& t, KLSC_Selectable&)
            {
                glm::vec3 center, half;
                GetPickBounds(world, e, t, center, half);
                float hit = RayAABB(ray_origin, ray_dir, center, half);
                if (hit >= 0.0f && hit < best_t)
                {
                    best_t = hit;
                    best = e;
                }
            });

        return best;
    }

    bool KLS_AOE_Interaction::ScreenToTerrain(
        const glm::vec2& screen_pos,
        const glm::vec4& viewport_rect,
        const KLSC_Transform& camera_transform,
        const KLSC_Camera& camera,
        KLS::KLS_TerrainManager* terrain,
        KLS::KLS_WorldPos& out_world_pos)
    {
        if (!terrain) return false;

        float vx = screen_pos.x - viewport_rect.x;
        float vy = screen_pos.y - viewport_rect.y;

        if (vx < 0.0f || vy < 0.0f || vx > viewport_rect.z || vy > viewport_rect.w)
        {
            return false;
        }

        float ndc_x = (2.0f * vx) / viewport_rect.z - 1.0f;
        float ndc_y = 1.0f - (2.0f * vy) / viewport_rect.w;

        glm::quat q(camera_transform.m_Rotation[3], camera_transform.m_Rotation[0], camera_transform.m_Rotation[1], camera_transform.m_Rotation[2]);
        glm::vec3 cam_forward = q * glm::vec3(0.0f, 0.0f, -1.0f);
        glm::vec3 cam_right = q * glm::vec3(1.0f, 0.0f, 0.0f);
        glm::vec3 cam_up = q * glm::vec3(0.0f, 1.0f, 0.0f);

        float aspect = viewport_rect.z / viewport_rect.w;
        float tan_half_fov = std::tan(camera.m_VerticalFovRadians * 0.5f);

        glm::vec3 ray_dir = cam_forward
            + cam_right * (ndc_x * aspect * tan_half_fov)
            + cam_up * (ndc_y * tan_half_fov);
        ray_dir = glm::normalize(ray_dir);

        glm::vec3 ray_origin(camera_transform.m_Translation[0], camera_transform.m_Translation[1], camera_transform.m_Translation[2]);

        float t = 0.0f;
        float max_dist = 3000.0f;
        float step = 2.0f;

        bool have_prev = false;
        float prev_diff = 0.0f;

        for (t = 0.0f; t < max_dist; t += step)
        {
            glm::vec3 p = ray_origin + ray_dir * t;
            KLS::KLS_WorldPos world_p(
                static_cast<int64_t>(static_cast<double>(p.x) * KLS::COORD_SCALE),
                0,
                static_cast<int64_t>(static_cast<double>(p.z) * KLS::COORD_SCALE)
            );

            int32_t elevation_mm = 0;
            if (terrain->GetElevation(world_p, elevation_mm) == KLS::KLS_TerrainQueryStatus::Available)
            {
                float terrain_height_m = static_cast<float>(elevation_mm) / 1000.0f;
                float diff = p.y - terrain_height_m;

                if (have_prev && prev_diff > 0.0f && diff <= 0.0f)
                {
                    float t0 = t - step;
                    float t1 = t;
                    for (int i = 0; i < 10; ++i)
                    {
                        float mid_t = (t0 + t1) * 0.5f;
                        glm::vec3 mid_p = ray_origin + ray_dir * mid_t;
                        KLS::KLS_WorldPos mid_world(
                            static_cast<int64_t>(static_cast<double>(mid_p.x) * KLS::COORD_SCALE),
                            0,
                            static_cast<int64_t>(static_cast<double>(mid_p.z) * KLS::COORD_SCALE)
                        );
                        int32_t mid_h;
                        if (terrain->GetElevation(mid_world, mid_h) == KLS::KLS_TerrainQueryStatus::Available)
                        {
                            if (mid_p.y > (static_cast<float>(mid_h) / 1000.0f)) t0 = mid_t;
                            else t1 = mid_t;
                        }
                    }
                    glm::vec3 hit_p = ray_origin + ray_dir * t1;
                    out_world_pos.m_x = static_cast<int64_t>(static_cast<double>(hit_p.x) * KLS::COORD_SCALE);
                    out_world_pos.m_z = static_cast<int64_t>(static_cast<double>(hit_p.z) * KLS::COORD_SCALE);
                    return true;
                }
                prev_diff = diff;
                have_prev = true;
            }
            else
            {
                // Left loaded terrain — reset the crossing detector so the next Available
                // sample doesn't compare against a stale prev_diff from a different region.
                have_prev = false;
            }
        }

        return false;
    }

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