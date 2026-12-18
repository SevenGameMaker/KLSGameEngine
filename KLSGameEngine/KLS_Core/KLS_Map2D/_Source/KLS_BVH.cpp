#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_BVH.h>
#include <algorithm>
#include <cmath>
#include <array>

namespace KLS
{
    KLS_BVH::KLS_BVH() {}
    KLS_BVH::~KLS_BVH() {}

    static KLS_AABB GetBounds(const std::vector<KLS_BVHPrimitive>& primitives, int32_t start, int32_t end)
    {
        KLS_AABB bounds = primitives[start].m_bounds;
        for (int32_t i = start + 1; i < end; ++i)
        {
            bounds.m_min.m_x = std::min(bounds.m_min.m_x, primitives[i].m_bounds.m_min.m_x);
            bounds.m_min.m_y = std::min(bounds.m_min.m_y, primitives[i].m_bounds.m_min.m_y);
            bounds.m_min.m_z = std::min(bounds.m_min.m_z, primitives[i].m_bounds.m_min.m_z);
            bounds.m_max.m_x = std::max(bounds.m_max.m_x, primitives[i].m_bounds.m_max.m_x);
            bounds.m_max.m_y = std::max(bounds.m_max.m_y, primitives[i].m_bounds.m_max.m_y);
            bounds.m_max.m_z = std::max(bounds.m_max.m_z, primitives[i].m_bounds.m_max.m_z);
        }
        return bounds;
    }

    static float CalculateArea(const KLS_AABB& b)
    {
        float dx = static_cast<float>(b.m_max.m_x - b.m_min.m_x) / COORD_SCALE;
        float dy = static_cast<float>(b.m_max.m_y - b.m_min.m_y) / COORD_SCALE;
        float dz = static_cast<float>(b.m_max.m_z - b.m_min.m_z) / COORD_SCALE;
        return 2.0f * (dx * dy + dy * dz + dz * dx);
    }

    int32_t KLS_BVH::BuildRecursive(std::vector<KLS_BVHPrimitive>& primitives, int32_t start, int32_t end)
    {
        int32_t node_index = static_cast<int32_t>(m_nodes.size());
        m_nodes.push_back({});

        KLS_AABB bounds = GetBounds(primitives, start, end);
        m_nodes[node_index].m_bounds = bounds;

        int32_t count = end - start;
        if (count <= 4) // Leaf threshold
        {
            m_nodes[node_index].m_left = -1;
            m_nodes[node_index].m_right = -1;
            m_nodes[node_index].m_start = start;
            m_nodes[node_index].m_count = count;
            return node_index;
        }

        // Binned SAH implementation
        constexpr int NUM_BINS = 16;
        struct Bin {
            KLS_AABB bounds;
            int32_t count = 0;
            Bin() {
                bounds.m_min = KLS_WorldPos(INT64_MAX, INT64_MAX, INT64_MAX);
                bounds.m_max = KLS_WorldPos(INT64_MIN, INT64_MIN, INT64_MIN);
            }
        };

        float min_cost = 1e30f;
        int32_t best_split_bin = -1;
        int32_t best_axis = -1;

        KLS_AABB centroid_bounds;
        centroid_bounds.m_min = KLS_WorldPos(INT64_MAX, INT64_MAX, INT64_MAX);
        centroid_bounds.m_max = KLS_WorldPos(INT64_MIN, INT64_MIN, INT64_MIN);

        for (int32_t i = start; i < end; ++i)
        {
            int64_t cx = (primitives[i].m_bounds.m_min.m_x + primitives[i].m_bounds.m_max.m_x) / 2;
            int64_t cy = (primitives[i].m_bounds.m_min.m_y + primitives[i].m_bounds.m_max.m_y) / 2;
            int64_t cz = (primitives[i].m_bounds.m_min.m_z + primitives[i].m_bounds.m_max.m_z) / 2;
            centroid_bounds.m_min.m_x = std::min(centroid_bounds.m_min.m_x, cx);
            centroid_bounds.m_min.m_y = std::min(centroid_bounds.m_min.m_y, cy);
            centroid_bounds.m_min.m_z = std::min(centroid_bounds.m_min.m_z, cz);
            centroid_bounds.m_max.m_x = std::max(centroid_bounds.m_max.m_x, cx);
            centroid_bounds.m_max.m_y = std::max(centroid_bounds.m_max.m_y, cy);
            centroid_bounds.m_max.m_z = std::max(centroid_bounds.m_max.m_z, cz);
        }

        int64_t extent_x = centroid_bounds.m_max.m_x - centroid_bounds.m_min.m_x;
        int64_t extent_y = centroid_bounds.m_max.m_y - centroid_bounds.m_min.m_y;
        int64_t extent_z = centroid_bounds.m_max.m_z - centroid_bounds.m_min.m_z;

        int32_t axis = 0;
        if (extent_y > extent_x) axis = 1;
        if (extent_z > (axis == 0 ? extent_x : extent_y)) axis = 2;

        int64_t axis_min = (axis == 0) ? centroid_bounds.m_min.m_x : ((axis == 1) ? centroid_bounds.m_min.m_y : centroid_bounds.m_min.m_z);
        int64_t axis_max = (axis == 0) ? centroid_bounds.m_max.m_x : ((axis == 1) ? centroid_bounds.m_max.m_y : centroid_bounds.m_max.m_z);

        if (axis_min == axis_max)
        {
            // All centroids identical, just split in half
            int32_t mid = (start + end) / 2;
            int32_t left_child = BuildRecursive(primitives, start, mid);
            int32_t right_child = BuildRecursive(primitives, mid, end);
            m_nodes[node_index].m_left = left_child;
            m_nodes[node_index].m_right = right_child;
            return node_index;
        }

        float scale = static_cast<float>(NUM_BINS) / static_cast<float>(axis_max - axis_min);

        Bin bins[NUM_BINS];
        for (int32_t i = start; i < end; ++i)
        {
            int64_t c = (axis == 0) ? (primitives[i].m_bounds.m_min.m_x + primitives[i].m_bounds.m_max.m_x) / 2 :
                (axis == 1) ? (primitives[i].m_bounds.m_min.m_y + primitives[i].m_bounds.m_max.m_y) / 2 :
                (primitives[i].m_bounds.m_min.m_z + primitives[i].m_bounds.m_max.m_z) / 2;

            int32_t bin_idx = static_cast<int32_t>((c - axis_min) * scale);
            if (bin_idx == NUM_BINS) bin_idx = NUM_BINS - 1;

            bins[bin_idx].count++;
            bins[bin_idx].bounds.m_min.m_x = std::min(bins[bin_idx].bounds.m_min.m_x, primitives[i].m_bounds.m_min.m_x);
            bins[bin_idx].bounds.m_min.m_y = std::min(bins[bin_idx].bounds.m_min.m_y, primitives[i].m_bounds.m_min.m_y);
            bins[bin_idx].bounds.m_min.m_z = std::min(bins[bin_idx].bounds.m_min.m_z, primitives[i].m_bounds.m_min.m_z);
            bins[bin_idx].bounds.m_max.m_x = std::max(bins[bin_idx].bounds.m_max.m_x, primitives[i].m_bounds.m_max.m_x);
            bins[bin_idx].bounds.m_max.m_y = std::max(bins[bin_idx].bounds.m_max.m_y, primitives[i].m_bounds.m_max.m_y);
            bins[bin_idx].bounds.m_max.m_z = std::max(bins[bin_idx].bounds.m_max.m_z, primitives[i].m_bounds.m_max.m_z);
        }

        // Compute cost of splitting after each bin
        float right_area[NUM_BINS];
        int32_t right_count[NUM_BINS];
        KLS_AABB right_bounds;
        right_bounds.m_min = KLS_WorldPos(INT64_MAX, INT64_MAX, INT64_MAX);
        right_bounds.m_max = KLS_WorldPos(INT64_MIN, INT64_MIN, INT64_MIN);

        int32_t r_count = 0;
        for (int i = NUM_BINS - 1; i > 0; --i)
        {
            if (bins[i].count > 0)
            {
                r_count += bins[i].count;
                right_bounds.m_min.m_x = std::min(right_bounds.m_min.m_x, bins[i].bounds.m_min.m_x);
                right_bounds.m_min.m_y = std::min(right_bounds.m_min.m_y, bins[i].bounds.m_min.m_y);
                right_bounds.m_min.m_z = std::min(right_bounds.m_min.m_z, bins[i].bounds.m_min.m_z);
                right_bounds.m_max.m_x = std::max(right_bounds.m_max.m_x, bins[i].bounds.m_max.m_x);
                right_bounds.m_max.m_y = std::max(right_bounds.m_max.m_y, bins[i].bounds.m_max.m_y);
                right_bounds.m_max.m_z = std::max(right_bounds.m_max.m_z, bins[i].bounds.m_max.m_z);
            }
            right_area[i] = CalculateArea(right_bounds);
            right_count[i] = r_count;
        }

        KLS_AABB left_bounds;
        left_bounds.m_min = KLS_WorldPos(INT64_MAX, INT64_MAX, INT64_MAX);
        left_bounds.m_max = KLS_WorldPos(INT64_MIN, INT64_MIN, INT64_MIN);
        int32_t l_count = 0;

        for (int i = 0; i < NUM_BINS - 1; ++i)
        {
            if (bins[i].count > 0)
            {
                l_count += bins[i].count;
                left_bounds.m_min.m_x = std::min(left_bounds.m_min.m_x, bins[i].bounds.m_min.m_x);
                left_bounds.m_min.m_y = std::min(left_bounds.m_min.m_y, bins[i].bounds.m_min.m_y);
                left_bounds.m_min.m_z = std::min(left_bounds.m_min.m_z, bins[i].bounds.m_min.m_z);
                left_bounds.m_max.m_x = std::max(left_bounds.m_max.m_x, bins[i].bounds.m_max.m_x);
                left_bounds.m_max.m_y = std::max(left_bounds.m_max.m_y, bins[i].bounds.m_max.m_y);
                left_bounds.m_max.m_z = std::max(left_bounds.m_max.m_z, bins[i].bounds.m_max.m_z);
            }

            if (l_count == 0 || right_count[i + 1] == 0) continue;

            float cost = CalculateArea(left_bounds) * l_count + right_area[i + 1] * right_count[i + 1];
            if (cost < min_cost)
            {
                min_cost = cost;
                best_split_bin = i;
                best_axis = axis;
            }
        }

        int32_t mid = (start + end) / 2;
        if (best_split_bin != -1)
        {
            // Partition the array in-place based on the chosen bin
            auto it = std::partition(primitives.begin() + start, primitives.begin() + end,
                [&](const KLS_BVHPrimitive& prim) {
                    int64_t c = (axis == 0) ? (prim.m_bounds.m_min.m_x + prim.m_bounds.m_max.m_x) / 2 :
                        (axis == 1) ? (prim.m_bounds.m_min.m_y + prim.m_bounds.m_max.m_y) / 2 :
                        (prim.m_bounds.m_min.m_z + prim.m_bounds.m_max.m_z) / 2;
                    int32_t bin_idx = static_cast<int32_t>((c - axis_min) * scale);
                    if (bin_idx == NUM_BINS) bin_idx = NUM_BINS - 1;
                    return bin_idx <= best_split_bin;
                });
            mid = static_cast<int32_t>(it - primitives.begin());

            // Fallback if partition failed (shouldn't happen, but safety)
            if (mid == start || mid == end) mid = (start + end) / 2;
        }

        int32_t left_child = BuildRecursive(primitives, start, mid);
        int32_t right_child = BuildRecursive(primitives, mid, end);

        m_nodes[node_index].m_left = left_child;
        m_nodes[node_index].m_right = right_child;
        m_nodes[node_index].m_start = -1;
        m_nodes[node_index].m_count = 0;

        return node_index;
    }

    std::shared_ptr<KLS_BVH> KLS_BVH::Build(const std::vector<KLS_BVHPrimitive>& primitives)
    {
        auto bvh = std::make_shared<KLS_BVH>();
        bvh->m_primitives = primitives;

        if (!bvh->m_primitives.empty())
        {
            bvh->m_nodes.reserve(bvh->m_primitives.size() * 2);
            bvh->BuildRecursive(bvh->m_primitives, 0, static_cast<int32_t>(bvh->m_primitives.size()));
        }
        return bvh;
    }

    void KLS_BVH::QueryRecursive(int32_t node_index, const KLS_AABB& query_bounds, std::vector<KLS_EntityHandle>& out_results) const
    {
        if (node_index == -1) return;

        const KLS_BVHNode& node = m_nodes[node_index];

        if (node.m_bounds.m_min.m_x > query_bounds.m_max.m_x || node.m_bounds.m_max.m_x < query_bounds.m_min.m_x ||
            node.m_bounds.m_min.m_z > query_bounds.m_max.m_z || node.m_bounds.m_max.m_z < query_bounds.m_min.m_z)
        {
            return;
        }

        if (node.m_left == -1 && node.m_right == -1)
        {
            for (int32_t i = 0; i < node.m_count; ++i)
            {
                const KLS_BVHPrimitive& prim = m_primitives[node.m_start + i];
                if (prim.m_bounds.m_min.m_x <= query_bounds.m_max.m_x && prim.m_bounds.m_max.m_x >= query_bounds.m_min.m_x &&
                    prim.m_bounds.m_min.m_z <= query_bounds.m_max.m_z && prim.m_bounds.m_max.m_z >= query_bounds.m_min.m_z)
                {
                    out_results.push_back(prim.m_entity);
                }
            }
        }
        else
        {
            QueryRecursive(node.m_left, query_bounds, out_results);
            QueryRecursive(node.m_right, query_bounds, out_results);
        }
    }

    void KLS_BVH::QueryAABB(const KLS_AABB& query_bounds, std::vector<KLS_EntityHandle>& out_results) const
    {
        out_results.clear();
        if (!m_nodes.empty())
        {
            QueryRecursive(0, query_bounds, out_results);
        }
    }
}