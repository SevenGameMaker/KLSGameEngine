#include <KLS_Core/KLS_Map2D/_Include/KLS_StaticBuildingCache.h>

#include <algorithm>

namespace KLS
{
    namespace core
    {
        void KLS_StaticBuildingCache::Create(uint32_t cellCountX, uint32_t cellCountZ)
        {
            Cleanup();
            m_CellCountX = cellCountX;
            m_CellCountZ = cellCountZ;
            try
            {
                m_Cells.assign(static_cast<size_t>(cellCountX) * cellCountZ, 0);
            }
            catch (...)
            {
                Cleanup();
            }
        }

        void KLS_StaticBuildingCache::Cleanup()
        {
            m_Cells.clear();
            m_Cells.shrink_to_fit();
            m_CellCountX = 0;
            m_CellCountZ = 0;
        }

        bool KLS_StaticBuildingCache::IsInitialized() const noexcept
        {
            return !m_Cells.empty();
        }

        uint32_t KLS_StaticBuildingCache::CellIndex(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return static_cast<uint32_t>(c.m_Z) * m_CellCountX + c.m_X;
        }

        bool KLS_StaticBuildingCache::IsValidCell(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return c.m_X < m_CellCountX && c.m_Z < m_CellCountZ;
        }

        void KLS_StaticBuildingCache::AddBuilding(uint32_t slot,
            const KLS_Map2D_CellCoord& origin,
            uint8_t sizeX, uint8_t sizeZ)
        {
            for (uint32_t z = 0; z < sizeZ; ++z)
                for (uint32_t x = 0; x < sizeX; ++x)
                {
                    KLS_Map2D_CellCoord c{ origin.m_X + x, origin.m_Z + z };
                    if (IsValidCell(c)) m_Cells[CellIndex(c)] = slot;
                }
        }

        void KLS_StaticBuildingCache::RemoveBuilding(uint32_t slot,
            const KLS_Map2D_CellCoord& origin,
            uint8_t sizeX, uint8_t sizeZ)
        {
            for (uint32_t z = 0; z < sizeZ; ++z)
                for (uint32_t x = 0; x < sizeX; ++x)
                {
                    KLS_Map2D_CellCoord c{ origin.m_X + x, origin.m_Z + z };
                    if (!IsValidCell(c)) continue;
                    if (m_Cells[CellIndex(c)] == slot) m_Cells[CellIndex(c)] = 0;
                }
        }

        uint32_t KLS_StaticBuildingCache::GetBuildingAt(const KLS_Map2D_CellCoord& c) const noexcept
        {
            if (!IsValidCell(c)) return 0;
            return m_Cells[CellIndex(c)];
        }

        void KLS_StaticBuildingCache::GetBuildingsInRect(const KLS_Map2D_CellCoord& min,
            const KLS_Map2D_CellCoord& max,
            std::vector<uint32_t>& out) const
        {
            out.clear();
            if (min.m_X > max.m_X || min.m_Z > max.m_Z) return;
            for (uint32_t z = min.m_Z; z <= max.m_Z && z < m_CellCountZ; ++z)
            {
                for (uint32_t x = min.m_X; x <= max.m_X && x < m_CellCountX; ++x)
                {
                    const uint32_t slot = m_Cells[static_cast<size_t>(z) * m_CellCountX + x];
                    if (slot != 0) out.push_back(slot);
                }
            }
            std::sort(out.begin(), out.end());
            out.erase(std::unique(out.begin(), out.end()), out.end());
        }

    } // namespace core
} // namespace KLS