#pragma once

#include <cstdint>

namespace KLS
{
    namespace core
    {
        // Result of executing one tick of an order.
        //
        //   Running   : order is still executing, keep going.
        //   Succeeded : order finished cleanly; pop it and start the next.
        //   Failed    : this order cannot complete; pop it and start the next.
        //               The rest of the queue survives.
        //   FailedAll : this order cannot complete AND the queue is invalid;
        //               clear the entire queue. Use for catastrophic failures
        //               (e.g. entity state corrupted, target permanently gone).
        //
        // Cancelled orders never reach this enum — they are replaced by a
        // new submission (see KLS_TickOrderQueue) or cleared by the game.
        enum class KLS_OrderStatus : uint8_t
        {
            Running = 0,
            Succeeded = 1,
            Failed = 2,
            FailedAll = 3,
        };
    }
}