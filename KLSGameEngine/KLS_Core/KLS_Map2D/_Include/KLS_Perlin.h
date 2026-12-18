#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_RNG.h>

namespace KLS
{
    class KLS_PerlinNoise
    {
    public:
        KLS_PerlinNoise(uint64_t world_seed, uint32_t generator_version, uint32_t subsystem_id);

        // Returns a value in [-1.0, 1.0] for a given world coordinate
        float Noise2D(float x, float z) const;

        // Multi-octave fractal Brownian motion
        float FBM(float x, float z, int octaves, float lacunarity, float gain) const;

    private:
        uint64_t m_world_seed;
        uint32_t m_generator_version;
        uint32_t m_subsystem_id;

        // Deterministic per-integer-tile gradient hash
        // Returns a pseudo-random gradient vector for a given lattice cell
        void GetGradient(int32_t ix, int32_t iz, float& gx, float& gz) const;
    };
}