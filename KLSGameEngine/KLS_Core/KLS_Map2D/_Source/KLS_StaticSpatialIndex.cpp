#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_StaticSpatialIndex.h> 

namespace KLS
{
    KLS_StaticSpatialIndex::KLS_StaticSpatialIndex() {}
    KLS_StaticSpatialIndex::~KLS_StaticSpatialIndex() {}

    void KLS_StaticSpatialIndex::Publish(std::shared_ptr<KLS_BVH> new_bvh)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_current_bvh = new_bvh;
    }

    void KLS_StaticSpatialIndex::QueryAABB(const KLS_AABB& query_bounds, std::vector<KLS_EntityHandle>& out_results) const
    {
        std::shared_ptr<KLS_BVH> current;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            current = m_current_bvh;
        }
        if (current)
        {
            current->QueryAABB(query_bounds, out_results);
        }
        else
        {
            out_results.clear();
        }
    }

    std::shared_ptr<const KLS_BVH> KLS_StaticSpatialIndex::GetCurrentBVH() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_current_bvh;
    }
}