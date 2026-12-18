#pragma once

#include <glm/glm.hpp>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D_Layer.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Style_RTS_Movement.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace KLS
{
    namespace core
    {
        template<typename TExtra>
        class KLS_Simulation;

        class KLS_EntitySpawner final
        {
        public:
            struct SpawnRequest
            {
                glm::vec2   m_WorldPos = glm::vec2(0.0f);
                uint8_t     m_SizeX = 1;
                uint8_t     m_SizeZ = 1;
                bool        m_Blocks = false;
                std::string m_NamePrefix;
                void* m_UserData = nullptr;
            };

            using SpawnFn = std::function<bool(const SpawnRequest& req,
                const KLS_Map2D_CellCoord& origin)>;
            using DestroyFn = std::function<void(uint32_t entityId)>;
            using IsCellAvailableFn =
                std::function<bool(const KLS_Map2D_CellCoord&)>;

            void Configure(SpawnFn spawn, DestroyFn destroy);

            void QueueSpawn(const SpawnRequest& req);
            void QueueDestroy(uint32_t entityId);
            void Clear();

            template<typename TExtra>
            void Flush(KLS_Simulation<TExtra>& /*sim*/,
                const KLS_Map2D_Layer& layer,
                uint32_t maxSpawnRadius,
                const IsCellAvailableFn& isAvailable)
            {
                for (uint32_t id : m_PendingDestroys)
                {
                    if (m_Destroy) m_Destroy(id);
                }
                m_PendingDestroys.clear();

                for (const SpawnRequest& req : m_PendingSpawns)
                {
                    if (!m_Spawn) continue;

                    KLS_Map2D_CellCoord desired;
                    if (!layer.worldToCell(req.m_WorldPos, desired)) continue;

                    KLS_Map2D_CellCoord origin;
                    if (!layer.findNearestCell(desired, maxSpawnRadius,
                        [&](const KLS_Map2D_CellCoord& c) -> bool
                        {
                            return rts::isPassable(layer, c) && isAvailable(c);
                        },
                        origin))
                        continue;

                    m_Spawn(req, origin);
                }
                m_PendingSpawns.clear();
            }

            size_t PendingSpawnCount() const noexcept { return m_PendingSpawns.size(); }
            size_t PendingDestroyCount() const noexcept { return m_PendingDestroys.size(); }

        private:
            std::vector<SpawnRequest> m_PendingSpawns;
            std::vector<uint32_t>     m_PendingDestroys;
            SpawnFn   m_Spawn;
            DestroyFn m_Destroy;
        };

    } // namespace core
} // namespace KLS