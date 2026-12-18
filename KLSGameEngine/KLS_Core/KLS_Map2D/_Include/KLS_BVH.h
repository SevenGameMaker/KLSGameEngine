#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <vector>
#include <memory>
#include <mutex>

namespace KLS
{
    struct KLS_BVHNode
    {
        KLS_AABB m_bounds;
        int32_t m_left;   // Index of left child (-1 if leaf)
        int32_t m_right;  // Index of right child (-1 if leaf)
        int32_t m_start;  // Index of first primitive in leaf
        int32_t m_count;  // Number of primitives in leaf
    };

    struct KLS_BVHPrimitive
    {
        KLS_EntityHandle m_entity;
        KLS_AABB m_bounds;
    };

    class KLS_BVH
    {
    public:
        KLS_BVH();
        ~KLS_BVH();

        // Build the BVH from a list of primitives. 
        // Returns a new immutable KLS_BVH ready for publication.
        static std::shared_ptr<KLS_BVH> Build(const std::vector<KLS_BVHPrimitive>& primitives);

        // Query for entities intersecting the given AABB
        void QueryAABB(const KLS_AABB& query_bounds, std::vector<KLS_EntityHandle>& out_results) const;

        // Get the number of nodes (for diagnostics)
        size_t GetNodeCount() const { return m_nodes.size(); }

    private:
        std::vector<KLS_BVHNode> m_nodes;
        std::vector<KLS_BVHPrimitive> m_primitives;

        int32_t BuildRecursive(std::vector<KLS_BVHPrimitive>& primitives, int32_t start, int32_t end);
        void QueryRecursive(int32_t node_index, const KLS_AABB& query_bounds, std::vector<KLS_EntityHandle>& out_results) const;
    };
}