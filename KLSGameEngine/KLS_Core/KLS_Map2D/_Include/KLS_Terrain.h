#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>
#include <vector>
#include <unordered_map>
#include <mutex>

namespace KLS
{
    enum class KLS_TerrainQueryStatus
    {
        Available,
        Unavailable,
        OutsideRange
    };

    struct KLS_TerrainSample
    {
        int32_t m_elevation_mm;
        uint16_t m_surface_id;
        uint8_t m_classification;
        uint8_t m_flags;
    };

    struct KLS_TerrainTile
    {
        KLS_TerrainTileCoord m_coord;
        uint32_t m_version;
        std::vector<KLS_TerrainSample> m_samples;

        KLS_TerrainTile(const KLS_TerrainTileCoord& coord)
            : m_coord(coord), m_version(1)
        {
            m_samples.resize(TERRAIN_SAMPLES_PER_TILE * TERRAIN_SAMPLES_PER_TILE);
        }

        KLS_TerrainSample& GetSample(int32_t x, int32_t z)
        {
            return m_samples[z * TERRAIN_SAMPLES_PER_TILE + x];
        }

        const KLS_TerrainSample& GetSample(int32_t x, int32_t z) const
        {
            return m_samples[z * TERRAIN_SAMPLES_PER_TILE + x];
        }
    };

    class KLS_TerrainManager
    {
    public:
        KLS_TerrainManager();
        ~KLS_TerrainManager();

        // Set the modification manager so terrain can emit changes
        void Initialize(KLS_ModificationManager* mod_mgr);

        KLS_TerrainQueryStatus GetElevation(const KLS_WorldPos& pos, int32_t& out_elevation_mm) const;
        KLS_TerrainQueryStatus GetSurface(const KLS_WorldPos& pos, uint16_t& out_surface_id) const;

        KLS_TerrainTile* GetOrGenerateTile(const KLS_TerrainTileCoord& coord, uint64_t world_seed);

        // Deform the terrain at a specific spot, emitting a modification record
        bool ModifyElevation(const KLS_WorldPos& pos, int32_t new_elevation_mm, float radius_m);

        const std::unordered_map<KLS_TerrainTileCoord, KLS_TerrainTile*>& GetAllTiles() const { return m_tiles; }

    private:
        mutable std::mutex m_mutex;
        std::unordered_map<KLS_TerrainTileCoord, KLS_TerrainTile*> m_tiles;
        KLS_ModificationManager* m_mod_mgr;

        KLS_TerrainTile* FindTile(const KLS_TerrainTileCoord& coord) const;
        void GenerateTile(KLS_TerrainTile* tile, uint64_t world_seed);
    };
}