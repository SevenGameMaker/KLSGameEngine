#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Grid.h>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <functional>

namespace KLS
{
    enum class KLS_OccupancyCategory : uint8_t
    {
        Persistent = 0,
        Reservation = 1,
        NavigationObstacle = 2,
        RestrictedArea = 3
    };

    struct KLS_OccupancyRecord
    {
        uint64_t m_reservation_id;
        KLS_EntityHandle m_owner;
        KLS_AABB m_bounds;
        KLS_OccupancyCategory m_category;
        uint64_t m_creation_tick;
        uint64_t m_expiration_tick;
        uint32_t m_version;
    };

    class KLS_OccupancyManager
    {
    public:
        KLS_OccupancyManager(const KLS_Grid& grid);
        ~KLS_OccupancyManager();

        // Builds an AABB covering exactly the requested number of grid cells. The
        // entity position selects the anchor cell; even footprints extend toward +X/+Z.
        KLS_AABB MakeFootprintBounds(const KLS_WorldPos& anchor, int32_t cells_x, int32_t cells_z) const;
        uint64_t Reserve(KLS_EntityHandle owner, const KLS_AABB& bounds, uint64_t current_tick, uint64_t duration_ticks = 0, KLS_OccupancyCategory category = KLS_OccupancyCategory::Reservation);

        void Release(uint64_t reservation_id);
        void UpdateFootprint(uint64_t reservation_id, const KLS_AABB& new_bounds);

        bool IsOccupied(const KLS_AABB& bounds, KLS_OccupancyCategory filter_category, bool check_reservations) const;
        void QueryOverlapping(const KLS_AABB& bounds, std::vector<KLS_OccupancyRecord>& out_records) const;

        // Spiral search for the nearest cell where 'desired_footprint' does not overlap any occupancy
        // record (checked as NavigationObstacle + Reservation) and 'is_extra_blocked' returns false.
        // Returns true and fills out_center on success; false if no free cell within max_search_radius_cells.
        bool FindNearestFreeCell(
            const KLS_AABB& desired_footprint,
            int32_t max_search_radius_cells,
            KLS_WorldPos& out_center,
            const std::function<bool(const KLS_AABB&)>& is_extra_blocked = {}) const;

    private:
        struct CellHash {
            std::size_t operator()(const KLS_GridCell& c) const {
                return (static_cast<std::size_t>(c.m_x) << 32) | static_cast<uint32_t>(c.m_z);
            }
        };

        KLS_Grid m_grid;
        mutable std::mutex m_mutex;
        uint64_t m_next_reservation_id;

        std::unordered_map<KLS_GridCell, std::vector<KLS_OccupancyRecord>, CellHash> m_grid_cells;
        std::unordered_map<uint64_t, std::vector<KLS_GridCell>> m_reservation_cells;

        bool CheckAABBOverlap(const KLS_AABB& a, const KLS_AABB& b) const;
        void GetCoveredCells(const KLS_AABB& bounds, std::vector<KLS_GridCell>& out_cells) const;
        void InsertRecord(const KLS_OccupancyRecord& record);
        void RemoveRecord(uint64_t reservation_id);
    };
}
