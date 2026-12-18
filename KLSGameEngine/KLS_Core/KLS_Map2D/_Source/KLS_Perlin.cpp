#include <KLS_Core/KLS_Map2D/_Include/KLS_Perlin.h>
#include <cmath>

namespace KLS
{
    // Fade function for smooth interpolation (6t^5 - 15t^4 + 10t^3)
    static inline float Fade(float t)
    {
        return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    }

    // Linear interpolation
    static inline float Lerp(float a, float b, float t)
    {
        return a + t * (b - a);
    }

    KLS_PerlinNoise::KLS_PerlinNoise(uint64_t world_seed, uint32_t generator_version, uint32_t subsystem_id)
        : m_world_seed(world_seed), m_generator_version(generator_version), m_subsystem_id(subsystem_id)
    {}

    void KLS_PerlinNoise::GetGradient(int32_t ix, int32_t iz, float& gx, float& gz) const
    {
        // Use our Philox RNG seeded deterministically by lattice coordinate
        uint64_t stream = KLS_GenRNG::DeriveStream(m_world_seed, m_generator_version, m_subsystem_id, ix, iz);
        KLS_GenRNG rng(m_world_seed, stream);

        // Generate a random angle and convert to a unit gradient vector
        float angle = rng.NextFloat() * 6.2831853f; // 2*PI
        gx = std::cos(angle);
        gz = std::sin(angle);
    }

    float KLS_PerlinNoise::Noise2D(float x, float z) const
    {
        // Integer lattice cell
        int32_t ix0 = static_cast<int32_t>(std::floor(x));
        int32_t iz0 = static_cast<int32_t>(std::floor(z));
        int32_t ix1 = ix0 + 1;
        int32_t iz1 = iz0 + 1;

        // Fractional position within the cell
        float fx = x - static_cast<float>(ix0);
        float fz = z - static_cast<float>(iz0);

        // Gradients at the four corners
        float g00x, g00z, g10x, g10z, g01x, g01z, g11x, g11z;
        GetGradient(ix0, iz0, g00x, g00z);
        GetGradient(ix1, iz0, g10x, g10z);
        GetGradient(ix0, iz1, g01x, g01z);
        GetGradient(ix1, iz1, g11x, g11z);

        // Dot products of gradient and distance vectors
        float d00 = g00x * fx + g00z * fz;
        float d10 = g10x * (fx - 1.0f) + g10z * fz;
        float d01 = g01x * fx + g01z * (fz - 1.0f);
        float d11 = g11x * (fx - 1.0f) + g11z * (fz - 1.0f);

        // Smooth interpolation
        float u = Fade(fx);
        float v = Fade(fz);

        float nx0 = Lerp(d00, d10, u);
        float nx1 = Lerp(d01, d11, u);
        return Lerp(nx0, nx1, v);
    }

    float KLS_PerlinNoise::FBM(float x, float z, int octaves, float lacunarity, float gain) const
    {
        float total = 0.0f;
        float amplitude = 1.0f;
        float frequency = 1.0f;
        float max_value = 0.0f;

        for (int i = 0; i < octaves; ++i)
        {
            total += Noise2D(x * frequency, z * frequency) * amplitude;
            max_value += amplitude;
            amplitude *= gain;
            frequency *= lacunarity;
        }

        // Normalize to [-1, 1]
        return max_value > 0.0f ? total / max_value : 0.0f;
    }
}