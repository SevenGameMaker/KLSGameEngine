#pragma once

// ============================================================
// RTS genre layer.
//
// Provides the vocabulary that turns generic KLS_Map2D cells into
// RTS terrain: flags, terrain types, authored tile format, painting,
// and traversal-query factories for the flow field.
//
// Nothing here is known to KLS_Map2D, KLS_FlowField, or
// KLS_VisibilityGrid. They see only m_UserTag, m_UserFlags, m_Cost.
// ============================================================

#include <glm/glm.hpp>

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_FlowField.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_VisibilityGrid.h>

#include <cstdint>

namespace KLS
{
    namespace rts
    {
        // ============================================================
        // Cell flags (16-bit, RTS semantics).
        // ============================================================
        enum class RTS_CellFlags : uint16_t
        {
            Passable = 1 << 0,
            Water = 1 << 1,
            Hazard = 1 << 2,
            Cliff = 1 << 3,
            NoBuild = 1 << 4,
            NoFly = 1 << 5,
            Road = 1 << 6,
            Forest = 1 << 7,
            Resource = 1 << 8,
            Chokepoint = 1 << 9,
            NoTraverse = 1 << 10,
            BlocksVision = 1 << 11,

            Walkable = Passable,
            NoWalk = NoTraverse,
        };

        constexpr RTS_CellFlags operator|(RTS_CellFlags a, RTS_CellFlags b) noexcept
        {
            return static_cast<RTS_CellFlags>(static_cast<uint16_t>(a) | static_cast<uint16_t>(b));
        }
        constexpr RTS_CellFlags operator&(RTS_CellFlags a, RTS_CellFlags b) noexcept
        {
            return static_cast<RTS_CellFlags>(static_cast<uint16_t>(a) & static_cast<uint16_t>(b));
        }
        constexpr RTS_CellFlags operator~(RTS_CellFlags v) noexcept
        {
            return static_cast<RTS_CellFlags>(~static_cast<uint16_t>(v));
        }
        inline RTS_CellFlags& operator|=(RTS_CellFlags& a, RTS_CellFlags b) noexcept
        {
            a = a | b; return a;
        }
        inline RTS_CellFlags& operator&=(RTS_CellFlags& a, RTS_CellFlags b) noexcept
        {
            a = a & b; return a;
        }

        constexpr bool hasFlag(RTS_CellFlags f, RTS_CellFlags bit) noexcept
        {
            return (f & bit) != RTS_CellFlags(0);
        }

        // ============================================================
        // Terrain tags (16-bit, RTS semantics).
        // ============================================================
        enum class RTS_TerrainType : uint16_t
        {
            Grass = 0,
            Forest = 1,
            Road = 2,
            Water = 3,
            Cliff = 4,
            Sand = 5,
            Rock = 6,
            Gold = 7,
            Stone = 8,
            StealthForest = 9,
        };

        // ============================================================
        // Authored tile.
        // ============================================================
        struct RtsTile
        {
            RTS_TerrainType m_Type = RTS_TerrainType::Grass;
            bool            m_Passable = true;
            bool            m_Water = false;
            bool            m_Road = false;
            bool            m_Forest = false;
            bool            m_NoBuild = false;
            bool            m_Cliff = false;
            bool            m_Resource = false;
            bool            m_BlocksVision = false;
        };

        // ============================================================
        // Queries.
        // ============================================================
        inline bool isPassable(const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& c) noexcept
        {
            const uint16_t f = layer.getUserFlags(c);
            if (f & static_cast<uint16_t>(RTS_CellFlags::NoTraverse)) return false;
            if (!(f & static_cast<uint16_t>(RTS_CellFlags::Passable))) return false;
            return layer.getCost(c) != 255;
        }

        inline bool isPassableStatic(const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& c) noexcept
        {
            return isPassable(layer, c);
        }

        inline bool isPlaceable(const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& c) noexcept
        {
            const uint16_t f = layer.getUserFlags(c);
            return (f & static_cast<uint16_t>(RTS_CellFlags::NoBuild)) == 0
                && (f & static_cast<uint16_t>(RTS_CellFlags::Water)) == 0
                && (f & static_cast<uint16_t>(RTS_CellFlags::Cliff)) == 0;
        }

        inline bool isResourceNode(const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& c) noexcept
        {
            return (layer.getUserFlags(c) &
                static_cast<uint16_t>(RTS_CellFlags::Resource)) != 0;
        }

        inline bool blocksVision(const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& c) noexcept
        {
            return (layer.getUserFlags(c) &
                static_cast<uint16_t>(RTS_CellFlags::BlocksVision)) != 0;
        }

        inline uint8_t getMoveCost(const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& c) noexcept
        {
            return layer.getCost(c);
        }

        [[deprecated("Use isPassable")]]
        inline bool isWalkable(const KLS::core::KLS_Map2D_Layer& l,
            const KLS::core::KLS_Map2D_CellCoord& c) noexcept
        {
            return isPassable(l, c);
        }

        [[deprecated("Use isPlaceable")]]
        inline bool isBuildable(const KLS::core::KLS_Map2D_Layer& l,
            const KLS::core::KLS_Map2D_CellCoord& c) noexcept
        {
            return isPlaceable(l, c);
        }

        // ============================================================
        // Painting.
        // ============================================================
        inline void paintCell(KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& c,
            const RtsTile& tile)
        {
            uint16_t flags = 0;
            if (tile.m_Passable)     flags |= static_cast<uint16_t>(RTS_CellFlags::Passable);
            if (tile.m_Water)        flags |= static_cast<uint16_t>(RTS_CellFlags::Water);
            if (tile.m_Road)         flags |= static_cast<uint16_t>(RTS_CellFlags::Road);
            if (tile.m_Forest)       flags |= static_cast<uint16_t>(RTS_CellFlags::Forest);
            if (tile.m_NoBuild)      flags |= static_cast<uint16_t>(RTS_CellFlags::NoBuild);
            if (tile.m_Cliff)        flags |= static_cast<uint16_t>(RTS_CellFlags::Cliff);
            if (tile.m_Resource)     flags |= static_cast<uint16_t>(RTS_CellFlags::Resource);
            if (tile.m_BlocksVision) flags |= static_cast<uint16_t>(RTS_CellFlags::BlocksVision);

            uint8_t cost = 1;
            if (!tile.m_Passable)      cost = 255;
            else if (tile.m_Cliff)     cost = 255;
            else if (tile.m_Water)     cost = 255;
            else if (tile.m_Road)      cost = 1;
            else if (tile.m_Forest)    cost = 3;

            layer.setUserFlags(c, flags);
            layer.setUserTag(c, static_cast<uint16_t>(tile.m_Type));
            layer.setCost(c, cost);
        }

        // ============================================================
        // Flow-field traversal query factory.
        // ============================================================
        inline KLS::core::KLS_FlowField_TraversalQuery
            makeRtsQuery(const KLS::core::KLS_Map2D_Layer& /*layer*/)
        {
            return KLS::core::KLS_FlowField_TraversalQuery::FromLayer();
        }

        // ============================================================
        // Vision blocking predicate for KLS_VisibilityGrid::revealBatchLoS.
        // ============================================================
        inline bool blocksVisionPredicate(const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& c,
            void* /*userData*/)
        {
            return blocksVision(layer, c);
        }

    } // namespace rts
} // namespace KLS