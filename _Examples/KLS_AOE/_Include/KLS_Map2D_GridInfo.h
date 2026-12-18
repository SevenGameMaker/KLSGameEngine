#pragma once

#include <glm/glm.hpp>
#include <cstdint>

namespace KLS::core
{
    // Plain description of a layer's grid overlay.
    // No assets, no ECS, no mesh types — only map facts.
    struct KLS_Map2D_GridInfo final
    {
        glm::vec2     m_Origin = glm::vec2(0.0f);  // world corner of cell (0,0)
        glm::vec2     m_Extent = glm::vec2(0.0f);  // true grid size = cellCount * cellSize
        glm::vec2     m_CellSize = glm::vec2(0.0f);  // world units per cell (X, Z)
        std::uint32_t m_CellCountX = 0;
        std::uint32_t m_CellCountZ = 0;
        float         m_LineWidth = 1.5f;             // world units

        bool isValid() const noexcept
        {
            return m_CellCountX > 0 && m_CellCountZ > 0 &&
                m_CellSize.x > 0.0f && m_CellSize.y > 0.0f &&
                m_Extent.x > 0.0f && m_Extent.y > 0.0f &&
                m_LineWidth > 0.0f;
        }
    };
}