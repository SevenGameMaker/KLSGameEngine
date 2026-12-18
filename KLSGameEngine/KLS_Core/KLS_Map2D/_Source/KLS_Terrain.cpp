#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_RNG.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Perlin.h>
#include <cmath>

namespace KLS
{
    KLS_TerrainManager::KLS_TerrainManager() {}

    KLS_TerrainManager::~KLS_TerrainManager()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& pair : m_tiles) delete pair.second;
    }

    KLS_TerrainTile* KLS_TerrainManager::FindTile(const KLS_TerrainTileCoord& coord) const
    {
        auto it = m_tiles.find(coord);
        if (it != m_tiles.end()) return it->second;
        return nullptr;
    }

    KLS_TerrainTile* KLS_TerrainManager::GetOrGenerateTile(const KLS_TerrainTileCoord& coord, uint64_t world_seed)
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        KLS_TerrainTile* tile = FindTile(coord);
        if (!tile)
        {
            tile = new KLS_TerrainTile(coord);
            GenerateTile(tile, world_seed);
            m_tiles[coord] = tile;
        }
        return tile;
    }

    void KLS_TerrainManager::GenerateTile(KLS_TerrainTile* tile, uint64_t world_seed)
    {
        // ADR-010: coordinate-derived deterministic generation.
        // Subsystem ID 1 = terrain. Generator version 1.
        KLS_PerlinNoise noise(world_seed, 1, 1);

        // Multi-octave settings:
        // - 4 octaves gives rolling hills with detail
        // - lacunarity 2.0 doubles frequency each octave
        // - gain 0.5 halves amplitude each octave
        // - base frequency 0.01 means 100m per noise feature
        const int octaves = 4;
        const float base_freq = 0.005f;
        const float lacunarity = 2.0f;
        const float gain = 0.5f;
        const float amplitude_m = 10.0f; // Peak height ~50m

        for (int32_t z = 0; z < TERRAIN_SAMPLES_PER_TILE; ++z)
        {
            for (int32_t x = 0; x < TERRAIN_SAMPLES_PER_TILE; ++x)
            {
                // Compute global coordinate of this sample
                int64_t global_x = static_cast<int64_t>(tile->m_coord.m_x) * TERRAIN_TILE_SIZE_METERS + x;
                int64_t global_z = static_cast<int64_t>(tile->m_coord.m_z) * TERRAIN_TILE_SIZE_METERS + z;

                float fx = static_cast<float>(global_x);
                float fz = static_cast<float>(global_z);

                // Sample FBM noise
                float n = noise.FBM(fx * base_freq, fz * base_freq, octaves, lacunarity, gain);

                // Convert to millimeters (int32 authoritative)
                int32_t elevation_mm = static_cast<int32_t>(n * amplitude_m * 1000.0f);

                KLS_TerrainSample& sample = tile->GetSample(x, z);
                sample.m_elevation_mm = elevation_mm;
                sample.m_surface_id = (elevation_mm > 20000) ? 2 : 1; // Rock on peaks, grass on lowlands
                sample.m_classification = 0;
                sample.m_flags = 0;
            }
        }
    }

    KLS_TerrainQueryStatus KLS_TerrainManager::GetElevation(const KLS_WorldPos& pos, int32_t& out_elevation_mm) const
    {
        int64_t tile_x = KLS_FloorDiv(pos.m_x, TERRAIN_TILE_SIZE_UNITS);
        int64_t tile_z = KLS_FloorDiv(pos.m_z, TERRAIN_TILE_SIZE_UNITS);

        KLS_TerrainTileCoord t_coord(static_cast<int32_t>(tile_x), static_cast<int32_t>(tile_z));

        std::lock_guard<std::mutex> lock(m_mutex);
        KLS_TerrainTile* tile = FindTile(t_coord);
        if (!tile) return KLS_TerrainQueryStatus::Unavailable;

        int64_t local_x_units = KLS_FloorMod(pos.m_x, TERRAIN_TILE_SIZE_UNITS);
        int64_t local_z_units = KLS_FloorMod(pos.m_z, TERRAIN_TILE_SIZE_UNITS);

        float f_x = static_cast<float>(local_x_units) / TERRAIN_SAMPLE_SPACING_UNITS;
        float f_z = static_cast<float>(local_z_units) / TERRAIN_SAMPLE_SPACING_UNITS;

        int32_t x0 = static_cast<int32_t>(f_x);
        int32_t z0 = static_cast<int32_t>(f_z);

        if (x0 >= TERRAIN_SAMPLES_PER_TILE - 1) x0 = TERRAIN_SAMPLES_PER_TILE - 2;
        if (z0 >= TERRAIN_SAMPLES_PER_TILE - 1) z0 = TERRAIN_SAMPLES_PER_TILE - 2;

        int32_t x1 = x0 + 1;
        int32_t z1 = z0 + 1;

        float tx = f_x - x0;
        float tz = f_z - z0;

        float h00 = static_cast<float>(tile->GetSample(x0, z0).m_elevation_mm);
        float h10 = static_cast<float>(tile->GetSample(x1, z0).m_elevation_mm);
        float h01 = static_cast<float>(tile->GetSample(x0, z1).m_elevation_mm);
        float h11 = static_cast<float>(tile->GetSample(x1, z1).m_elevation_mm);

        float h0 = h00 * (1.0f - tx) + h10 * tx;
        float h1 = h01 * (1.0f - tx) + h11 * tx;
        float final_h = h0 * (1.0f - tz) + h1 * tz;

        out_elevation_mm = static_cast<int32_t>(final_h);
        return KLS_TerrainQueryStatus::Available;
    }

    KLS_TerrainQueryStatus KLS_TerrainManager::GetSurface(const KLS_WorldPos& pos, uint16_t& out_surface_id) const
    {
        int64_t tile_x = KLS_FloorDiv(pos.m_x, TERRAIN_TILE_SIZE_UNITS);
        int64_t tile_z = KLS_FloorDiv(pos.m_z, TERRAIN_TILE_SIZE_UNITS);

        KLS_TerrainTileCoord t_coord(static_cast<int32_t>(tile_x), static_cast<int32_t>(tile_z));

        std::lock_guard<std::mutex> lock(m_mutex);
        KLS_TerrainTile* tile = FindTile(t_coord);
        if (!tile) return KLS_TerrainQueryStatus::Unavailable;

        int64_t local_x_units = KLS_FloorMod(pos.m_x, TERRAIN_TILE_SIZE_UNITS);
        int64_t local_z_units = KLS_FloorMod(pos.m_z, TERRAIN_TILE_SIZE_UNITS);

        int32_t x0 = static_cast<int32_t>(local_x_units / TERRAIN_SAMPLE_SPACING_UNITS);
        int32_t z0 = static_cast<int32_t>(local_z_units / TERRAIN_SAMPLE_SPACING_UNITS);

        if (x0 >= TERRAIN_SAMPLES_PER_TILE) x0 = TERRAIN_SAMPLES_PER_TILE - 1;
        if (z0 >= TERRAIN_SAMPLES_PER_TILE) z0 = TERRAIN_SAMPLES_PER_TILE - 1;

        out_surface_id = tile->GetSample(x0, z0).m_surface_id;
        return KLS_TerrainQueryStatus::Available;
    }

    // Add Initialize and ModifyElevation:
    void KLS_TerrainManager::Initialize(KLS_ModificationManager* mod_mgr)
    {
        m_mod_mgr = mod_mgr;
    }

    bool KLS_TerrainManager::ModifyElevation(const KLS_WorldPos& pos, int32_t new_elevation_mm, float radius_m)
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        int64_t tile_x = KLS_FloorDiv(pos.m_x, TERRAIN_TILE_SIZE_UNITS);
        int64_t tile_z = KLS_FloorDiv(pos.m_z, TERRAIN_TILE_SIZE_UNITS);
        KLS_TerrainTileCoord t_coord(static_cast<int32_t>(tile_x), static_cast<int32_t>(tile_z));

        KLS_TerrainTile* tile = FindTile(t_coord);
        if (!tile)
        {
            return false;
        }

        // Calculate the impacted AABB for the modification record
        int64_t radius_units = static_cast<int64_t>(radius_m * COORD_SCALE);
        KLS_AABB affected;
        affected.m_min = KLS_WorldPos(pos.m_x - radius_units, 0, pos.m_z - radius_units);
        affected.m_max = KLS_WorldPos(pos.m_x + radius_units, 0, pos.m_z + radius_units);

        // Apply the deformation (simple radial falloff for this test)
        int64_t local_center_x = KLS_FloorMod(pos.m_x, TERRAIN_TILE_SIZE_UNITS) / TERRAIN_SAMPLE_SPACING_UNITS;
        int64_t local_center_z = KLS_FloorMod(pos.m_z, TERRAIN_TILE_SIZE_UNITS) / TERRAIN_SAMPLE_SPACING_UNITS;
        int32_t sample_radius = static_cast<int32_t>(radius_m / (TERRAIN_SAMPLE_SPACING_UNITS / COORD_SCALE));

        for (int32_t dz = -sample_radius; dz <= sample_radius; ++dz)
        {
            for (int32_t dx = -sample_radius; dx <= sample_radius; ++dx)
            {
                int32_t sx = static_cast<int32_t>(local_center_x) + dx;
                int32_t sz = static_cast<int32_t>(local_center_z) + dz;

                if (sx >= 0 && sx < TERRAIN_SAMPLES_PER_TILE && sz >= 0 && sz < TERRAIN_SAMPLES_PER_TILE)
                {
                    float dist_m = std::sqrt(static_cast<float>(dx * dx + dz * dz)) * (TERRAIN_SAMPLE_SPACING_UNITS / COORD_SCALE);
                    if (dist_m <= radius_m)
                    {
                        float falloff = 1.0f - (dist_m / radius_m);
                        KLS_TerrainSample& sample = tile->GetSample(sx, sz);
                        // Blend toward the new elevation
                        sample.m_elevation_mm = static_cast<int32_t>(sample.m_elevation_mm + (new_elevation_mm - sample.m_elevation_mm) * falloff);
                    }
                }
            }
        }
        tile->m_version++;

        // Emit the modification to the manager so navigation and other systems can react
        if (m_mod_mgr)
        {
            m_mod_mgr->CommitModification(KLS_ModificationType::TerrainElevation, affected);
        }

        return true;
    }
}