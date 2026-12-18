#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>
#include <algorithm>

namespace KLS
{
    KLS_ModificationManager::KLS_ModificationManager() : m_next_id(1) {}
    KLS_ModificationManager::~KLS_ModificationManager() {}

    void KLS_ModificationManager::CommitModification(KLS_ModificationType type, const KLS_AABB& bounds, int32_t payload)
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        KLS_ModificationRecord record;
        record.m_modification_id = m_next_id++;
        record.m_type = type;
        record.m_affected_bounds = bounds;
        record.m_subsystem_version = 1;
        record.m_payload_value = payload;

        m_history.push_back(record);

        // Notify listeners synchronously
        for (auto* listener : m_listeners)
        {
            listener->OnWorldChanged(record);
        }
    }

    void KLS_ModificationManager::RegisterListener(KLSI_WorldChangeListener* listener)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (std::find(m_listeners.begin(), m_listeners.end(), listener) == m_listeners.end())
        {
            m_listeners.push_back(listener);
        }
    }

    void KLS_ModificationManager::UnregisterListener(KLSI_WorldChangeListener* listener)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_listeners.erase(std::remove(m_listeners.begin(), m_listeners.end(), listener), m_listeners.end());
    }

    void KLS_ModificationManager::LoadRecord(const KLS_ModificationRecord& record)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_history.push_back(record);
        if (record.m_modification_id >= m_next_id)
        {
            m_next_id = record.m_modification_id + 1;
        }
    }
}