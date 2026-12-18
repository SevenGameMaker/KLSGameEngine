#pragma once

#include <cstdint>

namespace KLS
{
    namespace core
    {
        // Base per-entity execution state. Fields every order type might
        // want to track. Games that need more fields embed this in their
        // own struct (see KLSC_OrderExec in the game layer).
        //
        // Three independent stall counters so different failure conditions
        // can be tuned separately:
        //
        //   m_StuckTicks   : consecutive ticks the entity had no valid
        //                    direction on its path (blocked, no field, etc).
        //                    Reset on any observable progress.
        //
        //   m_ProgressTicks: consecutive ticks the entity was inside its goal
        //                    region but could not claim its final cell.
        //                    Reset on any observable progress.
        //
        //   m_WaitTicks    : consecutive ticks waiting on a dynamic (moving)
        //                    blocker. Reset on any observable progress.
        //
        // The game reads these against its own config limits. Keeping them
        // distinct means "stuck on a wall" and "blocked by a moving unit"
        // can have very different timeouts without sharing a counter.
        struct KLS_OrderExecBase
        {
            uint32_t m_StuckTicks = 0;
            uint32_t m_ProgressTicks = 0;
            uint32_t m_WaitTicks = 0;
        };
    }
}