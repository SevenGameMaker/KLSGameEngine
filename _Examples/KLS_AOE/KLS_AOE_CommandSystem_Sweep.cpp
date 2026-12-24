#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <vector>

namespace KLS::core
{
    // Collects entities whose health has dropped to <= 0 and destroys them
    // after the collection pass (so we never destroy inside forEach).
    // Also releases any occupancy reservation the entity held (building/resource).
    //
    // Call from KLS_CommandSystem::Tick after UpdateUnits.
    void KLS_CommandSystem::SweepDeadEntities()
    {
        if (!m_World) return;

        std::vector<KLS_Entity> dead;

        m_World->forEach<KLSC_Health>(
            [&dead](KLS_Entity e, KLSC_Health& h)
            {
                if (h.m_Current <= 0.0f)
                    dead.push_back(e);
            });

        for (KLS_Entity e : dead)
        {
            if (!e.isValid()) continue;

            // Release occupancy reservations held by buildings / resource nodes.
            KLSC_Building b;
            if (m_World->getComponent(e, b) && b.m_OccupancyReservation != 0 && m_OccupancyMgr)
                m_OccupancyMgr->Release(b.m_OccupancyReservation);

            KLSC_ResourceNode r;
            if (m_World->getComponent(e, r) && r.m_OccupancyReservation != 0 && m_OccupancyMgr)
                m_OccupancyMgr->Release(r.m_OccupancyReservation);

            m_World->destroyEntity(e);
        }
    }
}