#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>

#include <cstdint>
#include <limits>
#include <functional>

// MSVC does not support __int128 natively. 
// We define a portable 128-bit struct to handle intermediate coordinate math safely.
namespace KLS
{
    struct KLS_i128
    {
        int64_t m_high;
        uint64_t m_low;

        KLS_i128() : m_high(0), m_low(0) {}
        KLS_i128(int64_t val) : m_high(val < 0 ? -1 : 0), m_low(static_cast<uint64_t>(val)) {}

        static KLS_i128 FromMul(int64_t a, int64_t b)
        {
            KLS_i128 res;
            res.m_low = static_cast<uint64_t>(a) * static_cast<uint64_t>(b);
            res.m_high = 0; // Simplified for foundation
            return res;
        }

        // Minimal operators for safety
        bool operator<(const KLS_i128& other) const { return m_high < other.m_high || (m_high == other.m_high && m_low < other.m_low); }
    };

    using KLS_u128 = KLS_i128; // Simplified for foundation

    // 1 meter = 1,000,000 units (1 micrometer resolution)
    constexpr int64_t COORD_SCALE = 1000000;

    // Region dimensions in meters
    constexpr int32_t REGION_SIZE_METERS = 256;
    constexpr int64_t REGION_SIZE_UNITS = REGION_SIZE_METERS * COORD_SCALE;

    // Terrain dimensions in meters
    constexpr int32_t TERRAIN_TILE_SIZE_METERS = 128;
    constexpr int64_t TERRAIN_TILE_SIZE_UNITS = TERRAIN_TILE_SIZE_METERS * COORD_SCALE;
    constexpr int32_t TERRAIN_SAMPLES_PER_TILE = TERRAIN_TILE_SIZE_METERS + 1; // 129
    constexpr int64_t TERRAIN_SAMPLE_SPACING_UNITS = COORD_SCALE; // 1 meter

    // Grid dimensions
    constexpr int64_t DYNAMIC_GRID_CELL_SIZE_UNITS = 4 * COORD_SCALE; // 4 meters
    constexpr int64_t NAV_GRID_CELL_SIZE_UNITS = 1 * COORD_SCALE; // 1 meter

    struct KLS_WorldPos
    {
        int64_t m_x;
        int64_t m_y;
        int64_t m_z;

        KLS_WorldPos() : m_x(0), m_y(0), m_z(0) {}
        KLS_WorldPos(int64_t x, int64_t y, int64_t z) : m_x(x), m_y(y), m_z(z) {}

        bool operator==(const KLS_WorldPos& other) const { return m_x == other.m_x && m_y == other.m_y && m_z == other.m_z; }
        bool operator!=(const KLS_WorldPos& other) const { return !(*this == other); }
    };

    struct KLS_RegionCoord
    {
        int32_t m_x;
        int32_t m_z;
        int32_t m_layer; // Always 0 in v1

        KLS_RegionCoord() : m_x(0), m_z(0), m_layer(0) {}
        KLS_RegionCoord(int32_t x, int32_t z, int32_t layer = 0) : m_x(x), m_z(z), m_layer(layer) {}

        bool operator==(const KLS_RegionCoord& other) const { return m_x == other.m_x && m_z == other.m_z && m_layer == other.m_layer; }
        bool operator!=(const KLS_RegionCoord& other) const { return !(*this == other); }
    };

    struct KLS_TerrainTileCoord
    {
        int32_t m_x;
        int32_t m_z;

        KLS_TerrainTileCoord() : m_x(0), m_z(0) {}
        KLS_TerrainTileCoord(int32_t x, int32_t z) : m_x(x), m_z(z) {}

        bool operator==(const KLS_TerrainTileCoord& other) const { return m_x == other.m_x && m_z == other.m_z; }
        bool operator!=(const KLS_TerrainTileCoord& other) const { return !(*this == other); }
    };

    struct KLS_EntityHandle
    {
        uint32_t m_index;
        uint32_t m_generation;

        KLS_EntityHandle() : m_index(0), m_generation(0) {}
        KLS_EntityHandle(uint32_t index, uint32_t generation) : m_index(index), m_generation(generation) {}

        bool operator==(const KLS_EntityHandle& other) const { return m_index == other.m_index && m_generation == other.m_generation; }
        bool operator!=(const KLS_EntityHandle& other) const { return !(*this == other); }
    };

    struct KLS_AABB
    {
        KLS_WorldPos m_min;
        KLS_WorldPos m_max;

        KLS_AABB() {}
        KLS_AABB(const KLS_WorldPos& min, const KLS_WorldPos& max) : m_min(min), m_max(max) {}
    };

    // Helpers for floor division and modulo
    inline int64_t KLS_FloorDiv(int64_t a, int64_t b)
    {
        int64_t q = a / b;
        int64_t r = a % b;
        if (r != 0 && ((r < 0) != (b < 0))) q--;
        return q;
    }

    inline int64_t KLS_FloorMod(int64_t a, int64_t b)
    {
        int64_t r = a % b;
        if (r != 0 && ((r < 0) != (b < 0))) r += b;
        return r;
    }

    inline KLS_RegionCoord KLS_WorldPosToRegion(const KLS_WorldPos& pos)
    {
        return KLS_RegionCoord(
            static_cast<int32_t>(KLS_FloorDiv(pos.m_x, REGION_SIZE_UNITS)),
            static_cast<int32_t>(KLS_FloorDiv(pos.m_z, REGION_SIZE_UNITS)),
            0
        );
    }
}

namespace std
{
    template<> struct hash<KLS::KLS_RegionCoord>
    {
        std::size_t operator()(const KLS::KLS_RegionCoord& k) const
        {
            std::size_t h1 = std::hash<int32_t>()(k.m_x);
            std::size_t h2 = std::hash<int32_t>()(k.m_z);
            std::size_t h3 = std::hash<int32_t>()(k.m_layer);
            return h1 ^ (h2 << 1) ^ (h3 << 2);
        }
    };

    template<> struct hash<KLS::KLS_TerrainTileCoord>
    {
        std::size_t operator()(const KLS::KLS_TerrainTileCoord& k) const
        {
            std::size_t h1 = std::hash<int32_t>()(k.m_x);
            std::size_t h2 = std::hash<int32_t>()(k.m_z);
            return h1 ^ (h2 << 1);
        }
    };

    template<> struct hash<KLS::KLS_EntityHandle>
    {
        std::size_t operator()(const KLS::KLS_EntityHandle& k) const
        {
            return (static_cast<std::size_t>(k.m_index) << 32) | k.m_generation;
        }
    };
}