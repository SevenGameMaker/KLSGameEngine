#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS::core
{
    void KLS_CommandSystem::QueueTrainCommand(const std::vector<KLS_Entity>& entities, uint32_t unitDefId)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdTrain{ entities, unitDefId };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdTrain& cmd)
    {
        for (KLS_Entity entity : cmd.m_Entities)
        {
            KLSC_ProductionQueue pq;
            KLSC_Building building;
            if (!m_World->getComponent(entity, pq) || !m_World->getComponent(entity, building))
                continue;

            if (building.m_BuildState != KLS_BuildingState::Constructed)
            {
                KLS_WARN("Train command: building is not constructed yet.");
                continue;
            }

            const KLS_UnitDef* udef = m_Db ? m_Db->GetUnitDef(cmd.m_TrainUnitDefId) : nullptr;
            if (!udef) continue;

            const uint8_t ownerId = GetOwnerId(entity);
            if (!m_Players || !m_Players->Spend(ownerId, udef->m_Cost))
            {
                KLS_WARN("Train command: player {} cannot afford '{}'", ownerId, udef->m_Name);
                continue;
            }

            if (pq.m_QueuedCount < KLSC_ProductionQueue::MAX_QUEUED)
            {
                pq.m_UnitDefIds[pq.m_QueuedCount++] = cmd.m_TrainUnitDefId;
                m_World->setComponent(entity, pq);
            }
            else
            {
                KLS_WARN("Production queue full.");
                if (m_Players) m_Players->Refund(ownerId, udef->m_Cost);
            }
        }
    }
}