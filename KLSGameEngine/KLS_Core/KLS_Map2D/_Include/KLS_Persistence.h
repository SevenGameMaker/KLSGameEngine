#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>
#include <string>
#include <vector>
#include <fstream>

namespace KLS
{
    struct KLS_WorldDefinition
    {
        uint64_t m_world_seed;
        uint32_t m_generator_version;
        uint32_t m_format_version;

        KLS_WorldDefinition() : m_world_seed(0), m_generator_version(1), m_format_version(1) {}
    };

    class KLS_PersistenceManager
    {
    public:
        KLS_PersistenceManager();
        ~KLS_PersistenceManager();

        // Save the entire world state (Definition + Snapshot + Journal)
        bool SaveWorld(
            const std::string& filepath,
            const KLS_WorldDefinition& world_def,
            const KLS_TerrainManager& terrain,
            const KLS_ModificationManager& mod_mgr);

        // Load the world state
        bool LoadWorld(
            const std::string& filepath,
            KLS_WorldDefinition& out_world_def,
            KLS_TerrainManager& terrain,
            KLS_ModificationManager& mod_mgr);

        // Helper to calculate checksums
        static uint32_t CalculateChecksum(const std::vector<uint8_t>& data);
    };
}