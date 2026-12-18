#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_BVH.h>
#include <mutex>
#include <memory>
#include <vector>

namespace KLS
{
    class KLS_StaticSpatialIndex
    {
    public:
        KLS_StaticSpatialIndex();
        ~KLS_StaticSpatialIndex();

        // Async-safe publication of a rebuilt BVH
        void Publish(std::shared_ptr<KLS_BVH> new_bvh);

        // Query the current BVH. Thread-safe.
        void QueryAABB(const KLS_AABB& query_bounds, std::vector<KLS_EntityHandle>& out_results) const;

        // Read the current BVH (for inspection/diagnostics)
        std::shared_ptr<const KLS_BVH> GetCurrentBVH() const;

    private:
        mutable std::mutex m_mutex;
        std::shared_ptr<KLS_BVH> m_current_bvh;
    };
}