#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>

namespace KLS
{
    // Philox-4x32-10 implementation for deterministic generation
    class KLS_GenRNG
    {
    public:
        KLS_GenRNG(uint64_t seed, uint64_t stream_id);

        uint32_t NextUInt32();
        float NextFloat();

        static uint64_t HashCombine(uint64_t a, uint64_t b);
        static uint64_t DeriveStream(uint64_t world_seed, uint32_t generator_version, uint32_t subsystem_id, int64_t cx, int64_t cz);

    private:
        void GenerateBlock();
        uint32_t m_counter[4];
        uint32_t m_key[2];
        uint32_t m_block[4];
        int m_index;
    };
}