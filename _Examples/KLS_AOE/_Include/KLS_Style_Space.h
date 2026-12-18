#pragma once

// ============================================================
// Space exploration game layer: domain vocabulary on top of KLS_Map2D.
//
// Completely disjoint from the RTS vocabulary. Same base class.
// ============================================================

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_FlowField.h>

#include <cstdint>
#include <vector>

namespace KLS::space
{
    // ---- Cell flags (16-bit, game-defined) ----
    enum class Space_CellFlags : uint16_t
    {
        Passable = 1 << 0,
        Nebula = 1 << 1,
        Hostile = 1 << 2,
        NoFTL = 1 << 3,   // FTL fleets cannot enter
        GravityWell = 1 << 4,   // slows FTL
        Star = 1 << 5,   // star node (blocks, host)
        Planet = 1 << 6,   // planet node (blocks, landable)
        Asteroid = 1 << 7,   // asteroid field (hostile)
        Wormhole = 1 << 8,   // bidirectional FTL shortcut
        Anomaly = 1 << 9,   // surveyable
        Unexplored = 1 << 10,  // hidden from player (fog)
    };

    // ---- Cell tags (16-bit, game-defined) ----
    enum class Space_CellType : uint16_t
    {
        Empty = 0,
        Star = 1,
        Planet = 2,
        Asteroid = 3,
        Nebula = 4,
        Wormhole = 5,
        Anomaly = 6,
        Debris = 7,
    };

    // ---- Convenience wrappers ----
    inline bool isPassable(const core::KLS_Map2D_Layer& layer,
        const core::KLS_Map2D_CellCoord& c) noexcept
    {
        return (layer.getUserFlags(c) & static_cast<uint16_t>(Space_CellFlags::Passable)) != 0;
    }

    inline bool isFTLBlocked(const core::KLS_Map2D_Layer& layer,
        const core::KLS_Map2D_CellCoord& c) noexcept
    {
        return (layer.getUserFlags(c) & static_cast<uint16_t>(Space_CellFlags::NoFTL)) != 0;
    }

    inline bool isHostile(const core::KLS_Map2D_Layer& layer,
        const core::KLS_Map2D_CellCoord& c) noexcept
    {
        return (layer.getUserFlags(c) & static_cast<uint16_t>(Space_CellFlags::Hostile)) != 0;
    }

    inline bool isStarNode(const core::KLS_Map2D_Layer& layer,
        const core::KLS_Map2D_CellCoord& c) noexcept
    {
        return (layer.getUserFlags(c) & static_cast<uint16_t>(Space_CellFlags::Star)) != 0;
    }

    inline bool isUnexplored(const core::KLS_Map2D_Layer& layer,
        const core::KLS_Map2D_CellCoord& c) noexcept
    {
        return (layer.getUserFlags(c) & static_cast<uint16_t>(Space_CellFlags::Unexplored)) != 0;
    }

    // ---- Flow field queries ----

    // Standard query for slow (sublight) fleets — cost from layer,
    // blocked by stars/planets/asteroids.
    inline core::KLS_FlowField_TraversalQuery makeSublightQuery(const core::KLS_Map2D_Layer& layer)
    {
        core::KLS_FlowField_TraversalQuery q = core::KLS_FlowField_TraversalQuery::FromLayer();
        q.m_IsBlocked = [&layer](const core::KLS_Map2D_CellCoord& c) -> bool
            {
                const uint16_t f = layer.getUserFlags(c);
                const uint16_t blocked =
                    static_cast<uint16_t>(Space_CellFlags::Star)
                    | static_cast<uint16_t>(Space_CellFlags::Planet)
                    | static_cast<uint16_t>(Space_CellFlags::Asteroid);
                return (f & blocked) != 0;
            };
        return q;
    }

    // FTL query — cheap across empty space, expensive in gravity wells,
    // hard-blocked in NoFTL zones and on astronomical bodies.
    inline core::KLS_FlowField_TraversalQuery makeFTLQuery(const core::KLS_Map2D_Layer& layer)
    {
        core::KLS_FlowField_TraversalQuery q;
        q.m_UseLayerCostFastPath = false;
        q.m_GetCost = [&layer](const core::KLS_Map2D_CellCoord& c) -> uint8_t
            {
                const uint16_t f = layer.getUserFlags(c);
                if (f & static_cast<uint16_t>(Space_CellFlags::NoFTL))
                    return 255;
                if (f & (static_cast<uint16_t>(Space_CellFlags::Star) |
                    static_cast<uint16_t>(Space_CellFlags::Planet) |
                    static_cast<uint16_t>(Space_CellFlags::Asteroid)))
                    return 255;

                // Base cost 1; nebula slows FTL, gravity wells cost more.
                uint8_t cost = 1;
                if (f & static_cast<uint16_t>(Space_CellFlags::Nebula))
                    cost += 4;
                if (f & static_cast<uint16_t>(Space_CellFlags::GravityWell))
                    cost += 2;
                return cost;
            };
        return q;
    }

    // ---- Painting helper: apply space tile data to the layer ----
    struct SpaceTile
    {
        Space_CellType m_Type = Space_CellType::Empty;
        bool           m_Passable = true;
        bool           m_Nebula = false;
        bool           m_Hostile = false;
        bool           m_NoFTL = false;
        bool           m_GravityWell = false;
        bool           m_Star = false;
        bool           m_Planet = false;
        bool           m_Asteroid = false;
        bool           m_Wormhole = false;
        bool           m_Anomaly = false;
        bool           m_Unexplored = false;
    };

    inline void paintCell(core::KLS_Map2D_Layer& layer,
        const core::KLS_Map2D_CellCoord& c,
        const SpaceTile& tile)
    {
        uint16_t flags = 0;
        if (tile.m_Passable)    flags |= static_cast<uint16_t>(Space_CellFlags::Passable);
        if (tile.m_Nebula)      flags |= static_cast<uint16_t>(Space_CellFlags::Nebula);
        if (tile.m_Hostile)     flags |= static_cast<uint16_t>(Space_CellFlags::Hostile);
        if (tile.m_NoFTL)       flags |= static_cast<uint16_t>(Space_CellFlags::NoFTL);
        if (tile.m_GravityWell) flags |= static_cast<uint16_t>(Space_CellFlags::GravityWell);
        if (tile.m_Star)        flags |= static_cast<uint16_t>(Space_CellFlags::Star);
        if (tile.m_Planet)      flags |= static_cast<uint16_t>(Space_CellFlags::Planet);
        if (tile.m_Asteroid)    flags |= static_cast<uint16_t>(Space_CellFlags::Asteroid);
        if (tile.m_Wormhole)    flags |= static_cast<uint16_t>(Space_CellFlags::Wormhole);
        if (tile.m_Anomaly)     flags |= static_cast<uint16_t>(Space_CellFlags::Anomaly);
        if (tile.m_Unexplored)  flags |= static_cast<uint16_t>(Space_CellFlags::Unexplored);

        // Sublight cost: empty = 1, nebula = 2, asteroid/star/planet = blocked.
        uint8_t cost = 1;
        if (!tile.m_Passable)   cost = 255;
        else if (tile.m_Star || tile.m_Planet || tile.m_Asteroid) cost = 255;
        else if (tile.m_Nebula) cost = 2;

        layer.setUserFlags(c, flags);
        layer.setUserTag(c, static_cast<uint16_t>(tile.m_Type));
        layer.setCost(c, cost);
    }
}