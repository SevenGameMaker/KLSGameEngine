#pragma once

#include <glm/glm.hpp>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D_Layer.h>

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace KLS
{
    namespace core
    {
        // ============================================================
        // KLS_Simulation<TExtra>
        //
        // Dense Structure-of-Arrays container for simulation entities.
        //
        // Invariants:
        //  - All columns have identical length.
        //  - Every slot is either alive (m_Flags[slot] & 1) or dead.
        //  - Dead slots have m_SlotToId[slot] == 0.
        //  - Entity IDs are monotonically increasing, never reused.
        //  - m_IdToSlot[m_SlotToId[slot]] == slot for every alive slot.
        //  - m_HighWaterMark is the highest slot index ever allocated + 1.
        //
        // Design rationale: see KLS RTS Spec Part 2.1.
        // ============================================================
        template<typename TExtra>
        class KLS_Simulation final
        {
        public:
            static constexpr uint8_t kAliveBit = 0x01;
            static constexpr uint8_t kBlocksBit = 0x02;

            KLS_Simulation() = default;

            void Clear()
            {
                m_SlotToId.clear();
                m_FreeSlots.clear();
                m_IdToSlot.clear();
                m_Position.clear();
                m_SizeX.clear();
                m_SizeZ.clear();
                m_Flags.clear();
                m_Entities.clear();
                m_Extra.clear();
                m_HighWaterMark = 0;
                m_NextEntityId = 1;
            }

            void Reserve(size_t capacity)
            {
                m_SlotToId.reserve(capacity);
                m_FreeSlots.reserve(capacity);
                m_IdToSlot.reserve(capacity * 2);
                m_Position.reserve(capacity);
                m_SizeX.reserve(capacity);
                m_SizeZ.reserve(capacity);
                m_Flags.reserve(capacity);
                m_Entities.reserve(capacity);
                m_Extra.reserve(capacity);
            }

            // Insert a new entity. Returns the assigned entity ID (nonzero).
            // The ID is independent of the slot index.
            uint32_t AddEntity(KLS_Entity ecsHandle,
                glm::vec2 pos,
                uint8_t sizeX, uint8_t sizeZ,
                bool blocks,
                const TExtra& extra)
            {
                const uint32_t entityId = m_NextEntityId++;
                if (entityId == 0) return 0;   // overflow, pathological

                uint32_t slot;
                if (!m_FreeSlots.empty())
                {
                    slot = m_FreeSlots.back();
                    m_FreeSlots.pop_back();
                }
                else
                {
                    slot = static_cast<uint32_t>(m_SlotToId.size());
                    m_SlotToId.push_back(0);
                    m_Position.push_back(glm::vec2(0.0f));
                    m_SizeX.push_back(0);
                    m_SizeZ.push_back(0);
                    m_Flags.push_back(0);
                    m_Entities.push_back(KLS_Entity{});
                    m_Extra.emplace_back();
                    if (slot + 1 > m_HighWaterMark) m_HighWaterMark = slot + 1;
                }

                m_SlotToId[slot] = entityId;
                m_Position[slot] = pos;
                m_SizeX[slot] = sizeX;
                m_SizeZ[slot] = sizeZ;
                m_Flags[slot] = kAliveBit | (blocks ? kBlocksBit : 0);
                m_Entities[slot] = ecsHandle;
                m_Extra[slot] = extra;

                m_IdToSlot[entityId] = slot;
                return entityId;
            }

            bool RemoveEntity(uint32_t entityId)
            {
                if (entityId == 0) return false;
                auto it = m_IdToSlot.find(entityId);
                if (it == m_IdToSlot.end()) return false;

                const uint32_t slot = it->second;
                m_IdToSlot.erase(it);

                m_SlotToId[slot] = 0;
                m_Flags[slot] = 0;
                m_Entities[slot] = KLS_Entity{};
                m_Extra[slot] = TExtra{};
                m_FreeSlots.push_back(slot);
                return true;
            }

            uint32_t SlotOf(uint32_t entityId) const
            {
                auto it = m_IdToSlot.find(entityId);
                return it == m_IdToSlot.end() ? 0xFFFFFFFFu : it->second;
            }

            bool HasEntity(uint32_t entityId) const
            {
                return m_IdToSlot.find(entityId) != m_IdToSlot.end();
            }

            uint32_t IdOf(uint32_t slot) const
            {
                return (slot < m_SlotToId.size()) ? m_SlotToId[slot] : 0;
            }

            bool IsAlive(uint32_t slot) const
            {
                return slot < m_Flags.size() && (m_Flags[slot] & kAliveBit) != 0;
            }

            bool IsBlocking(uint32_t slot) const
            {
                return IsAlive(slot) && (m_Flags[slot] & kBlocksBit) != 0;
            }

            uint32_t HighWaterMark() const { return m_HighWaterMark; }

            size_t LiveCount() const { return m_IdToSlot.size(); }

            // Template-based iteration. No std::function overhead.
            template<typename Fn>
            void ForEachLive(Fn&& fn) const
            {
                for (uint32_t slot = 0; slot < m_HighWaterMark; ++slot)
                {
                    if ((m_Flags[slot] & kAliveBit) != 0)
                        fn(slot, m_SlotToId[slot]);
                }
            }

            template<typename Fn>
            void ForEachLive(Fn&& fn)
            {
                for (uint32_t slot = 0; slot < m_HighWaterMark; ++slot)
                {
                    if ((m_Flags[slot] & kAliveBit) != 0)
                        fn(slot, m_SlotToId[slot]);
                }
            }

            // --- Public columns (accessed by systems directly) ---
            std::vector<uint32_t>   m_SlotToId;
            std::vector<uint32_t>   m_FreeSlots;
            std::unordered_map<uint32_t, uint32_t> m_IdToSlot;

            std::vector<glm::vec2>  m_Position;
            std::vector<uint8_t>    m_SizeX;
            std::vector<uint8_t>    m_SizeZ;
            std::vector<uint8_t>    m_Flags;
            std::vector<KLS_Entity> m_Entities;
            std::vector<TExtra>     m_Extra;

            uint32_t m_HighWaterMark = 0;
            uint32_t m_NextEntityId = 1;
        };

    } // namespace core
} // namespace KLS