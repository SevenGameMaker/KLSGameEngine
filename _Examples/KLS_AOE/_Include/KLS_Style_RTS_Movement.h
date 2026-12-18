#pragma once

// ============================================================
// RTS movement helpers (post-refactor).
//
// Goal regions, ring expansion, cell claiming. All entity
// occupancy is provided via callbacks — this header does not
// touch the layer's occupancy (there is none).
// ============================================================

#include <glm/glm.hpp>

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Style_RTS.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_FlowField.h>

#include <cstdint>
#include <cmath>
#include <functional>
#include <vector>

namespace KLS
{
    namespace rts
    {
        // ============================================================
        // Move goal region.
        // ============================================================
        struct MoveGoal
        {
            KLS::core::KLS_Map2D_CellCoord m_Center{};
            uint32_t                        m_Radius = 0;
            bool                            m_Active = false;
        };

        inline uint32_t computeGoalRadius(size_t entityCount,
            uint32_t maxRadius = 6) noexcept
        {
            if (entityCount <= 1) return 0;
            const uint32_t side = static_cast<uint32_t>(
                std::ceil(std::sqrt(static_cast<double>(entityCount))));
            const uint32_t r = (side > 1) ? (side - 1) : 0;
            return (r < maxRadius) ? r : maxRadius;
        }

        // ============================================================
        // Callback types
        // ============================================================
        // Cell availability: returns true if `cell` is not occupied by
        // any entity other than `selfSlot` and is not reserved.
        using IsCellAvailableFn =
            std::function<bool(const KLS::core::KLS_Map2D_CellCoord&, uint32_t selfSlot)>;

        // ============================================================
        // Find nearest free cell using a caller-supplied availability
        // predicate plus layer passability.
        // ============================================================
        inline bool findNearestFreeCellCallback(
            const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& desired,
            uint32_t selfSlot,
            uint32_t maxRadius,
            const IsCellAvailableFn& isAvailable,
            KLS::core::KLS_Map2D_CellCoord& out)
        {
            return layer.findNearestCell(desired, maxRadius,
                [&layer, selfSlot, &isAvailable](const KLS::core::KLS_Map2D_CellCoord& c) -> bool
                {
                    if (!isPassable(layer, c)) return false;
                    return isAvailable(c, selfSlot);
                },
                out);
        }

        // ============================================================
        // Find nearest free cell without occupancy check (passability
        // only). Used by the spawner where the entity does not yet
        // exist.
        // ============================================================
        inline bool findNearestFreeCell(
            const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& desired,
            uint32_t maxRadius,
            KLS::core::KLS_Map2D_CellCoord& out)
        {
            return layer.findNearestCell(desired, maxRadius,
                [&layer](const KLS::core::KLS_Map2D_CellCoord& c) -> bool
                {
                    return isPassable(layer, c);
                },
                out);
        }

        // ============================================================
        // Claim a cell within a goal region.
        // `isAvailable(cell, selfSlot)` must return true if the cell is
        // free of other occupants AND not already reserved.
        // ============================================================
        inline bool claimCellInGoalRegion(
            const KLS::core::KLS_Map2D_Layer& layer,
            const MoveGoal& goal,
            uint32_t selfSlot,
            const IsCellAvailableFn& isAvailable,
            KLS::core::KLS_Map2D_CellCoord& out)
        {
            return layer.findNearestCell(goal.m_Center, goal.m_Radius,
                [&layer, selfSlot, &isAvailable](const KLS::core::KLS_Map2D_CellCoord& c) -> bool
                {
                    if (!isPassable(layer, c)) return false;
                    return isAvailable(c, selfSlot);
                },
                out);
        }

        // ============================================================
        // Footprint top-left cell from a centered anchor. For 1×1,
        // returns the cell the anchor is in.
        // ============================================================
        inline KLS::core::KLS_Map2D_CellCoord cellOriginFromAnchor(
            const glm::vec2& anchor,
            const KLS::core::KLS_Map2D_Layer& layer,
            uint8_t sizeX, uint8_t sizeZ)
        {
            KLS::core::KLS_Map2D_CellCoord center;
            if (!layer.worldToCell(anchor, center))
                return KLS::core::KLS_Map2D_CellCoord{ 0, 0 };

            const int32_t hx = (static_cast<int32_t>(sizeX) - 1) / 2;
            const int32_t hz = (static_cast<int32_t>(sizeZ) - 1) / 2;
            const int32_t ox = static_cast<int32_t>(center.m_X) - hx;
            const int32_t oz = static_cast<int32_t>(center.m_Z) - hz;

            KLS::core::KLS_Map2D_CellCoord out;
            out.m_X = static_cast<uint32_t>(ox < 0 ? 0 : ox);
            out.m_Z = static_cast<uint32_t>(oz < 0 ? 0 : oz);
            return out;
        }

        // ============================================================
        // Anchor (footprint center) from top-left origin.
        // ============================================================
        inline glm::vec2 anchorFromCellOrigin(
            const KLS::core::KLS_Map2D_Layer& layer,
            const KLS::core::KLS_Map2D_CellCoord& origin,
            uint8_t sizeX, uint8_t sizeZ)
        {
            const float hx = static_cast<float>(static_cast<int32_t>(sizeX) - 1) * 0.5f;
            const float hz = static_cast<float>(static_cast<int32_t>(sizeZ) - 1) * 0.5f;
            return layer.cellToWorld(origin) + layer.cellDeltaToWorld(glm::vec2(hx, hz));
        }

    } // namespace rts
} // namespace KLS