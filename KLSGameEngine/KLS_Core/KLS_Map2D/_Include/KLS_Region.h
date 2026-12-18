#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>

namespace KLS
{
    enum class KLS_RegionState
    {
        Unloaded,
        Requested,
        Loading,
        Generating,
        Resident,
        Active,
        Saving,
        Evicting,
        Failed
    };

    struct KLS_RegionRecord
    {
        KLS_RegionCoord m_coord;
        KLS_RegionState m_state;
        uint32_t m_version;
        std::mutex m_state_mutex;

        void* m_terrain_data;
        void* m_nav_data;
        void* m_spatial_data;

        KLS_RegionRecord(const KLS_RegionCoord& coord)
            : m_coord(coord), m_state(KLS_RegionState::Unloaded), m_version(0),
            m_terrain_data(nullptr), m_nav_data(nullptr), m_spatial_data(nullptr) {}
    };

    class KLS_RegionDirectory
    {
    public:
        KLS_RegionDirectory();
        ~KLS_RegionDirectory();

        KLS_RegionRecord* FindOrCreate(const KLS_RegionCoord& coord);
        KLS_RegionRecord* Find(const KLS_RegionCoord& coord);
        void Remove(const KLS_RegionCoord& coord);

        KLS_RegionState GetState(const KLS_RegionCoord& coord);
        bool SetState(const KLS_RegionCoord& coord, KLS_RegionState expected, KLS_RegionState new_state);

    private:
        static constexpr int NUM_STRIPES = 64;
        struct Stripe
        {
            std::mutex m_mutex;
            std::unordered_map<KLS_RegionCoord, KLS_RegionRecord*> m_map;
        };
        Stripe m_stripes[NUM_STRIPES];

        Stripe& GetStripe(const KLS_RegionCoord& coord);
    };
}