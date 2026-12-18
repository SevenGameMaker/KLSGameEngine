#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_RNG.h>

namespace KLS
{
    constexpr uint32_t PHILOX_M0 = 0xD2511F53;
    constexpr uint32_t PHILOX_M1 = 0xCD9E8D57;
    constexpr uint32_t PHILOX_W0 = 0x9E3779B9;
    constexpr uint32_t PHILOX_W1 = 0xBB67AE85;

    inline void MultiplyHighLow(uint32_t a, uint32_t b, uint32_t& hi, uint32_t& lo)
    {
        uint64_t p = static_cast<uint64_t>(a) * static_cast<uint64_t>(b);
        hi = static_cast<uint32_t>(p >> 32);
        lo = static_cast<uint32_t>(p & 0xFFFFFFFF);
    }

    KLS_GenRNG::KLS_GenRNG(uint64_t seed, uint64_t stream_id)
        : m_index(4)
    {
        m_key[0] = static_cast<uint32_t>(seed & 0xFFFFFFFF);
        m_key[1] = static_cast<uint32_t>(seed >> 32);

        m_counter[0] = 0;
        m_counter[1] = 0;
        m_counter[2] = static_cast<uint32_t>(stream_id & 0xFFFFFFFF);
        m_counter[3] = static_cast<uint32_t>(stream_id >> 32);
    }

    void KLS_GenRNG::GenerateBlock()
    {
        uint32_t c0 = m_counter[0];
        uint32_t c1 = m_counter[1];
        uint32_t c2 = m_counter[2];
        uint32_t c3 = m_counter[3];
        uint32_t k0 = m_key[0];
        uint32_t k1 = m_key[1];

        for (int i = 0; i < 10; ++i)
        {
            uint32_t hi0, lo0, hi1, lo1;
            MultiplyHighLow(PHILOX_M0, c0, hi0, lo0);
            MultiplyHighLow(PHILOX_M1, c2, hi1, lo1);

            uint32_t n0 = hi1 ^ c1 ^ k0;
            uint32_t n1 = lo1 ^ c2;
            uint32_t n2 = hi0 ^ c3 ^ k1;
            uint32_t n3 = lo0 ^ c0;

            c0 = n0; c1 = n1; c2 = n2; c3 = n3;

            if (i < 9)
            {
                k0 += PHILOX_W0;
                k1 += PHILOX_W1;
            }
        }

        m_block[0] = c0;
        m_block[1] = c1;
        m_block[2] = c2;
        m_block[3] = c3;

        m_counter[0]++;
        if (m_counter[0] == 0) m_counter[1]++;
    }

    uint32_t KLS_GenRNG::NextUInt32()
    {
        if (m_index >= 4)
        {
            GenerateBlock();
            m_index = 0;
        }
        return m_block[m_index++];
    }

    float KLS_GenRNG::NextFloat()
    {
        return static_cast<float>(NextUInt32()) / 4294967296.0f;
    }

    uint64_t KLS_GenRNG::HashCombine(uint64_t a, uint64_t b)
    {
        a ^= b + 0x9e3779b97f4a7c15ULL + (a << 6) + (a >> 2);
        return a;
    }

    uint64_t KLS_GenRNG::DeriveStream(uint64_t world_seed, uint32_t generator_version, uint32_t subsystem_id, int64_t cx, int64_t cz)
    {
        uint64_t h = HashCombine(world_seed, generator_version);
        h = HashCombine(h, subsystem_id);
        h = HashCombine(h, static_cast<uint64_t>(cx));
        h = HashCombine(h, static_cast<uint64_t>(cz));
        return h;
    }
}