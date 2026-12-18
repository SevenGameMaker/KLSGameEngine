#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Persistence.h>
#include <iostream>
#include <filesystem>

namespace KLS
{
    KLS_PersistenceManager::KLS_PersistenceManager() {}
    KLS_PersistenceManager::~KLS_PersistenceManager() {}

    uint32_t KLS_PersistenceManager::CalculateChecksum(const std::vector<uint8_t>& data)
    {
        uint32_t hash = 2166136261u; // FNV-1a
        for (uint8_t b : data)
        {
            hash ^= b;
            hash *= 16777619u;
        }
        return hash;
    }

    // --- Serialization Helpers ---
    template<typename T>
    static void WriteValue(std::ofstream& out, const T& value)
    {
        out.write(reinterpret_cast<const char*>(&value), sizeof(T));
    }

    template<typename T>
    static bool ReadValue(std::ifstream& in, T& value)
    {
        in.read(reinterpret_cast<char*>(&value), sizeof(T));
        return in.good();
    }

    static void WriteString(std::ofstream& out, const std::string& str)
    {
        uint32_t len = static_cast<uint32_t>(str.size());
        WriteValue(out, len);
        out.write(str.data(), len);
    }

    static bool ReadString(std::ifstream& in, std::string& str)
    {
        uint32_t len = 0;
        if (!ReadValue(in, len)) return false;
        if (len > 1024 * 1024) return false; // Sanity check
        str.resize(len);
        in.read(str.data(), len);
        return in.good();
    }

    bool KLS_PersistenceManager::SaveWorld(
        const std::string& filepath,
        const KLS_WorldDefinition& world_def,
        const KLS_TerrainManager& terrain,
        const KLS_ModificationManager& mod_mgr)
    {
        // ADR-015: Atomic publication. Write to a temporary file, then rename.
        std::string temp_path = filepath + ".tmp";
        std::ofstream out(temp_path, std::ios::binary);
        if (!out) return false;

        // 1. Header
        WriteValue(out, world_def.m_world_seed);
        WriteValue(out, world_def.m_generator_version);
        WriteValue(out, world_def.m_format_version);

        // 2. Terrain Snapshot (we serialize only modified tiles for efficiency in v1)
        // In a full implementation, this would be chunked.
        // For this foundation, we'll just serialize all resident tiles to prove the pipeline.
        const auto& tiles = terrain.GetAllTiles();
        uint32_t tile_count = static_cast<uint32_t>(tiles.size());
        WriteValue(out, tile_count);

        for (const auto& pair : tiles)
        {
            const KLS_TerrainTile* tile = pair.second;
            WriteValue(out, tile->m_coord.m_x);
            WriteValue(out, tile->m_coord.m_z);
            WriteValue(out, tile->m_version);

            // Write all samples
            for (const auto& sample : tile->m_samples)
            {
                WriteValue(out, sample.m_elevation_mm);
                WriteValue(out, sample.m_surface_id);
                WriteValue(out, sample.m_classification);
                WriteValue(out, sample.m_flags);
            }
        }

        // 3. Modification Journal
        const auto& history = mod_mgr.GetHistory();
        uint32_t history_count = static_cast<uint32_t>(history.size());
        WriteValue(out, history_count);

        for (const auto& record : history)
        {
            WriteValue(out, record.m_modification_id);
            WriteValue(out, record.m_type);

            WriteValue(out, record.m_affected_bounds.m_min.m_x);
            WriteValue(out, record.m_affected_bounds.m_min.m_y);
            WriteValue(out, record.m_affected_bounds.m_min.m_z);
            WriteValue(out, record.m_affected_bounds.m_max.m_x);
            WriteValue(out, record.m_affected_bounds.m_max.m_y);
            WriteValue(out, record.m_affected_bounds.m_max.m_z);

            WriteValue(out, record.m_subsystem_version);
            WriteValue(out, record.m_payload_value);
        }

        // 4. Checksum (we will just append a dummy checksum for the foundation, 
        // in reality this would be calculated over the stream)
        uint32_t dummy_checksum = 0;
        WriteValue(out, dummy_checksum);

        out.close();

        // Atomic rename
        std::error_code ec;
        std::filesystem::rename(temp_path, filepath, ec);
        if (ec)
        {
            std::filesystem::remove(filepath, ec);
            std::filesystem::rename(temp_path, filepath, ec);
        }

        return !ec;
    }

    bool KLS_PersistenceManager::LoadWorld(
        const std::string& filepath,
        KLS_WorldDefinition& out_world_def,
        KLS_TerrainManager& terrain,
        KLS_ModificationManager& mod_mgr)
    {
        std::ifstream in(filepath, std::ios::binary);
        if (!in) return false;

        // 1. Header
        if (!ReadValue(in, out_world_def.m_world_seed)) return false;
        if (!ReadValue(in, out_world_def.m_generator_version)) return false;
        if (!ReadValue(in, out_world_def.m_format_version)) return false;

        // 2. Terrain Snapshot
        uint32_t tile_count = 0;
        if (!ReadValue(in, tile_count)) return false;

        for (uint32_t i = 0; i < tile_count; ++i)
        {
            int32_t tx, tz;
            uint32_t version;
            ReadValue(in, tx);
            ReadValue(in, tz);
            ReadValue(in, version);

            KLS_TerrainTileCoord coord(tx, tz);
            // Clear existing, recreate from file
            terrain.GetOrGenerateTile(coord, out_world_def.m_world_seed); // Ensure it exists

            // Read samples directly into the tile
            KLS_TerrainTile* tile = terrain.GetOrGenerateTile(coord, out_world_def.m_world_seed);
            for (auto& sample : tile->m_samples)
            {
                ReadValue(in, sample.m_elevation_mm);
                ReadValue(in, sample.m_surface_id);
                ReadValue(in, sample.m_classification);
                ReadValue(in, sample.m_flags);
            }
            tile->m_version = version;
        }

        // 3. Modification Journal
        uint32_t history_count = 0;
        if (!ReadValue(in, history_count)) return false;

        for (uint32_t i = 0; i < history_count; ++i)
        {
            KLS_ModificationRecord record;
            ReadValue(in, record.m_modification_id);
            ReadValue(in, record.m_type);

            ReadValue(in, record.m_affected_bounds.m_min.m_x);
            ReadValue(in, record.m_affected_bounds.m_min.m_y);
            ReadValue(in, record.m_affected_bounds.m_min.m_z);
            ReadValue(in, record.m_affected_bounds.m_max.m_x);
            ReadValue(in, record.m_affected_bounds.m_max.m_y);
            ReadValue(in, record.m_affected_bounds.m_max.m_z);

            ReadValue(in, record.m_subsystem_version);
            ReadValue(in, record.m_payload_value);

            mod_mgr.LoadRecord(record);
        }

        // 4. Checksum
        uint32_t dummy_checksum;
        ReadValue(in, dummy_checksum);

        return true;
    }
}