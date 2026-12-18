#pragma once

#include <cstdint>
#include <cstddef>

namespace KLS
{
    namespace core
    {
        // Fixed-capacity FIFO of orders. TOrder must be trivially copyable
        // so the whole queue can be memcpy'd for snapshots / saves.
        //
        // The queue has no knowledge of what an order means. It only knows
        // how to push, pop, peek, and count.
        template<typename TOrder, uint32_t Capacity>
        struct KLS_OrderQueue
        {
            static_assert(Capacity > 0, "KLS_OrderQueue requires a nonzero capacity");

            TOrder   m_Orders[Capacity]{};
            uint32_t m_Count = 0;

            bool     empty() const noexcept { return m_Count == 0; }
            bool     full()  const noexcept { return m_Count >= Capacity; }
            uint32_t size()  const noexcept { return m_Count; }

            TOrder& front()       noexcept { return m_Orders[0]; }
            const TOrder& front() const noexcept { return m_Orders[0]; }

            TOrder& back()       noexcept { return m_Orders[m_Count - 1]; }
            const TOrder& back() const noexcept { return m_Orders[m_Count - 1]; }

            TOrder* data()       noexcept { return m_Orders; }
            const TOrder* data() const noexcept { return m_Orders; }

            // Append to the back. Returns false if full.
            bool push_back(const TOrder& order) noexcept
            {
                if (m_Count >= Capacity) return false;
                m_Orders[m_Count++] = order;
                return true;
            }

            // Remove the front. No-op if empty.
            void pop_front() noexcept
            {
                if (m_Count == 0) return;
                for (uint32_t i = 1; i < m_Count; ++i)
                    m_Orders[i - 1] = m_Orders[i];
                --m_Count;
            }

            void clear() noexcept { m_Count = 0; }
        };
    }
}