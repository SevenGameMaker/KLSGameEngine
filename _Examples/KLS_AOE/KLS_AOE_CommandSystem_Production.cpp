#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace KLS::core
{
    void KLS_CommandSystem::UpdateProduction(float delta_time)
    {
        if (!m_Db || !m_SpawnUnitCallback) return;

        struct PendingSpawn
        {
            KLS_Entity m_Entity;
            bool m_Gather = false;
            KLS_Entity m_GatherResource = {};
            KLS::KLS_WorldPos m_MoveTarget;
        };
        std::vector<PendingSpawn> pendingSpawns;

        m_World->forEach<KLSC_ProductionQueue, KLSC_Transform, KLSC_Building>(
            [this, delta_time, &pendingSpawns](KLS_Entity entity, KLSC_ProductionQueue& pq,
                KLSC_Transform& buildingTransform, KLSC_Building& building)
            {
                if (building.m_BuildState != KLS_BuildingState::Constructed) return;

                if (pq.m_CurrentUnitDefId == 0)
                {
                    if (pq.m_QueuedCount == 0) return;
                    pq.m_CurrentUnitDefId = pq.m_UnitDefIds[0];
                    pq.m_Progress = 0.0f;
                    for (uint8_t i = 1; i < pq.m_QueuedCount; ++i)
                        pq.m_UnitDefIds[i - 1] = pq.m_UnitDefIds[i];
                    pq.m_QueuedCount--;
                }

                const KLS_UnitDef* udef = m_Db->GetUnitDef(pq.m_CurrentUnitDefId);
                if (!udef)
                {
                    pq.m_CurrentUnitDefId = 0;
                    pq.m_Progress = 0.0f;
                    return;
                }

                pq.m_Progress += delta_time;
                if (pq.m_Progress < udef->m_BuildTime) return;

                const KLS_BuildingDef* bdef = m_Db->GetBuildingDef(building.m_DefId);
                const float half_x_m = bdef ? (bdef->m_SizeX * 0.5f) : 2.0f;
                const float half_z_m = bdef ? (bdef->m_SizeZ * 0.5f) : 2.0f;

                float rally_x_m, rally_z_m;
                if (pq.m_HasRallyPoint)
                {
                    rally_x_m = static_cast<float>(pq.m_RallyPoint.m_x) / KLS::COORD_SCALE;
                    rally_z_m = static_cast<float>(pq.m_RallyPoint.m_z) / KLS::COORD_SCALE;
                }
                else
                {
                    rally_x_m = buildingTransform.m_Translation[0] + half_x_m + 4.0f;
                    rally_z_m = buildingTransform.m_Translation[2] + half_z_m + 4.0f;
                }

                const float bx = buildingTransform.m_Translation[0];
                const float bz = buildingTransform.m_Translation[2];
                const float exit_margin = 1.0f;

                struct ExitSide { float m_x; float m_z; };
                const ExitSide sides[4] = {
                    { bx + half_x_m + exit_margin, bz },
                    { bx - half_x_m - exit_margin, bz },
                    { bx, bz + half_z_m + exit_margin },
                    { bx, bz - half_z_m - exit_margin }
                };

                const float rally_dx = rally_x_m - bx;
                const float rally_dz = rally_z_m - bz;
                const int preferred_side = (std::abs(rally_dx) >= std::abs(rally_dz))
                    ? (rally_dx >= 0.0f ? 0 : 1)
                    : (rally_dz >= 0.0f ? 2 : 3);

                float spawn_x = sides[preferred_side].m_x;
                float spawn_z = sides[preferred_side].m_z;
                bool have_spawn = false;
                float best_score = std::numeric_limits<float>::max();

                if (m_OccupancyMgr)
                {
                    for (int s = 0; s < 4; ++s)
                    {
                        const int64_t cx = static_cast<int64_t>(sides[s].m_x * KLS::COORD_SCALE);
                        const int64_t cz = static_cast<int64_t>(sides[s].m_z * KLS::COORD_SCALE);

                        const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                        KLS::KLS_AABB footprint;
                        footprint.m_min = KLS::KLS_WorldPos(cx - wr, 0, cz - wr);
                        footprint.m_max = KLS::KLS_WorldPos(cx + wr, 0, cz + wr);

                        const auto isBlocked = [this](const KLS::KLS_AABB& box) -> bool
                            {
                                return IsSpawnCellBlocked(box, KLS_Entity{});
                            };

                        KLS::KLS_WorldPos found;
                        if (!m_OccupancyMgr->FindNearestFreeCell(footprint, 4, found, isBlocked))
                            continue;

                        const float fx = static_cast<float>(found.m_x) / KLS::COORD_SCALE;
                        const float fz = static_cast<float>(found.m_z) / KLS::COORD_SCALE;
                        const float dx = fx - rally_x_m;
                        const float dz = fz - rally_z_m;
                        float score = std::sqrt(dx * dx + dz * dz);
                        if (s == preferred_side) score -= 0.5f;

                        if (score < best_score)
                        {
                            best_score = score;
                            spawn_x = fx;
                            spawn_z = fz;
                            have_spawn = true;
                        }
                    }
                }

                if (!have_spawn)
                {
                    spawn_x = sides[preferred_side].m_x;
                    spawn_z = sides[preferred_side].m_z;
                }

                const uint8_t ownerId = GetOwnerId(entity);
                const KLS_Entity spawned = m_SpawnUnitCallback(udef->m_Name, spawn_x, spawn_z, ownerId);
                if (!spawned.isValid())
                {
                    pq.m_CurrentUnitDefId = 0;
                    pq.m_Progress = 0.0f;
                    return;
                }

                KLS::KLS_WorldPos free_center;
                free_center.m_x = static_cast<int64_t>(rally_x_m * KLS::COORD_SCALE);
                free_center.m_y = 0;
                free_center.m_z = static_cast<int64_t>(rally_z_m * KLS::COORD_SCALE);

                if (m_OccupancyMgr)
                {
                    const int64_t r_units = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
                    KLS::KLS_AABB footprint;
                    footprint.m_min = KLS::KLS_WorldPos(free_center.m_x - r_units, 0, free_center.m_z - r_units);
                    footprint.m_max = KLS::KLS_WorldPos(free_center.m_x + r_units, 0, free_center.m_z + r_units);

                    KLS::KLS_WorldPos found_center;
                    const auto isBlocked = [this, spawned](const KLS::KLS_AABB& box) -> bool
                        {
                            return IsSpawnCellBlocked(box, spawned);
                        };

                    if (m_OccupancyMgr->FindNearestFreeCell(footprint, 6, found_center, isBlocked))
                        free_center = found_center;
                }

                bool gather = false;
                KLS_Entity gatherResource = {};
                if (pq.m_RallyResourceEntity.isValid())
                {
                    KLSC_ResourceNode node;
                    if (m_World->getComponent(pq.m_RallyResourceEntity, node) &&
                        (node.m_Infinite || node.m_RemainingAmount > 0.0f))
                    {
                        gather = true;
                        gatherResource = pq.m_RallyResourceEntity;
                    }
                }

                pendingSpawns.push_back({ spawned, gather, gatherResource, free_center });

                pq.m_CurrentUnitDefId = 0;
                pq.m_Progress = 0.0f;
            });

            for (const auto& ps : pendingSpawns)
            {
                if (ps.m_Gather && ps.m_GatherResource.isValid())
                {
                    QueueGatherCommand({ ps.m_Entity }, ps.m_GatherResource, false);
                    continue;
                }

                KLS::KLS_WorldPos dest = ps.m_MoveTarget;
                if (m_OccupancyMgr)
                    dest = FindNearestFreeApproach(dest, 8, ps.m_Entity);

                KLSC_Transform tt;
                KLSC_Unit uu;
                if (m_World->getComponent(ps.m_Entity, tt) && m_World->getComponent(ps.m_Entity, uu) && m_NavMgr)
                {
                    const KLS::KLS_WorldPos start(
                        static_cast<int64_t>(tt.m_Translation[0] * KLS::COORD_SCALE), 0,
                        static_cast<int64_t>(tt.m_Translation[2] * KLS::COORD_SCALE));
                    std::vector<KLS::KLS_WorldPos> probe;
                    if (m_NavMgr->FindPath(start, dest, uu.m_MoveProfile, probe) != KLS::KLS_PathStatus::Success)
                        continue;
                }

                QueueMoveCommand({ ps.m_Entity }, dest, false);
            }
    }
}