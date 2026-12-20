#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h> // <-- Added include

#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/_Include/KLS_Application.h>

#include <vector>
#include <queue>
#include <unordered_map>
#include <unordered_set>

namespace KLS
{
    enum class KLS_PathStatus
    {
        Success,
        Failed_NoPath,
        Failed_UnavailableRegion,
        Failed_InvalidStart,
        Failed_InvalidEnd,
        Cancelled
    };

    // Why a 1 m nav cell cannot be entered. None = walkable.
    // Returned by KLS_NavigationManager::EvaluateCell so debug overlays and the
    // pathfinder can never disagree about a cell.
    enum class KLS_NavBlock : uint8_t
    {
        None = 0,
        TerrainUnavailable,
        Occupied,
        TooSteep
    };

    struct KLS_MovementProfile
    {
        float m_max_slope_rad;
        float m_max_step_height_m;
        float m_cost_flat;
        float m_cost_slope;
    };

    // Missing struct restored
    struct KLS_NavPortal
    {
        KLS_RegionCoord m_region_a;
        KLS_RegionCoord m_region_b;
        KLS_WorldPos m_entry_a;
        KLS_WorldPos m_entry_b;
    };

    class KLS_NavigationManager : public KLSI_WorldChangeListener
    {
    public:
        KLS_NavigationManager();
        ~KLS_NavigationManager();

        void Initialize(KLS::core::KLS_Application* app, KLS_TerrainManager* terrain, KLS_ModificationManager* mod_mgr);
        void SetOccupancyManager(KLS_OccupancyManager* occ) { m_OccupancyMgr = occ; } // <-- Added

        KLS_PathStatus FindPath(
            const KLS_WorldPos& start,
            const KLS_WorldPos& end,
            const KLS_MovementProfile& profile,
            std::vector<KLS_WorldPos>& out_path);

        // Reports why a 1 m nav cell is blocked (or None if walkable). This is the
        // single walkability rule: the pathfinder uses it via IsWalkable, and debug
        // overlays / free-cell searches should use it too.
        KLS_NavBlock EvaluateCell(int32_t cx, int32_t cz, const KLS_MovementProfile& profile) const;

        bool IsWalkable(int32_t cx, int32_t cz, const KLS_MovementProfile& profile) const
        {
            return EvaluateCell(cx, cz, profile) == KLS_NavBlock::None;
        }

        void OnWorldChanged(const KLS_ModificationRecord& record) override;

    private:
        KLS::core::KLS_Application* m_app = nullptr;
        KLS_TerrainManager* m_terrain = nullptr;
        KLS_ModificationManager* m_mod_mgr = nullptr;
        KLS_OccupancyManager* m_OccupancyMgr = nullptr; // <-- Added

        std::mutex m_graph_mutex;
        std::unordered_map<KLS_RegionCoord, std::vector<KLS_NavPortal>> m_portals;
        std::unordered_set<KLS_RegionCoord> m_dirty_regions;

        struct Node
        {
            int32_t x, z;
            float g;
            float f;
            bool operator>(const Node& other) const { return f > other.f; }
        };

        struct CellHash {
            std::size_t operator()(const std::pair<int32_t, int32_t>& p) const {
                return (static_cast<std::size_t>(p.first) << 32) | static_cast<uint32_t>(p.second);
            }
        };

        float GetTraversalCost(int32_t from_x, int32_t from_z, int32_t to_x, int32_t to_z, const KLS_MovementProfile& profile) const;
        float Heuristic(int32_t from_x, int32_t from_z, int32_t to_x, int32_t to_z) const;

        KLS_PathStatus FindLocalPath(
            const KLS_WorldPos& start,
            const KLS_WorldPos& end,
            const KLS_MovementProfile& profile,
            std::vector<KLS_WorldPos>& out_path) const;

        void RebuildRegionGraph(const KLS_RegionCoord& region);
        void RebuildDirtyRegions();
        std::vector<KLS_WorldPos> FindRegionRoute(
            const KLS_RegionCoord& start_reg,
            const KLS_RegionCoord& end_reg,
            const KLS_WorldPos& start,
            const KLS_WorldPos& end,
            const KLS_MovementProfile& profile);
    };
}