#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Grid.h>
#include <vector>
#include <mutex>

namespace KLS
{
    struct KLS_SpatialEntry
    {
        KLS_EntityHandle m_entity;
        KLS_AABB m_bounds;
    };

    class KLS_DynamicSpatialIndex
    {
    public:
        KLS_DynamicSpatialIndex(KLS_Grid grid, int32_t grid_width_cells, int32_t grid_height_cells, int32_t origin_cell_x, int32_t origin_cell_z);
        ~KLS_DynamicSpatialIndex();

        void Insert(KLS_EntityHandle entity, const KLS_AABB& bounds);
        void Remove(KLS_EntityHandle entity);
        void Update(KLS_EntityHandle entity, const KLS_AABB& new_bounds);

        void QueryAABB(const KLS_AABB& query_bounds, std::vector<KLS_EntityHandle>& out_results) const;

    private:
        struct EntryData {
            KLS_AABB m_bounds;
            std::vector<int32_t> m_cell_indices; // Flat index into the grid
        };

        KLS_Grid m_grid;
        int32_t m_width;
        int32_t m_height;
        int32_t m_origin_x;
        int32_t m_origin_z;

        mutable std::mutex m_mutex;

        // Hash for entity -> entry
        std::vector<EntryData> m_entries; // Indexed by internal handle index for O(1) updates

        // Grid: flat cell array
        struct CellData {
            std::vector<KLS_EntityHandle> m_entities;
        };
        std::vector<CellData> m_cells;

        // Reusable scratch buffer for coverage computation
        std::vector<int32_t> m_scratch_cells;

        int32_t GetCellIndex(int32_t cx, int32_t cz) const;
        void GetCoveredCells(const KLS_AABB& bounds, std::vector<int32_t>& out_cells) const;
    };
}