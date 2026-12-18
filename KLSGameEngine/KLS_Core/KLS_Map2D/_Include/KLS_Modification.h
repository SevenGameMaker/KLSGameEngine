#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <vector>
#include <memory>
#include <mutex>

namespace KLS
{
    enum class KLS_ModificationType : uint8_t
    {
        TerrainElevation = 0,
        TerrainSurface = 1,
        ObstacleAdded = 2,
        ObstacleRemoved = 3
    };

    struct KLS_ModificationRecord
    {
        uint64_t m_modification_id;
        KLS_ModificationType m_type;
        KLS_AABB m_affected_bounds;
        uint32_t m_subsystem_version;
        // Payload data (e.g., new elevation value for TerrainElevation)
        int32_t m_payload_value;
    };

    class KLSI_WorldChangeListener
    {
    public:
        virtual ~KLSI_WorldChangeListener() = default;
        virtual void OnWorldChanged(const KLS_ModificationRecord& record) = 0;
    };

    class KLS_ModificationManager
    {
    public:
        KLS_ModificationManager();
        ~KLS_ModificationManager();

        // Commit a modification. This is transactional: it notifies all listeners before returning.
        void CommitModification(KLS_ModificationType type, const KLS_AABB& bounds, int32_t payload = 0);

        // Register a listener
        void RegisterListener(KLSI_WorldChangeListener* listener);
        void UnregisterListener(KLSI_WorldChangeListener* listener);

        // Get the full history (for persistence/undo in the future)
        const std::vector<KLS_ModificationRecord>& GetHistory() const { return m_history; }

        void LoadRecord(const KLS_ModificationRecord& record);

    private:
        uint64_t m_next_id;
        std::mutex m_mutex;
        std::vector<KLS_ModificationRecord> m_history;
        std::vector<KLSI_WorldChangeListener*> m_listeners;
    };
}