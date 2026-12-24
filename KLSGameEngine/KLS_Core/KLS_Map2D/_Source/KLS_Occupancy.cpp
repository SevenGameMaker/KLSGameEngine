#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <algorithm>

namespace KLS
{
    KLS_OccupancyManager::KLS_OccupancyManager(const KLS_Grid& grid)
        : m_grid(grid), m_next_reservation_id(1)
    {}

    KLS_OccupancyManager::~KLS_OccupancyManager() {}

    KLS_AABB KLS_OccupancyManager::MakeFootprintBounds(const KLS_WorldPos& anchor, int32_t cells_x, int32_t cells_z) const
    {
        cells_x = (std::max)(cells_x, 1);
        cells_z = (std::max)(cells_z, 1);

        int32_t anchor_x = 0, anchor_z = 0;
        m_grid.WorldToCell(anchor, anchor_x, anchor_z);
        // The anchor is the snapped world-space center used by the placement
        // preview. Even-sized footprints must extend equally around that
        // anchor (e.g. 8 cells => anchor - 4 through anchor + 4), rather than
        // being biased one cell toward the positive axis.
        const int32_t min_cell_x = anchor_x - cells_x / 2;
        const int32_t min_cell_z = anchor_z - cells_z / 2;

        KLS_WorldPos min_world, ignored_max;
        m_grid.CellToWorld(min_cell_x, min_cell_z, min_world, ignored_max);

        KLS_AABB bounds;
        bounds.m_min = min_world;
        bounds.m_max = KLS_WorldPos(
            min_world.m_x + static_cast<int64_t>(cells_x) * m_grid.GetCellWidth() - 1,
            0,
            min_world.m_z + static_cast<int64_t>(cells_z) * m_grid.GetCellDepth() - 1);
        return bounds;
    }

    bool KLS_OccupancyManager::CheckAABBOverlap(const KLS_AABB& a, const KLS_AABB& b) const
    {
        // AABBs that only meet at a cell boundary do not overlap. The occupancy
        // grid uses half-open cell ranges, so counting touching edges here would
        // visually and logically mark the neighboring cells as occupied as well.
        return (a.m_min.m_x < b.m_max.m_x && a.m_max.m_x > b.m_min.m_x &&
            a.m_min.m_z < b.m_max.m_z && a.m_max.m_z > b.m_min.m_z);
    }

    void KLS_OccupancyManager::GetCoveredCells(const KLS_AABB& bounds, std::vector<KLS_GridCell>& out_cells) const
    {
        out_cells.clear();
        int32_t min_x, min_z, max_x, max_z;
        m_grid.WorldToCell(bounds.m_min, min_x, min_z);
        m_grid.WorldToCell(bounds.m_max, max_x, max_z);

        for (int32_t z = min_z; z <= max_z; ++z)
        {
            for (int32_t x = min_x; x <= max_x; ++x)
            {
                out_cells.push_back({ x, z });
            }
        }
    }

    void KLS_OccupancyManager::InsertRecord(const KLS_OccupancyRecord& record)
    {
        std::vector<KLS_GridCell> cells;
        GetCoveredCells(record.m_bounds, cells);

        for (const auto& cell : cells)
        {
            m_grid_cells[cell].push_back(record);
        }
        m_reservation_cells[record.m_reservation_id] = cells;
    }

    void KLS_OccupancyManager::RemoveRecord(uint64_t reservation_id)
    {
        auto it = m_reservation_cells.find(reservation_id);
        if (it == m_reservation_cells.end()) return;

        for (const auto& cell : it->second)
        {
            auto cell_it = m_grid_cells.find(cell);
            if (cell_it != m_grid_cells.end())
            {
                auto& records = cell_it->second;
                records.erase(
                    std::remove_if(records.begin(), records.end(),
                        [reservation_id](const KLS_OccupancyRecord& r) { return r.m_reservation_id == reservation_id; }),
                    records.end()
                );
                if (records.empty()) m_grid_cells.erase(cell_it);
            }
        }
        m_reservation_cells.erase(it);
    }

    uint64_t KLS_OccupancyManager::Reserve(KLS_EntityHandle owner, const KLS_AABB& bounds, uint64_t current_tick, uint64_t duration_ticks, KLS_OccupancyCategory category)
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        std::vector<KLS_GridCell> cells;
        GetCoveredCells(bounds, cells);

        for (const auto& cell : cells)
        {
            auto it = m_grid_cells.find(cell);
            if (it != m_grid_cells.end())
            {
                for (const auto& rec : it->second)
                {
                    if (rec.m_category == KLS_OccupancyCategory::Persistent ||
                        rec.m_category == KLS_OccupancyCategory::Reservation)
                    {
                        if (CheckAABBOverlap(bounds, rec.m_bounds))
                        {
                            return 0;
                        }
                    }
                }
            }
        }

        KLS_OccupancyRecord new_rec;
        new_rec.m_reservation_id = m_next_reservation_id++;
        new_rec.m_owner = owner;
        new_rec.m_bounds = bounds;
        new_rec.m_category = category;
        new_rec.m_creation_tick = current_tick;
        new_rec.m_expiration_tick = duration_ticks > 0 ? current_tick + duration_ticks : 0;
        new_rec.m_version = 1;

        InsertRecord(new_rec);
        return new_rec.m_reservation_id;
    }

    void KLS_OccupancyManager::Release(uint64_t reservation_id)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        RemoveRecord(reservation_id);
    }

    void KLS_OccupancyManager::UpdateFootprint(uint64_t reservation_id, const KLS_AABB& new_bounds)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_reservation_cells.find(reservation_id);
        if (it == m_reservation_cells.end()) return;

        if (!it->second.empty())
        {
            auto& records = m_grid_cells[it->second[0]];
            for (auto& rec : records)
            {
                if (rec.m_reservation_id == reservation_id)
                {
                    KLS_OccupancyRecord updated = rec;
                    updated.m_bounds = new_bounds;
                    updated.m_version++;
                    RemoveRecord(reservation_id);
                    InsertRecord(updated);
                    return;
                }
            }
        }
    }

    bool KLS_OccupancyManager::IsOccupied(const KLS_AABB& bounds, KLS_OccupancyCategory filter_category, bool check_reservations) const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::vector<KLS_GridCell> cells;
        GetCoveredCells(bounds, cells);

        for (const auto& cell : cells)
        {
            auto it = m_grid_cells.find(cell);
            if (it != m_grid_cells.end())
            {
                for (const auto& rec : it->second)
                {
                    if (rec.m_category == filter_category ||
                        (check_reservations && rec.m_category == KLS_OccupancyCategory::Reservation))
                    {
                        if (CheckAABBOverlap(bounds, rec.m_bounds))
                        {
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    }

    void KLS_OccupancyManager::QueryOverlapping(const KLS_AABB& bounds, std::vector<KLS_OccupancyRecord>& out_records) const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        out_records.clear();
        std::vector<KLS_GridCell> cells;
        GetCoveredCells(bounds, cells);
        std::vector<uint64_t> visited;

        for (const auto& cell : cells)
        {
            auto it = m_grid_cells.find(cell);
            if (it != m_grid_cells.end())
            {
                for (const auto& rec : it->second)
                {
                    if (std::find(visited.begin(), visited.end(), rec.m_reservation_id) == visited.end())
                    {
                        visited.push_back(rec.m_reservation_id);
                        if (CheckAABBOverlap(bounds, rec.m_bounds))
                        {
                            out_records.push_back(rec);
                        }
                    }
                }
            }
        }
    }

    bool KLS_OccupancyManager::FindNearestFreeCell(
        const KLS_AABB& desired_footprint,
        int32_t max_search_radius_cells,
        KLS_WorldPos& out_center,
        const std::function<bool(const KLS_AABB&)>& is_extra_blocked) const
    {
        const int64_t center_x = (desired_footprint.m_min.m_x + desired_footprint.m_max.m_x) / 2;
        const int64_t center_z = (desired_footprint.m_min.m_z + desired_footprint.m_max.m_z) / 2;
        const int64_t half_x = (desired_footprint.m_max.m_x - desired_footprint.m_min.m_x) / 2;
        const int64_t half_z = (desired_footprint.m_max.m_z - desired_footprint.m_min.m_z) / 2;

        int32_t center_cx = 0, center_cz = 0;
        m_grid.WorldToCell(KLS_WorldPos(center_x, 0, center_z), center_cx, center_cz);

        KLS_INFO("FindNearestFreeCell: center_x={} center_z={} half_x={} half_z={} cell_w={} cell_d={}",
            center_x, center_z, half_x, half_z, m_grid.GetCellWidth(), m_grid.GetCellDepth());

        const int64_t cell_w = m_grid.GetCellWidth();
        const int64_t cell_d = m_grid.GetCellDepth();

        std::lock_guard<std::mutex> lock(m_mutex);

        for (int32_t r = 0; r <= max_search_radius_cells; ++r)
        {
            for (int32_t dz = -r; dz <= r; ++dz)
            {
                for (int32_t dx = -r; dx <= r; ++dx)
                {
                    if (std::max(std::abs(dx), std::abs(dz)) != r) continue;

                    int32_t cx = center_cx + dx;
                    int32_t cz = center_cz + dz;

                    // Compute the cell center inline — do not rely on KLS_Grid::CellCenter,
                    // whose units don't match the coordinate scale used here.
                    KLS_WorldPos cell_center;
                    cell_center.m_x = static_cast<int64_t>(cx) * cell_w + (cell_w / 2);
                    cell_center.m_y = 0;
                    cell_center.m_z = static_cast<int64_t>(cz) * cell_d + (cell_d / 2);

                    KLS_AABB candidate;
                    candidate.m_min = KLS_WorldPos(cell_center.m_x - half_x, 0, cell_center.m_z - half_z);
                    candidate.m_max = KLS_WorldPos(cell_center.m_x + half_x, 0, cell_center.m_z + half_z);

                    bool blocked = false;
                    std::vector<KLS_GridCell> footprint_cells;
                    GetCoveredCells(candidate, footprint_cells);
                    for (const auto& fc : footprint_cells)
                    {
                        auto it = m_grid_cells.find(fc);
                        if (it == m_grid_cells.end()) continue;
                        for (const auto& rec : it->second)
                        {
                            if (rec.m_category == KLS_OccupancyCategory::NavigationObstacle ||
                                rec.m_category == KLS_OccupancyCategory::Reservation)
                            {
                                if (CheckAABBOverlap(candidate, rec.m_bounds))
                                {
                                    blocked = true;
                                    break;
                                }
                            }
                        }
                        if (blocked) break;
                    }
                    if (blocked) continue;

                    if (is_extra_blocked && is_extra_blocked(candidate)) continue;

                    out_center = KLS_WorldPos(cell_center.m_x, 0, cell_center.m_z);
                    return true;
                }
            }
        }

        return false;
    }

}
