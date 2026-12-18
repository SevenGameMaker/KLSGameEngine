#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Region.h>

namespace KLS
{
    KLS_RegionDirectory::KLS_RegionDirectory() {}

    KLS_RegionDirectory::~KLS_RegionDirectory()
    {
        for (int i = 0; i < NUM_STRIPES; ++i)
        {
            for (auto& pair : m_stripes[i].m_map)
            {
                delete pair.second;
            }
        }
    }

    KLS_RegionDirectory::Stripe& KLS_RegionDirectory::GetStripe(const KLS_RegionCoord& coord)
    {
        size_t h = std::hash<KLS_RegionCoord>()(coord);
        return m_stripes[h % NUM_STRIPES];
    }

    KLS_RegionRecord* KLS_RegionDirectory::FindOrCreate(const KLS_RegionCoord& coord)
    {
        Stripe& stripe = GetStripe(coord);
        std::lock_guard<std::mutex> lock(stripe.m_mutex);

        auto it = stripe.m_map.find(coord);
        if (it != stripe.m_map.end())
        {
            return it->second;
        }

        KLS_RegionRecord* new_record = new KLS_RegionRecord(coord);
        stripe.m_map[coord] = new_record;
        return new_record;
    }

    KLS_RegionRecord* KLS_RegionDirectory::Find(const KLS_RegionCoord& coord)
    {
        Stripe& stripe = GetStripe(coord);
        std::lock_guard<std::mutex> lock(stripe.m_mutex);

        auto it = stripe.m_map.find(coord);
        if (it != stripe.m_map.end())
        {
            return it->second;
        }
        return nullptr;
    }

    void KLS_RegionDirectory::Remove(const KLS_RegionCoord& coord)
    {
        Stripe& stripe = GetStripe(coord);
        std::lock_guard<std::mutex> lock(stripe.m_mutex);

        auto it = stripe.m_map.find(coord);
        if (it != stripe.m_map.end())
        {
            delete it->second;
            stripe.m_map.erase(it);
        }
    }

    KLS_RegionState KLS_RegionDirectory::GetState(const KLS_RegionCoord& coord)
    {
        KLS_RegionRecord* record = Find(coord);
        if (!record) return KLS_RegionState::Unloaded;

        std::lock_guard<std::mutex> lock(record->m_state_mutex);
        return record->m_state;
    }

    bool KLS_RegionDirectory::SetState(const KLS_RegionCoord& coord, KLS_RegionState expected, KLS_RegionState new_state)
    {
        KLS_RegionRecord* record = Find(coord);
        if (!record) return false;

        std::lock_guard<std::mutex> lock(record->m_state_mutex);
        if (record->m_state != expected) return false;

        record->m_state = new_state;
        return true;
    }
}