#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <algorithm>
#include <cmath>

namespace KLS
{
    KLS_NavigationManager::KLS_NavigationManager() {}
    KLS_NavigationManager::~KLS_NavigationManager() {}

    void KLS_NavigationManager::Initialize(KLS::core::KLS_Application* app, KLS_TerrainManager* terrain, KLS_ModificationManager* mod_mgr)
    {
        m_app = app;
        m_terrain = terrain;
        m_mod_mgr = mod_mgr;
        if (mod_mgr)
        {
            mod_mgr->RegisterListener(this);
        }
    }

    void KLS_NavigationManager::OnWorldChanged(const KLS_ModificationRecord& record)
    {
        if (record.m_type == KLS_ModificationType::TerrainElevation ||
            record.m_type == KLS_ModificationType::ObstacleAdded ||
            record.m_type == KLS_ModificationType::ObstacleRemoved)
        {
            KLS_RegionCoord min_reg = KLS_WorldPosToRegion(record.m_affected_bounds.m_min);
            KLS_RegionCoord max_reg = KLS_WorldPosToRegion(record.m_affected_bounds.m_max);

            std::lock_guard<std::mutex> lock(m_graph_mutex);
            for (int32_t z = min_reg.m_z; z <= max_reg.m_z; ++z)
            {
                for (int32_t x = min_reg.m_x; x <= max_reg.m_x; ++x)
                {
                    m_dirty_regions.insert(KLS_RegionCoord(x, z));
                }
            }
        }
    }

    bool KLS_NavigationManager::IsWalkable(int32_t cx, int32_t cz, const KLS_MovementProfile& profile) const
    {
        if (!m_terrain) return false;

        KLS_WorldPos pos(cx * NAV_GRID_CELL_SIZE_UNITS, 0, cz * NAV_GRID_CELL_SIZE_UNITS);

        int32_t h_center;
        if (m_terrain->GetElevation(pos, h_center) != KLS_TerrainQueryStatus::Available) return false;

        // Check Occupancy (Navigation Obstacles like Buildings)
        if (m_OccupancyMgr)
        {
            KLS_AABB cell_bounds;
            cell_bounds.m_min = pos;
            cell_bounds.m_max = KLS_WorldPos(pos.m_x + NAV_GRID_CELL_SIZE_UNITS, 0, pos.m_z + NAV_GRID_CELL_SIZE_UNITS);

            if (m_OccupancyMgr->IsOccupied(cell_bounds, KLS_OccupancyCategory::NavigationObstacle, false))
            {
                return false;
            }
        }

        const float cell_size_m = static_cast<float>(NAV_GRID_CELL_SIZE_UNITS) / static_cast<float>(COORD_SCALE);

        const int32_t dx[] = { 0, 0, 1, -1 };
        const int32_t dz[] = { 1, -1, 0, 0 };
        for (int i = 0; i < 4; ++i)
        {
            int32_t h_neighbor;
            KLS_WorldPos n_pos((cx + dx[i]) * NAV_GRID_CELL_SIZE_UNITS, 0, (cz + dz[i]) * NAV_GRID_CELL_SIZE_UNITS);
            if (m_terrain->GetElevation(n_pos, h_neighbor) == KLS_TerrainQueryStatus::Available)
            {
                float diff_m = std::abs(static_cast<float>(h_neighbor - h_center)) / 1000.0f;
                float slope = std::atan2(diff_m, cell_size_m);
                if (slope > profile.m_max_slope_rad) return false;
                if (diff_m > profile.m_max_step_height_m) return false;
            }
        }
        return true;
    }

    float KLS_NavigationManager::GetTraversalCost(int32_t from_x, int32_t from_z, int32_t to_x, int32_t to_z, const KLS_MovementProfile& profile) const
    {
        if (!m_terrain) return 1.0f;

        int32_t h_from, h_to;
        KLS_WorldPos pos_from(from_x * NAV_GRID_CELL_SIZE_UNITS, 0, from_z * NAV_GRID_CELL_SIZE_UNITS);
        KLS_WorldPos pos_to(to_x * NAV_GRID_CELL_SIZE_UNITS, 0, to_z * NAV_GRID_CELL_SIZE_UNITS);

        if (m_terrain->GetElevation(pos_from, h_from) != KLS_TerrainQueryStatus::Available) return 1000.0f;
        if (m_terrain->GetElevation(pos_to, h_to) != KLS_TerrainQueryStatus::Available) return 1000.0f;

        const float cell_size_m = static_cast<float>(NAV_GRID_CELL_SIZE_UNITS) / static_cast<float>(COORD_SCALE);
        float diff_m = std::abs(static_cast<float>(h_to - h_from)) / 1000.0f;
        float slope = std::atan2(diff_m, cell_size_m);

        return profile.m_cost_flat + (slope * profile.m_cost_slope);
    }

    float KLS_NavigationManager::Heuristic(int32_t from_x, int32_t from_z, int32_t to_x, int32_t to_z) const
    {
        return static_cast<float>(std::abs(from_x - to_x) + std::abs(from_z - to_z));
    }

    KLS_PathStatus KLS_NavigationManager::FindLocalPath(
        const KLS_WorldPos& start,
        const KLS_WorldPos& end,
        const KLS_MovementProfile& profile,
        std::vector<KLS_WorldPos>& out_path) const
    {
        out_path.clear();
        if (!m_terrain) return KLS_PathStatus::Failed_UnavailableRegion;

        int32_t start_x = static_cast<int32_t>(KLS_FloorDiv(start.m_x, NAV_GRID_CELL_SIZE_UNITS));
        int32_t start_z = static_cast<int32_t>(KLS_FloorDiv(start.m_z, NAV_GRID_CELL_SIZE_UNITS));
        int32_t end_x = static_cast<int32_t>(KLS_FloorDiv(end.m_x, NAV_GRID_CELL_SIZE_UNITS));
        int32_t end_z = static_cast<int32_t>(KLS_FloorDiv(end.m_z, NAV_GRID_CELL_SIZE_UNITS));

        if (start_x == end_x && start_z == end_z)
        {
            out_path.push_back(end);
            return KLS_PathStatus::Success;
        }

        if (!IsWalkable(start_x, start_z, profile)) return KLS_PathStatus::Failed_InvalidStart;
        if (!IsWalkable(end_x, end_z, profile)) return KLS_PathStatus::Failed_InvalidEnd;

        std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
        std::unordered_map<std::pair<int32_t, int32_t>, float, CellHash> g_scores;
        std::unordered_map<std::pair<int32_t, int32_t>, std::pair<int32_t, int32_t>, CellHash> parents;
        std::unordered_set<std::pair<int32_t, int32_t>, CellHash> closed_set;

        g_scores.reserve(1024);
        parents.reserve(1024);
        closed_set.reserve(1024);

        Node start_node = { start_x, start_z, 0.0f, 0.0f };
        start_node.f = Heuristic(start_x, start_z, end_x, end_z);
        open.push(start_node);
        g_scores[{start_x, start_z}] = 0.0f;

        const int32_t dx[] = { 0, 0, 1, -1, 1, 1, -1, -1 };
        const int32_t dz[] = { 1, -1, 0, 0, 1, -1, 1, -1 };
        const float dist[] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.414f, 1.414f, 1.414f, 1.414f };

        while (!open.empty())
        {
            Node current = open.top();
            open.pop();

            std::pair<int32_t, int32_t> current_cell = { current.x, current.z };

            if (closed_set.find(current_cell) != closed_set.end()) continue;
            closed_set.insert(current_cell);

            if (current.x == end_x && current.z == end_z)
            {
                std::vector<KLS_WorldPos> reversed;
                int32_t cx = current.x;
                int32_t cz = current.z;
                while (cx != -1 && cz != -1)
                {
                    reversed.push_back(KLS_WorldPos(cx * NAV_GRID_CELL_SIZE_UNITS, 0, cz * NAV_GRID_CELL_SIZE_UNITS));
                    auto parent_it = parents.find({ cx, cz });
                    if (parent_it == parents.end()) break;
                    cx = parent_it->second.first;
                    cz = parent_it->second.second;
                }
                std::reverse(reversed.begin(), reversed.end());
                out_path = reversed;
                out_path.push_back(end);
                return KLS_PathStatus::Success;
            }

            for (int i = 0; i < 8; ++i)
            {
                int32_t nx = current.x + dx[i];
                int32_t nz = current.z + dz[i];

                if (i >= 4)
                {
                    if (!IsWalkable(current.x + dx[i], current.z, profile)) continue;
                    if (!IsWalkable(current.x, current.z + dz[i], profile)) continue;
                }

                if (!IsWalkable(nx, nz, profile)) continue;
                if (closed_set.find({ nx, nz }) != closed_set.end()) continue;

                float move_cost = GetTraversalCost(current.x, current.z, nx, nz, profile) * dist[i];
                float tentative_g = current.g + move_cost;

                auto it = g_scores.find({ nx, nz });
                if (it != g_scores.end() && tentative_g >= it->second) continue;

                g_scores[{nx, nz}] = tentative_g;
                parents[{nx, nz}] = { current.x, current.z };

                Node neighbor = { nx, nz, tentative_g, tentative_g + Heuristic(nx, nz, end_x, end_z) };
                open.push(neighbor);
            }
        }

        return KLS_PathStatus::Failed_NoPath;
    }

    void KLS_NavigationManager::RebuildRegionGraph(const KLS_RegionCoord& region)
    {
        KLS_MovementProfile graph_profile;
        graph_profile.m_max_slope_rad = 1.2f;
        graph_profile.m_max_step_height_m = 8.0f;
        graph_profile.m_cost_flat = 1.0f;
        graph_profile.m_cost_slope = 5.0f;

        std::vector<KLS_NavPortal> portals;
        const int32_t cells_per_region = REGION_SIZE_METERS;

        auto CheckBorder = [&](const KLS_RegionCoord& neighbor, int32_t offset_x, int32_t offset_z, bool is_vertical, bool is_positive) {
            int32_t consecutive = 0;
            int32_t start_idx = -1;

            for (int32_t i = 0; i < cells_per_region; ++i)
            {
                int32_t cx = is_vertical ? offset_x : (offset_x + i);
                int32_t cz = is_vertical ? (offset_z + i) : offset_z;

                if (IsWalkable(cx, cz, graph_profile) && IsWalkable(cx + (is_vertical ? (is_positive ? 1 : -1) : 0), cz + (is_vertical ? 0 : (is_positive ? 1 : -1)), graph_profile))
                {
                    if (consecutive == 0) start_idx = i;
                    consecutive++;
                }
                else
                {
                    if (consecutive > 0)
                    {
                        int32_t mid = start_idx + (consecutive / 2);
                        int32_t mx = is_vertical ? offset_x : (offset_x + mid);
                        int32_t mz = is_vertical ? (offset_z + mid) : offset_z;

                        KLS_NavPortal portal;
                        portal.m_region_a = region;
                        portal.m_region_b = neighbor;
                        portal.m_entry_a = KLS_WorldPos(mx * NAV_GRID_CELL_SIZE_UNITS, 0, mz * NAV_GRID_CELL_SIZE_UNITS);
                        portal.m_entry_b = KLS_WorldPos(portal.m_entry_a.m_x + (is_vertical ? (is_positive ? NAV_GRID_CELL_SIZE_UNITS : -NAV_GRID_CELL_SIZE_UNITS) : 0), 0,
                            portal.m_entry_a.m_z + (is_vertical ? 0 : (is_positive ? NAV_GRID_CELL_SIZE_UNITS : -NAV_GRID_CELL_SIZE_UNITS)));
                        portals.push_back(portal);
                        consecutive = 0;
                    }
                }
            }

            if (consecutive > 0)
            {
                int32_t mid = start_idx + (consecutive / 2);
                int32_t mx = is_vertical ? offset_x : (offset_x + mid);
                int32_t mz = is_vertical ? (offset_z + mid) : offset_z;

                KLS_NavPortal portal;
                portal.m_region_a = region;
                portal.m_region_b = neighbor;
                portal.m_entry_a = KLS_WorldPos(mx * NAV_GRID_CELL_SIZE_UNITS, 0, mz * NAV_GRID_CELL_SIZE_UNITS);
                portal.m_entry_b = KLS_WorldPos(portal.m_entry_a.m_x + (is_vertical ? (is_positive ? NAV_GRID_CELL_SIZE_UNITS : -NAV_GRID_CELL_SIZE_UNITS) : 0), 0,
                    portal.m_entry_a.m_z + (is_vertical ? 0 : (is_positive ? NAV_GRID_CELL_SIZE_UNITS : -NAV_GRID_CELL_SIZE_UNITS)));
                portals.push_back(portal);
            }
            };

        int32_t base_x = region.m_x * cells_per_region;
        int32_t base_z = region.m_z * cells_per_region;

        CheckBorder(KLS_RegionCoord(region.m_x + 1, region.m_z), base_x + cells_per_region, base_z, true, true);
        CheckBorder(KLS_RegionCoord(region.m_x - 1, region.m_z), base_x - 1, base_z, true, false);
        CheckBorder(KLS_RegionCoord(region.m_x, region.m_z + 1), base_x, base_z + cells_per_region, false, true);
        CheckBorder(KLS_RegionCoord(region.m_x, region.m_z - 1), base_x, base_z - 1, false, false);

        m_portals[region] = portals;
    }

    void KLS_NavigationManager::RebuildDirtyRegions()
    {
        std::lock_guard<std::mutex> lock(m_graph_mutex);
        for (const auto& region : m_dirty_regions)
        {
            RebuildRegionGraph(region);
        }
        m_dirty_regions.clear();
    }

    std::vector<KLS_WorldPos> KLS_NavigationManager::FindRegionRoute(
        const KLS_RegionCoord& start_reg,
        const KLS_RegionCoord& end_reg,
        const KLS_WorldPos& start,
        const KLS_WorldPos& end,
        const KLS_MovementProfile& profile)
    {
        struct RegionNode {
            KLS_RegionCoord reg;
            float g;
            float f;
            KLS_WorldPos entry_pos;
            KLS_RegionCoord parent;
            bool operator>(const RegionNode& other) const { return f > other.f; }
        };

        auto RegionHash = [](const KLS_RegionCoord& c) {
            return (static_cast<std::size_t>(c.m_x) << 32) | static_cast<uint32_t>(c.m_z);
            };

        auto RegionHeuristic = [&](const KLS_RegionCoord& a, const KLS_RegionCoord& b) {
            float dx = static_cast<float>(a.m_x - b.m_x);
            float dz = static_cast<float>(a.m_z - b.m_z);
            return std::sqrt(dx * dx + dz * dz) * REGION_SIZE_METERS;
            };

        std::priority_queue<RegionNode, std::vector<RegionNode>, std::greater<RegionNode>> open;
        std::unordered_map<KLS_RegionCoord, float, decltype(RegionHash)> g_scores(0, RegionHash);
        std::unordered_map<KLS_RegionCoord, std::pair<KLS_RegionCoord, KLS_WorldPos>, decltype(RegionHash)> parents(0, RegionHash);
        std::unordered_set<KLS_RegionCoord, decltype(RegionHash)> closed_set(0, RegionHash);

        RegionNode start_node = { start_reg, 0.0f, 0.0f, start, KLS_RegionCoord(-9999, -9999) };
        start_node.f = RegionHeuristic(start_reg, end_reg);
        open.push(start_node);
        g_scores[start_reg] = 0.0f;

        bool found = false;
        KLS_WorldPos final_entry = end;

        while (!open.empty())
        {
            RegionNode current = open.top();
            open.pop();

            if (closed_set.find(current.reg) != closed_set.end()) continue;
            closed_set.insert(current.reg);

            if (current.reg == end_reg)
            {
                found = true;
                final_entry = current.entry_pos;
                break;
            }

            if (m_portals.find(current.reg) == m_portals.end())
            {
                RebuildRegionGraph(current.reg);
            }

            auto it = m_portals.find(current.reg);
            if (it != m_portals.end())
            {
                for (const auto& portal : it->second)
                {
                    KLS_RegionCoord neighbor = portal.m_region_b;
                    if (closed_set.find(neighbor) != closed_set.end()) continue;

                    if (m_portals.find(neighbor) == m_portals.end())
                    {
                        RebuildRegionGraph(neighbor);
                    }

                    float move_cost = RegionHeuristic(current.reg, neighbor);
                    float dx = static_cast<float>(portal.m_entry_a.m_x - current.entry_pos.m_x) / COORD_SCALE;
                    float dz = static_cast<float>(portal.m_entry_a.m_z - current.entry_pos.m_z) / COORD_SCALE;
                    move_cost = std::sqrt(dx * dx + dz * dz);

                    float tentative_g = current.g + move_cost;

                    auto git = g_scores.find(neighbor);
                    if (git != g_scores.end() && tentative_g >= git->second) continue;

                    g_scores[neighbor] = tentative_g;
                    parents[neighbor] = { current.reg, portal.m_entry_a };

                    RegionNode next = { neighbor, tentative_g, tentative_g + RegionHeuristic(neighbor, end_reg), portal.m_entry_b, current.reg };
                    open.push(next);
                }
            }
        }

        std::vector<KLS_WorldPos> region_waypoints;
        if (found)
        {
            KLS_RegionCoord curr = end_reg;
            region_waypoints.push_back(final_entry);

            while (curr != start_reg)
            {
                auto it = parents.find(curr);
                if (it == parents.end()) break;
                curr = it->second.first;
                region_waypoints.push_back(it->second.second);
            }
            std::reverse(region_waypoints.begin(), region_waypoints.end());
        }

        return region_waypoints;
    }

    KLS_PathStatus KLS_NavigationManager::FindPath(
        const KLS_WorldPos& start,
        const KLS_WorldPos& end,
        const KLS_MovementProfile& profile,
        std::vector<KLS_WorldPos>& out_path)
    {
        out_path.clear();

        RebuildDirtyRegions();

        KLS_RegionCoord start_reg = KLS_WorldPosToRegion(start);
        KLS_RegionCoord end_reg = KLS_WorldPosToRegion(end);

        if (start_reg == end_reg)
        {
            return FindLocalPath(start, end, profile, out_path);
        }

        std::vector<KLS_WorldPos> region_waypoints;
        {
            std::lock_guard<std::mutex> lock(m_graph_mutex);
            region_waypoints = FindRegionRoute(start_reg, end_reg, start, end, profile);
        }

        if (region_waypoints.empty())
        {
            return KLS_PathStatus::Failed_NoPath;
        }

        KLS_WorldPos current_pos = start;
        for (const auto& waypoint : region_waypoints)
        {
            std::vector<KLS_WorldPos> local_path;
            KLS_PathStatus status = FindLocalPath(current_pos, waypoint, profile, local_path);

            if (status != KLS_PathStatus::Success)
            {
                return status;
            }

            if (out_path.empty())
            {
                out_path.insert(out_path.end(), local_path.begin(), local_path.end());
            }
            else
            {
                out_path.insert(out_path.end(), local_path.begin() + 1, local_path.end());
            }

            current_pos = waypoint;
        }

        std::vector<KLS_WorldPos> final_path;
        KLS_PathStatus status = FindLocalPath(current_pos, end, profile, final_path);
        if (status != KLS_PathStatus::Success) return status;

        out_path.insert(out_path.end(), final_path.begin() + 1, final_path.end());

        return KLS_PathStatus::Success;
    }
}