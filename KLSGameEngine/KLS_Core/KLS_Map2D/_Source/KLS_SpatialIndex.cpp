#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_SpatialIndex.h>
#include <algorithm>

namespace KLS
{
    KLS_DynamicSpatialIndex::KLS_DynamicSpatialIndex(KLS_Grid grid, int32_t grid_width_cells, int32_t grid_height_cells, int32_t origin_cell_x, int32_t origin_cell_z)
        : m_grid(grid), m_width(grid_width_cells), m_height(grid_height_cells), m_origin_x(origin_cell_x), m_origin_z(origin_cell_z)
    {
        m_cells.resize(static_cast<size_t>(m_width) * m_height);
        m_entries.resize(100000); // Pre-allocate for 100k entities
        m_scratch_cells.reserve(256);
    }

    KLS_DynamicSpatialIndex::~KLS_DynamicSpatialIndex() {}

    int32_t KLS_DynamicSpatialIndex::GetCellIndex(int32_t cx, int32_t cz) const
    {
        int32_t local_x = cx - m_origin_x;
        int32_t local_z = cz - m_origin_z;
        if (local_x < 0 || local_x >= m_width || local_z < 0 || local_z >= m_height)
            return -1;
        return local_z * m_width + local_x;
    }

    void KLS_DynamicSpatialIndex::GetCoveredCells(const KLS_AABB& bounds, std::vector<int32_t>& out_cells) const
    {
        out_cells.clear();
        int32_t min_x, min_z, max_x, max_z;
        m_grid.WorldToCell(bounds.m_min, min_x, min_z);
        m_grid.WorldToCell(bounds.m_max, max_x, max_z);

        for (int32_t z = min_z; z <= max_z; ++z)
        {
            for (int32_t x = min_x; x <= max_x; ++x)
            {
                int32_t idx = GetCellIndex(x, z);
                if (idx != -1) out_cells.push_back(idx);
            }
        }
    }

    void KLS_DynamicSpatialIndex::Insert(KLS_EntityHandle entity, const KLS_AABB& bounds)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (entity.m_index >= m_entries.size())
        {
            m_entries.resize(entity.m_index + 1);
        }

        auto& entry = m_entries[entity.m_index];
        entry.m_bounds = bounds;
        GetCoveredCells(bounds, entry.m_cell_indices);

        for (int32_t idx : entry.m_cell_indices)
        {
            m_cells[idx].m_entities.push_back(entity);
        }
    }

    void KLS_DynamicSpatialIndex::Remove(KLS_EntityHandle entity)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (entity.m_index >= m_entries.size()) return;

        auto& entry = m_entries[entity.m_index];
        for (int32_t idx : entry.m_cell_indices)
        {
            auto& vec = m_cells[idx].m_entities;
            auto it = std::find(vec.begin(), vec.end(), entity);
            if (it != vec.end())
            {
                *it = vec.back(); // Swap-remove for O(1)
                vec.pop_back();
            }
        }
        entry.m_cell_indices.clear();
    }

    void KLS_DynamicSpatialIndex::Update(KLS_EntityHandle entity, const KLS_AABB& new_bounds)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (entity.m_index >= m_entries.size()) return;

        auto& entry = m_entries[entity.m_index];

        // Compute new cell coverage
        m_scratch_cells.clear();
        GetCoveredCells(new_bounds, m_scratch_cells);

        // If coverage is unchanged, just update the AABB
        if (m_scratch_cells == entry.m_cell_indices)
        {
            entry.m_bounds = new_bounds;
            return;
        }

        // Remove from old cells
        for (int32_t idx : entry.m_cell_indices)
        {
            auto& vec = m_cells[idx].m_entities;
            auto it = std::find(vec.begin(), vec.end(), entity);
            if (it != vec.end())
            {
                *it = vec.back();
                vec.pop_back();
            }
        }

        // Update and re-insert
        entry.m_bounds = new_bounds;
        entry.m_cell_indices = m_scratch_cells;

        for (int32_t idx : entry.m_cell_indices)
        {
            m_cells[idx].m_entities.push_back(entity);
        }
    }

    void KLS_DynamicSpatialIndex::QueryAABB(const KLS_AABB& query_bounds, std::vector<KLS_EntityHandle>& out_results) const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        out_results.clear();

        int32_t min_x, min_z, max_x, max_z;
        m_grid.WorldToCell(query_bounds.m_min, min_x, min_z);
        m_grid.WorldToCell(query_bounds.m_max, max_x, max_z);

        // Simple deduplication with a visited set (per-query)
        std::vector<uint32_t> visited;
        visited.reserve(256);

        for (int32_t z = min_z; z <= max_z; ++z)
        {
            for (int32_t x = min_x; x <= max_x; ++x)
            {
                int32_t idx = GetCellIndex(x, z);
                if (idx == -1) continue;

                for (KLS_EntityHandle ent : m_cells[idx].m_entities)
                {
                    if (std::find(visited.begin(), visited.end(), ent.m_index) == visited.end())
                    {
                        visited.push_back(ent.m_index);
                        const KLS_AABB& eb = m_entries[ent.m_index].m_bounds;
                        if (eb.m_min.m_x <= query_bounds.m_max.m_x && eb.m_max.m_x >= query_bounds.m_min.m_x &&
                            eb.m_min.m_z <= query_bounds.m_max.m_z && eb.m_max.m_z >= query_bounds.m_min.m_z)
                        {
                            out_results.push_back(ent);
                        }
                    }
                }
            }
        }
    }
}