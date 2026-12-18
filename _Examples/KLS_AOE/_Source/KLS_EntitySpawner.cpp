#include <KLS_Core/KLS_Map2D/_Include/KLS_EntitySpawner.h>

namespace KLS
{
    namespace core
    {
        void KLS_EntitySpawner::Configure(SpawnFn spawn, DestroyFn destroy)
        {
            m_Spawn = std::move(spawn);
            m_Destroy = std::move(destroy);
        }

        void KLS_EntitySpawner::QueueSpawn(const SpawnRequest& req)
        {
            m_PendingSpawns.push_back(req);
        }

        void KLS_EntitySpawner::QueueDestroy(uint32_t entityId)
        {
            if (entityId == 0) return;
            m_PendingDestroys.push_back(entityId);
        }

        void KLS_EntitySpawner::Clear()
        {
            m_PendingSpawns.clear();
            m_PendingDestroys.clear();
        }

    } // namespace core
} // namespace KLS