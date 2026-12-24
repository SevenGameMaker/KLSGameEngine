#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace KLS::core
{
    const KLS_CommandSystem::StateOps KLS_CommandSystem::k_StateOps[(int)KLS_UnitState::Count] =
    {
        { &Enter_Idle,       &Update_Idle,       &Exit_Idle },
        { &Enter_Move,       &Update_Move,       &Exit_Move },
        { &Enter_Attack,     &Update_Attack,     &Exit_Attack },
        { &Enter_Gather,     &Update_Gather,     &Exit_Gather },
        { &Enter_Harvest,    &Update_Harvest,    &Exit_Harvest },
        { &Enter_Deposit,    &Update_Deposit,    &Exit_Deposit },
        { &Enter_Build,      &Update_Build,      &Exit_Build },
        { &Enter_AttackMove, &Update_AttackMove, &Exit_AttackMove },
        { &Enter_Patrol,     &Update_Patrol,     &Exit_Patrol },
    };

    KLS_CommandSystem::KLS_CommandSystem() {}
    KLS_CommandSystem::~KLS_CommandSystem() {}

    void KLS_CommandSystem::Initialize(
        KLS_ECSWorld* world,
        KLS::KLS_NavigationManager* nav_mgr,
        KLS::KLS_TerrainManager* terrain_mgr,
        KLS_GameDatabase* db,
        KLS_AOE_PlayerManager* players,
        SpawnUnitCallback spawnUnitCallback)
    {
        m_World = world;
        m_NavMgr = nav_mgr;
        m_TerrainMgr = terrain_mgr;
        m_Db = db;
        m_Players = players;
        m_SpawnUnitCallback = std::move(spawnUnitCallback);
    }

    bool KLS_CommandSystem::IsLegalTransition(KLS_UnitState from, KLS_UnitState to)
    {
        if (from == to) return true;
        if (to == KLS_UnitState::Idle) return true;
        if (from == KLS_UnitState::Idle) return true;

        // Any composite may push a Move (its approach leg).
        if (to == KLS_UnitState::Move) return true;

        // Move completion -> composite resumes.
        if (from == KLS_UnitState::Move)
        {
            switch (to)
            {
            case KLS_UnitState::Attack:
            case KLS_UnitState::Harvest:
            case KLS_UnitState::Build:
            case KLS_UnitState::AttackMove:
            case KLS_UnitState::Deposit:
            case KLS_UnitState::Patrol:
            case KLS_UnitState::Gather:
                return true;
            default:
                break;
            }
        }

        // Gather cycle transitions.
        if (from == KLS_UnitState::Gather && to == KLS_UnitState::Harvest) return true;
        if (from == KLS_UnitState::Gather && to == KLS_UnitState::Deposit) return true;
        if (from == KLS_UnitState::Harvest && to == KLS_UnitState::Deposit) return true;
        if (from == KLS_UnitState::Deposit && to == KLS_UnitState::Gather)  return true;

        // AttackMove opportunistic engage.
        if (from == KLS_UnitState::AttackMove && to == KLS_UnitState::Attack) return true;

        return false;
    }

    bool KLS_CommandSystem::SetState(KLS_Entity e, KLSC_UnitCommand& cmd,
        KLS_UnitState next, const KLS_UnitOrder& order)
    {
        if (!IsLegalTransition(cmd.m_State, next))
        {
            KLS_WARN("SetState: illegal transition {} -> {} on entity {}",
                (int)cmd.m_State, (int)next, e.getWorldId());
            return false;
        }

        const StateOps& old_ops = k_StateOps[(int)cmd.m_State];
        if (old_ops.m_Exit) old_ops.m_Exit(this, e, cmd);

        cmd.m_State = next;
        cmd.m_HasPendingState = false;
        cmd.m_Done = false;

        const StateOps& new_ops = k_StateOps[(int)next];
        if (new_ops.m_Enter && !new_ops.m_Enter(this, e, cmd, order))
        {
            cmd.m_State = KLS_UnitState::Idle;
            if (k_StateOps[(int)KLS_UnitState::Idle].m_Enter)
                k_StateOps[(int)KLS_UnitState::Idle].m_Enter(this, e, cmd, {});
            m_World->setComponent(e, cmd);
            return false;
        }

        m_World->setComponent(e, cmd);
        return true;
    }

    bool KLS_CommandSystem::PushStack(KLS_Entity e, const KLS_UnitOrder& order, bool clearFirst)
    {
        KLSC_UnitCommandStack stack;
        if (!m_World->getComponent(e, stack)) return false;

        if (clearFirst)
        {
            stack.m_Count = 0;
            InterruptCurrent(e);
        }

        if (stack.m_Count >= KLSC_UnitCommandStack::MAX_DEPTH)
        {
            KLS_WARN("PushStack: stack full for entity {}", e.getWorldId());
            return false;
        }

        for (uint8_t i = stack.m_Count; i > 0; --i)
            stack.m_Pending[i] = stack.m_Pending[i - 1];
        stack.m_Pending[0] = order;
        stack.m_Count++;

        m_World->setComponent(e, stack);
        return true;
    }

    bool KLS_CommandSystem::PushSubStack(KLS_Entity e, const KLS_UnitOrder& order)
    {
        KLSC_UnitCommandStack stack;
        if (!m_World->getComponent(e, stack)) return false;

        if (stack.m_Count >= KLSC_UnitCommandStack::MAX_DEPTH)
        {
            KLS_WARN("PushSubStack: stack full for entity {}", e.getWorldId());
            return false;
        }

        KLS_UnitOrder sub = order;
        sub.m_IsSub = true;

        stack.m_Pending[stack.m_Count++] = sub;
        m_World->setComponent(e, stack);
        return true;
    }

    void KLS_CommandSystem::InterruptCurrent(KLS_Entity e)
    {
        KLSC_UnitCommand cmd;
        if (!m_World->getComponent(e, cmd)) return;
        if (cmd.m_State == KLS_UnitState::Idle) return;

        SetState(e, cmd, KLS_UnitState::Idle);
    }

    bool KLS_CommandSystem::PopStack(KLS_Entity e, KLS_UnitOrder* out)
    {
        KLSC_UnitCommandStack stack;
        if (!m_World->getComponent(e, stack)) return false;
        if (stack.m_Count == 0) return false;
        const KLS_UnitOrder order = stack.m_Pending[--stack.m_Count];
        m_World->setComponent(e, stack);
        if (out) *out = order;
        return true;
    }

    void KLS_CommandSystem::ClearStack(KLS_Entity e)
    {
        KLSC_UnitCommandStack stack;
        if (!m_World->getComponent(e, stack)) return;
        stack.m_Count = 0;
        m_World->setComponent(e, stack);
    }

    void KLS_CommandSystem::Tick(float delta_time)
    {
        ProcessCommands();
        AdvanceCommandStacks();
        UpdateUnits(delta_time);
        UpdateProduction(delta_time);
        SweepDeadEntities();
    }

    void KLS_CommandSystem::ProcessCommands()
    {
        for (const auto& cmd : m_CommandQueue)
        {
            std::visit([this](const auto& payload) { HandleCommand(payload); }, cmd.m_Payload);
        }
        m_CommandQueue.clear();
    }

    void KLS_CommandSystem::AdvanceCommandStacks()
    {
        if (!m_World) return;

        m_World->forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand, KLSC_UnitCommandStack>(
            [this](KLS_Entity e, KLSC_Unit&, KLSC_Transform&, KLSC_UnitCommand& cmd, KLSC_UnitCommandStack& stack)
            {
                if (cmd.m_State != KLS_UnitState::Idle) return;
                if (stack.m_Count == 0) return;

                const KLS_UnitOrder order = stack.m_Pending[--stack.m_Count];
                m_World->setComponent(e, stack);

                BeginOrder(e, cmd, order);
            });
    }

    void KLS_CommandSystem::BeginOrder(KLS_Entity e, KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        switch (order.m_Type)
        {
        case KLS_UnitOrder::Type::Move:
            SetState(e, cmd, KLS_UnitState::Move, order);
            break;

        case KLS_UnitOrder::Type::Attack:
            SetState(e, cmd, KLS_UnitState::Attack, order);
            break;

        case KLS_UnitOrder::Type::Gather:
            SetState(e, cmd, KLS_UnitState::Gather, order);
            break;

        case KLS_UnitOrder::Type::Build:
            SetState(e, cmd, KLS_UnitState::Build, order);
            break;

        case KLS_UnitOrder::Type::Patrol:
            SetState(e, cmd, KLS_UnitState::Patrol, order);
            break;

        case KLS_UnitOrder::Type::AttackMove:
            SetState(e, cmd, KLS_UnitState::AttackMove, order);
            break;

        case KLS_UnitOrder::Type::Stop:
            ClearStack(e);
            SetState(e, cmd, KLS_UnitState::Idle);
            break;
        }
    }

    void KLS_CommandSystem::UpdateUnits(float delta_time)
    {
        if (!m_World) return;

        m_World->forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand>(
            [this, delta_time](KLS_Entity e, KLSC_Unit&, KLSC_Transform&, KLSC_UnitCommand& cmd)
            {
                const StateOps& ops = k_StateOps[(int)cmd.m_State];
                if (ops.m_Update && cmd.m_State != KLS_UnitState::Idle)
                    ops.m_Update(this, e, cmd, delta_time);

                if (cmd.m_HasPendingState)
                {
                    const KLS_UnitState next = cmd.m_PendingState;
                    cmd.m_HasPendingState = false;
                    SetState(e, cmd, next);
                }

                if (cmd.m_Done)
                {
                    if (cmd.m_State == KLS_UnitState::Move)
                    {
                        KLSC_UnitCommandStack stack;
                        if (m_World->getComponent(e, stack) && stack.m_Count > 0 &&
                            stack.m_Pending[stack.m_Count - 1].m_IsSub &&
                            stack.m_Pending[stack.m_Count - 1].m_Type == KLS_UnitOrder::Type::Move)
                        {
                            stack.m_Count--;
                            m_World->setComponent(e, stack);
                        }
                    }
                    SetState(e, cmd, KLS_UnitState::Idle);
                }

                m_World->setComponent(e, cmd);
            });
    }

    float KLS_CommandSystem::SampleTerrainHeight(float x, float z) const
    {
        if (!m_TerrainMgr) return 0.0f;
        KLS::KLS_WorldPos wp(static_cast<int64_t>(x * KLS::COORD_SCALE), 0, static_cast<int64_t>(z * KLS::COORD_SCALE));
        int32_t elevation_mm = 0;
        if (m_TerrainMgr->GetElevation(wp, elevation_mm) == KLS::KLS_TerrainQueryStatus::Available)
            return static_cast<float>(elevation_mm) / 1000.0f;
        return 0.0f;
    }

    bool KLS_CommandSystem::IsSpawnCellBlocked(const KLS::KLS_AABB& box, KLS_Entity ignore_entity) const
    {
        if (!m_World) return false;

        const float min_x = static_cast<float>(box.m_min.m_x) / KLS::COORD_SCALE;
        const float max_x = static_cast<float>(box.m_max.m_x) / KLS::COORD_SCALE;
        const float min_z = static_cast<float>(box.m_min.m_z) / KLS::COORD_SCALE;
        const float max_z = static_cast<float>(box.m_max.m_z) / KLS::COORD_SCALE;

        bool blocked = false;

        m_World->forEach<KLSC_Transform, KLSC_Unit>(
            [&](KLS_Entity e, KLSC_Transform& t, KLSC_Unit&)
            {
                if (blocked || e == ignore_entity) return;
                const float x = t.m_Translation[0];
                const float z = t.m_Translation[2];
                if (x >= min_x && x <= max_x && z >= min_z && z <= max_z)
                    blocked = true;
            });

        return blocked;
    }

    KLS::KLS_WorldPos KLS_CommandSystem::FindNearestFreeApproach(
        const KLS::KLS_WorldPos& desired, int32_t search_radius_cells, KLS_Entity ignore_entity) const
    {
        if (!m_OccupancyMgr) return desired;

        // Probe whether the desired point itself is walkable via nav, not occupancy —
        // occupancy's free-cell search is unreliable and returns garbage on miss.
        const KLS::KLS_WorldPos probe_start = desired;
        const KLS::KLS_WorldPos probe_end(desired.m_x + KLS::COORD_SCALE, 0, desired.m_z);

        // One-cell check: is the desired cell walkable per the nav manager?
        if (m_NavMgr)
        {
            std::vector<KLS::KLS_WorldPos> probe;
            KLS::KLS_MovementProfile dummy{ 1.05f, 5.0f, 1.0f, 5.0f };
            if (m_NavMgr->FindPath(probe_start, probe_end, dummy, probe) == KLS::KLS_PathStatus::Success)
                return desired;   // desired is walkable — use it
        }

        // Desired isn't walkable. Try the occupancy search as a fallback, but
        // only trust the result if a subsequent nav probe confirms it.
        const int64_t wr = KLS::NAV_GRID_CELL_SIZE_UNITS / 2;
        KLS::KLS_AABB footprint;
        footprint.m_min = KLS::KLS_WorldPos(desired.m_x - wr, 0, desired.m_z - wr);
        footprint.m_max = KLS::KLS_WorldPos(desired.m_x + wr, 0, desired.m_z + wr);

        const auto blocked = [this, ignore_entity](const KLS::KLS_AABB& box) -> bool
            {
                return IsSpawnCellBlocked(box, ignore_entity);
            };

        KLS::KLS_WorldPos found;
        if (m_OccupancyMgr->FindNearestFreeCell(footprint, search_radius_cells, found, blocked))
        {
            // Sanity-check the returned point: must be within a reasonable distance
            // of desired (search_radius_cells * cell size + margin).
            const int64_t max_offset = static_cast<int64_t>(search_radius_cells + 2) * KLS::NAV_GRID_CELL_SIZE_UNITS;
            const int64_t dx = std::abs(found.m_x - desired.m_x);
            const int64_t dz = std::abs(found.m_z - desired.m_z);
            if (dx <= max_offset && dz <= max_offset)
                return found;
            KLS_WARN("FindNearestFreeApproach: occupancy returned out-of-range cell "
                "(offset {:.1f}m x {:.1f}m), using desired",
                static_cast<float>(dx) / KLS::COORD_SCALE,
                static_cast<float>(dz) / KLS::COORD_SCALE);
        }

        return desired;
    }

    float KLS_CommandSystem::DistanceMeters(const KLSC_Transform& a, const KLS::KLS_WorldPos& b) const
    {
        const float bx = static_cast<float>(b.m_x) / KLS::COORD_SCALE;
        const float bz = static_cast<float>(b.m_z) / KLS::COORD_SCALE;
        const float dx = a.m_Translation[0] - bx;
        const float dz = a.m_Translation[2] - bz;
        return std::sqrt(dx * dx + dz * dz);
    }

    float KLS_CommandSystem::DistanceMeters(const KLSC_Transform& a, const KLSC_Transform& b) const
    {
        const float dx = a.m_Translation[0] - b.m_Translation[0];
        const float dz = a.m_Translation[2] - b.m_Translation[2];
        return std::sqrt(dx * dx + dz * dz);
    }

    KLS::KLS_WorldPos KLS_CommandSystem::ComputeApproachPoint(
        const KLS::KLS_WorldPos& target_pos,
        float target_half_extent_m,
        const KLSC_Transform& transform,
        float desired_distance_m) const
    {
        const float tx = static_cast<float>(target_pos.m_x) / KLS::COORD_SCALE;
        const float tz = static_cast<float>(target_pos.m_z) / KLS::COORD_SCALE;
        const float ux = transform.m_Translation[0];
        const float uz = transform.m_Translation[2];

        float dx = ux - tx;
        float dz = uz - tz;
        float len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.001f) { dx = 1.0f; dz = 0.0f; len = 1.0f; }
        dx /= len; dz /= len;

        const float stop_dist = target_half_extent_m + desired_distance_m;
        const float ax = tx + dx * stop_dist;
        const float az = tz + dz * stop_dist;

        KLS::KLS_WorldPos out;
        out.m_x = static_cast<int64_t>(ax * KLS::COORD_SCALE);
        out.m_y = 0;
        out.m_z = static_cast<int64_t>(az * KLS::COORD_SCALE);
        return out;
    }

    bool KLS_CommandSystem::PathTo(KLSC_UnitCommand& cmd, const KLSC_Unit& unit, const KLSC_Transform& transform,
        const KLS::KLS_WorldPos& destination)
    {
        if (!m_NavMgr) { KLS_WARN("PathTo: no nav mgr"); return false; }

        const KLS::KLS_WorldPos start(
            static_cast<int64_t>(transform.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(transform.m_Translation[2] * KLS::COORD_SCALE));

        std::vector<KLS::KLS_WorldPos> path;
        const KLS_PathStatus status = m_NavMgr->FindPath(start, destination, unit.m_MoveProfile, path);
        if (status != KLS::KLS_PathStatus::Success)
        {
            KLS_WARN("PathTo: FindPath failed (status={}) from ({:.2f},{:.2f}) to ({:.2f},{:.2f})",
                static_cast<int>(status),
                static_cast<float>(start.m_x) / KLS::COORD_SCALE,
                static_cast<float>(start.m_z) / KLS::COORD_SCALE,
                static_cast<float>(destination.m_x) / KLS::COORD_SCALE,
                static_cast<float>(destination.m_z) / KLS::COORD_SCALE);
            return false;
        }
        if (path.empty())
        {
            KLS_WARN("PathTo: FindPath succeeded but returned empty path from ({:.2f},{:.2f}) to ({:.2f},{:.2f})",
                static_cast<float>(start.m_x) / KLS::COORD_SCALE,
                static_cast<float>(start.m_z) / KLS::COORD_SCALE,
                static_cast<float>(destination.m_x) / KLS::COORD_SCALE,
                static_cast<float>(destination.m_z) / KLS::COORD_SCALE);
            return false;
        }
        if (path.size() == 1)
        {
            // Path of length 1 means start == destination — unit is already there.
            KLS_WARN("PathTo: path length 1 (already at destination)");
            return false;
        }

        if (path.size() > MAX_PATH_WAYPOINTS)
            KLS_WARN("PathTo: path has {} waypoints, exceeding MAX_PATH_WAYPOINTS ({}); truncating.", path.size(), MAX_PATH_WAYPOINTS);

        cmd.m_Destination = destination;
        cmd.m_PathLength = static_cast<uint32_t>(std::min<size_t>(path.size(), MAX_PATH_WAYPOINTS));
        for (uint32_t j = 0; j < cmd.m_PathLength; ++j) cmd.m_Path[j] = path[j];
        cmd.m_CurrentPathIndex = (cmd.m_PathLength > 1) ? 1 : cmd.m_PathLength;
        return true;
    }

    uint8_t KLS_CommandSystem::GetOwnerId(KLS_Entity e) const
    {
        KLSC_PlayerOwner owner;
        if (m_World && m_World->getComponent(e, owner)) return owner.m_PlayerId;
        return 0;
    }

    bool KLS_CommandSystem::IsHostile(KLS_Entity a, KLS_Entity b) const
    {
        if (a == b) return false;
        return GetOwnerId(a) != GetOwnerId(b);
    }

    KLS_Entity KLS_CommandSystem::FindNearestHostile(KLS_Entity self, uint8_t selfOwner, float max_radius_m) const
    {
        if (!m_World) return {};

        KLSC_Transform selfT;
        if (!m_World->getComponent(self, selfT)) return {};

        KLS_Entity best = {};
        float best_dist_sq = max_radius_m * max_radius_m;

        // Hostiles are entities that can be attacked: they have KLSC_Health.
        m_World->forEach<KLSC_Transform, KLSC_Health>(
            [&](KLS_Entity e, KLSC_Transform& t, KLSC_Health&)
            {
                if (e == self) return;
                if (GetOwnerId(e) == selfOwner) return;

                const float dx = t.m_Translation[0] - selfT.m_Translation[0];
                const float dz = t.m_Translation[2] - selfT.m_Translation[2];
                const float d2 = dx * dx + dz * dz;
                if (d2 < best_dist_sq)
                {
                    best_dist_sq = d2;
                    best = e;
                }
            });

        return best;
    }

    void KLS_CommandSystem::WriteBuildingVisualScale(KLSC_Building& b, KLSC_Transform& t, const KLS_BuildingDef& bdef)
    {
        float fraction = 1.0f;
        switch (b.m_BuildState)
        {
        case KLS_BuildingState::Site:
            fraction = k_SiteScaleFraction;
            break;
        case KLS_BuildingState::UnderConstruction:
            fraction = k_ConstructStartFraction
                + (1.0f - k_ConstructStartFraction) * std::clamp(b.m_BuildProgress, 0.0f, 1.0f);
            break;
        case KLS_BuildingState::Constructed:
        default:
            fraction = 1.0f;
            break;
        }

        const float s = bdef.m_ModelScale * fraction;
        t.m_Scale[0] = s;
        t.m_Scale[1] = s;
        t.m_Scale[2] = s;
    }
}