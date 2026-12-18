#include <KLS_Core/KLS_Map2D/_Include/KLS_UnitOccupancyCache.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Simulation.h>
#include <KLS_Core/_Include/_KLS_Defines.h>

namespace KLS
{
    namespace core
    {
        void KLS_UnitOccupancyCache::Create(uint32_t cellCountX, uint32_t cellCountZ)
        {
            Cleanup();
            m_CellCountX = cellCountX;
            m_CellCountZ = cellCountZ;
            const size_t total = static_cast<size_t>(cellCountX) * cellCountZ;
            try
            {
                m_Cells.assign(total, KLS_CellCacheEntry{});
            }
            catch (...)
            {
                Cleanup();
            }
        }

        void KLS_UnitOccupancyCache::Cleanup()
        {
            m_Cells.clear();
            m_Cells.shrink_to_fit();
            m_CellCountX = 0;
            m_CellCountZ = 0;
            m_FrameCounter = 0;
        }

        bool KLS_UnitOccupancyCache::IsInitialized() const noexcept { return !m_Cells.empty(); }

        void KLS_UnitOccupancyCache::ClearAll()
        {
            for (auto& c : m_Cells) c = KLS_CellCacheEntry{};
            m_FrameCounter = 0;
        }

        uint32_t KLS_UnitOccupancyCache::CellIndex(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return static_cast<uint32_t>(c.m_Z) * m_CellCountX + c.m_X;
        }

        bool KLS_UnitOccupancyCache::IsValidCell(const KLS_Map2D_CellCoord& c) const noexcept
        {
            return c.m_X < m_CellCountX && c.m_Z < m_CellCountZ;
        }

        void KLS_UnitOccupancyCache::OnSpawn(uint32_t slot, const KLS_Map2D_CellCoord& cell)
        {
            if (!IsValidCell(cell)) return;
            auto& e = m_Cells[CellIndex(cell)];
            for (uint32_t i = 0; i < kMaxOccupantsPerCell; ++i)
            {
                if (e.m_Occupants[i] == kEmptySlot)
                {
                    e.m_Occupants[i] = slot;
                    return;
                }
            }
        }

        void KLS_UnitOccupancyCache::OnDestroy(uint32_t slot, const KLS_Map2D_CellCoord& cell)
        {
            if (!IsValidCell(cell)) return;
            auto& e = m_Cells[CellIndex(cell)];
            for (uint32_t i = 0; i < kMaxOccupantsPerCell; ++i)
            {
                if (e.m_Occupants[i] == slot)
                {
                    e.m_Occupants[i] = kEmptySlot;
                    return;
                }
            }
        }

        void KLS_UnitOccupancyCache::OnCellChange(uint32_t slot,
            const KLS_Map2D_CellCoord& oldCell,
            const KLS_Map2D_CellCoord& newCell)
        {
            OnDestroy(slot, oldCell);
            OnSpawn(slot, newCell);
        }

        void KLS_UnitOccupancyCache::OnReservationChange(uint32_t slot,
            const KLS_Map2D_CellCoord& oldCell,
            const KLS_Map2D_CellCoord* newCell)
        {
            if (IsValidCell(oldCell))
            {
                auto& e = m_Cells[CellIndex(oldCell)];
                if (e.m_ReservedBy == slot) e.m_ReservedBy = kEmptySlot;
            }
            if (newCell && IsValidCell(*newCell))
            {
                auto& e = m_Cells[CellIndex(*newCell)];
                e.m_ReservedBy = slot;
            }
        }

        template<typename TExtra>
        void KLS_UnitOccupancyCache::RebuildFromSimulation(const KLS_Simulation<TExtra>& sim)
        {
            ClearAll();
            sim.ForEachLive(
                [this, &sim](uint32_t slot, uint32_t)
                {
                    const uint8_t sx = sim.m_SizeX[slot];
                    const uint8_t sz = sim.m_SizeZ[slot];
                    const glm::vec2 pos = sim.m_Position[slot];
                    const int32_t cx = static_cast<int32_t>(pos.x);
                    const int32_t cz = static_cast<int32_t>(pos.y);
                    const int32_t ox = cx - (static_cast<int32_t>(sx) - 1) / 2;
                    const int32_t oz = cz - (static_cast<int32_t>(sz) - 1) / 2;
                    if (ox < 0 || oz < 0) return;
                    KLS_Map2D_CellCoord cell{ static_cast<uint32_t>(ox),
                                              static_cast<uint32_t>(oz) };
                    if (!IsValidCell(cell)) return;
                    OnSpawn(slot, cell);
                });
        }

        bool KLS_UnitOccupancyCache::IsCellOccupiedByOther(const KLS_Map2D_CellCoord& cell,
            uint32_t selfSlot) const
        {
            if (!IsValidCell(cell)) return false;
            const auto& e = m_Cells[CellIndex(cell)];
            for (uint32_t i = 0; i < kMaxOccupantsPerCell; ++i)
            {
                const uint32_t other = e.m_Occupants[i];
                if (other != kEmptySlot && other != selfSlot) return true;
            }
            return false;
        }

        bool KLS_UnitOccupancyCache::IsCellReservedByOther(const KLS_Map2D_CellCoord& cell,
            uint32_t selfSlot) const
        {
            if (!IsValidCell(cell)) return false;
            const auto& e = m_Cells[CellIndex(cell)];
            return e.m_ReservedBy != kEmptySlot && e.m_ReservedBy != selfSlot;
        }

        void KLS_UnitOccupancyCache::GetUnitsInCell(const KLS_Map2D_CellCoord& cell,
            std::vector<uint32_t>& out) const
        {
            out.clear();
            if (!IsValidCell(cell)) return;
            const auto& e = m_Cells[CellIndex(cell)];
            for (uint32_t i = 0; i < kMaxOccupantsPerCell; ++i)
                if (e.m_Occupants[i] != kEmptySlot) out.push_back(e.m_Occupants[i]);
        }

        void KLS_UnitOccupancyCache::GetUnitsInRect(const KLS_Map2D_CellCoord& min,
            const KLS_Map2D_CellCoord& max,
            std::vector<uint32_t>& out) const
        {
            out.clear();
            if (min.m_X > max.m_X || min.m_Z > max.m_Z) return;
            for (uint32_t z = min.m_Z; z <= max.m_Z && z < m_CellCountZ; ++z)
            {
                for (uint32_t x = min.m_X; x <= max.m_X && x < m_CellCountX; ++x)
                {
                    const auto& e = m_Cells[static_cast<size_t>(z) * m_CellCountX + x];
                    for (uint32_t i = 0; i < kMaxOccupantsPerCell; ++i)
                        if (e.m_Occupants[i] != kEmptySlot) out.push_back(e.m_Occupants[i]);
                }
            }
        }

        const KLS_CellCacheEntry& KLS_UnitOccupancyCache::GetEntry(
            const KLS_Map2D_CellCoord& cell) const
        {
            static const KLS_CellCacheEntry sEmpty{};
            if (!IsValidCell(cell)) return sEmpty;
            return m_Cells[CellIndex(cell)];
        }

        void KLS_UnitOccupancyCache::BeginResolveFrame(uint32_t frameIndex)
        {
            m_FrameCounter = frameIndex;
        }

        void KLS_UnitOccupancyCache::MarkProposal(const KLS_Map2D_CellCoord& cell,
            uint32_t slot)
        {
            if (!IsValidCell(cell)) return;
            auto& e = m_Cells[CellIndex(cell)];
            if (e.m_ProposedFrame != m_FrameCounter)
            {
                e.m_ProposedFrame = m_FrameCounter;
                e.m_ProposedWinner = slot;
            }
            else if (slot < e.m_ProposedWinner)
            {
                e.m_ProposedWinner = slot;
            }
        }

        bool KLS_UnitOccupancyCache::IsProposalWinner(const KLS_Map2D_CellCoord& cell,
            uint32_t slot) const
        {
            if (!IsValidCell(cell)) return false;
            const auto& e = m_Cells[CellIndex(cell)];
            return e.m_ProposedFrame == m_FrameCounter && e.m_ProposedWinner == slot;
        }

    } // namespace core
} // namespace KLS