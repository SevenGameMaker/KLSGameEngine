#pragma once

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D_GridInfo.h>

namespace KLS
{
    namespace core
    {
        // ============================================================
        // Cell coordinate.
        // ============================================================
        struct KLS_Map2D_CellCoord final
        {
            uint32_t m_X = 0;
            uint32_t m_Z = 0;
            bool operator==(const KLS_Map2D_CellCoord&) const = default;
        };

        struct KLS_Map2D_CellCoordHash final
        {
            size_t operator()(const KLS_Map2D_CellCoord& c) const noexcept
            {
                return (static_cast<size_t>(c.m_Z) << 32) ^ static_cast<size_t>(c.m_X);
            }
        };

        // ============================================================
        // Hot cell — 6 bytes. Domain-agnostic. No occupancy.
        // ============================================================
        struct KLS_Map2D_CellHot final
        {
            uint16_t m_UserTag = 0;
            uint16_t m_UserFlags = 0;
            uint8_t  m_Cost = 1;
            uint8_t  m_Reserved : 8;
        };
        static_assert(sizeof(KLS_Map2D_CellHot) == 6, "CellHot must be 6 bytes");

        // ============================================================
        // Cold cell — heightmap-derived. Optional.
        // ============================================================
        struct KLS_Map2D_CellCold final
        {
            float     m_Height = 0.0f;
            float     m_MinHeight = 0.0f;
            float     m_MaxHeight = 0.0f;
            glm::vec3 m_Normal = glm::vec3(0.0f, 1.0f, 0.0f);
        };

        using KLS_Map2D_EntityId = uint64_t;   // 0 is invalid.

        struct KLS_Map2D_DirtyRect final
        {
            uint32_t m_MinX = 0;
            uint32_t m_MinZ = 0;
            uint32_t m_MaxX = 0;   // exclusive
            uint32_t m_MaxZ = 0;   // exclusive
        };

        struct KLS_Map2D_LayerConfig final
        {
            std::string m_Name;

            glm::vec2 m_Origin = glm::vec2(0.0f);
            glm::vec2 m_Coverage = glm::vec2(0.0f);
            glm::vec2 m_CellSize = glm::vec2(1.0f);

            bool     m_EnableColdStorage = false;
        };

        struct KLS_Map2D_LayerInfo final
        {
            std::string m_Name;

            glm::vec2 m_Origin = glm::vec2(0.0f);
            glm::vec2 m_Coverage = glm::vec2(0.0f);
            glm::vec2 m_CellSize = glm::vec2(1.0f);

            uint32_t m_CellCountX = 0;
            uint32_t m_CellCountZ = 0;

            bool m_HasColdStorage = false;
        };

        // ============================================================
        // KLS_Map2D_Layer
        //
        // A single logical grid of cells. Owns hot/cold cell storage.
        // NO occupancy. NO per-entity state. Unit occupancy is a
        // separate concern handled by KLS_UnitOccupancyCache.
        // ============================================================
        class KLS_Map2D_Layer final
        {
        public:
            KLS_Map2D_Layer();
            ~KLS_Map2D_Layer();

            KLS_Map2D_Layer(const KLS_Map2D_Layer&) = delete;
            KLS_Map2D_Layer& operator=(const KLS_Map2D_Layer&) = delete;
            KLS_Map2D_Layer(KLS_Map2D_Layer&&) noexcept = default;
            KLS_Map2D_Layer& operator=(KLS_Map2D_Layer&&) noexcept = default;

            bool create(const KLS_Map2D_LayerConfig& config);
            bool cleanup();

            bool isInitialized() const noexcept;
            const KLS_Map2D_LayerInfo& getInfo() const noexcept;

            KLS_Map2D_GridInfo buildGridInfo(float lineWidth = 1.5f) const noexcept;

            // ---- Coordinate conversion ----
            bool                worldToCell(const glm::vec2& world, KLS_Map2D_CellCoord& out) const noexcept;
            KLS_Map2D_CellCoord worldToCellClamped(const glm::vec2& world) const noexcept;
            glm::vec2           worldToCellF(const glm::vec2& world) const noexcept;
            glm::vec2           cellToWorld(const KLS_Map2D_CellCoord& c) const noexcept;
            glm::vec2           cellDeltaToWorld(const glm::vec2& cellDelta) const noexcept;
            bool                isValidCell(const KLS_Map2D_CellCoord& c) const noexcept;

            // ---- Generic hot accessors ----
            uint16_t getUserTag(const KLS_Map2D_CellCoord& c) const noexcept;
            uint16_t getUserFlags(const KLS_Map2D_CellCoord& c) const noexcept;
            uint8_t  getCost(const KLS_Map2D_CellCoord& c) const noexcept;

            bool setUserTag(const KLS_Map2D_CellCoord& c, uint16_t tag);
            bool setUserFlags(const KLS_Map2D_CellCoord& c, uint16_t flags);
            bool addUserFlags(const KLS_Map2D_CellCoord& c, uint16_t flags);
            bool removeUserFlags(const KLS_Map2D_CellCoord& c, uint16_t flags);
            bool setCost(const KLS_Map2D_CellCoord& c, uint8_t cost);

            KLS_Map2D_CellHot* getHotCells()       noexcept;
            const KLS_Map2D_CellHot* getHotCells() const noexcept;

            // ---- Cold accessors ----
            bool hasColdStorage() const noexcept;
            bool getHeight(const KLS_Map2D_CellCoord& c, float& outHeight) const noexcept;
            bool getNormal(const KLS_Map2D_CellCoord& c, glm::vec3& outNormal) const noexcept;
            bool getCellCold(const KLS_Map2D_CellCoord& c, KLS_Map2D_CellCold& out) const noexcept;
            bool setCellCold(const KLS_Map2D_CellCoord& c, const KLS_Map2D_CellCold& in);
            KLS_Map2D_CellCold* getColdCells()       noexcept;
            const KLS_Map2D_CellCold* getColdCells() const noexcept;

            // ---- Rectangle queries ----
            template<typename Predicate>
            bool isRectValid(const KLS_Map2D_CellCoord& origin,
                uint32_t sizeX, uint32_t sizeZ,
                Predicate&& predicate) const
            {
                for (uint32_t z = 0; z < sizeZ; ++z)
                    for (uint32_t x = 0; x < sizeX; ++x)
                    {
                        KLS_Map2D_CellCoord c{ origin.m_X + x, origin.m_Z + z };
                        if (!isValidCell(c)) return false;
                        if (!predicate(c))   return false;
                    }
                return true;
            }

            // ---- Nearest cell (ring expansion) ----
            template<typename Predicate>
            bool findNearestCell(const KLS_Map2D_CellCoord& desired,
                uint32_t maxRadius,
                Predicate&& predicate,
                KLS_Map2D_CellCoord& out) const
            {
                if (isValidCell(desired) && predicate(desired))
                {
                    out = desired;
                    return true;
                }

                const int32_t cx = static_cast<int32_t>(desired.m_X);
                const int32_t cz = static_cast<int32_t>(desired.m_Z);
                const int32_t wx = static_cast<int32_t>(m_Info.m_CellCountX);
                const int32_t wz = static_cast<int32_t>(m_Info.m_CellCountZ);

                for (int32_t r = 1; r <= static_cast<int32_t>(maxRadius); ++r)
                {
                    for (int32_t dx = -r; dx <= r; ++dx)
                    {
                        for (int32_t side : { -r, r })
                        {
                            const int32_t nx = cx + dx;
                            const int32_t nz = cz + side;
                            if (nx < 0 || nx >= wx || nz < 0 || nz >= wz) continue;
                            KLS_Map2D_CellCoord c
                            {
                                static_cast<uint32_t>(nx), static_cast<uint32_t>(nz)
                            };
                            if (predicate(c)) { out = c; return true; }
                        }
                    }

                    for (int32_t dz = -r + 1; dz <= r - 1; ++dz)
                    {
                        for (int32_t side : { -r, r })
                        {
                            const int32_t nx = cx + side;
                            const int32_t nz = cz + dz;
                            if (nx < 0 || nx >= wx || nz < 0 || nz >= wz) continue;
                            KLS_Map2D_CellCoord c
                            {
                                static_cast<uint32_t>(nx), static_cast<uint32_t>(nz)
                            };
                            if (predicate(c)) { out = c; return true; }
                        }
                    }
                }
                return false;
            }

            // ---- Neighbour iteration ----
            template<typename Fn>
            void forEachNeighbour(const KLS_Map2D_CellCoord& c,
                bool includeDiagonals, Fn&& fn) const
            {
                if (!isValidCell(c)) return;

                static constexpr int32_t dx8[8] = { -1, 0, 1, -1, 1, -1, 0, 1 };
                static constexpr int32_t dz8[8] = { -1, -1, -1, 0, 0, 1, 1, 1 };
                static constexpr int32_t dx4[4] = { -1, 1, 0, 0 };
                static constexpr int32_t dz4[4] = { 0, 0, -1, 1 };

                const int32_t x = static_cast<int32_t>(c.m_X);
                const int32_t z = static_cast<int32_t>(c.m_Z);
                const int32_t wx = static_cast<int32_t>(m_Info.m_CellCountX);
                const int32_t wz = static_cast<int32_t>(m_Info.m_CellCountZ);

                const int      count = includeDiagonals ? 8 : 4;
                const int32_t* ddx = includeDiagonals ? dx8 : dx4;
                const int32_t* ddz = includeDiagonals ? dz8 : dz4;

                for (int i = 0; i < count; ++i)
                {
                    const int32_t nx = x + ddx[i];
                    const int32_t nz = z + ddz[i];
                    if (nx < 0 || nz < 0 || nx >= wx || nz >= wz) continue;

                    KLS_Map2D_CellCoord n;
                    n.m_X = static_cast<uint32_t>(nx);
                    n.m_Z = static_cast<uint32_t>(nz);
                    fn(n, i);
                }
            }

            // ---- Supercover line tracing ----
            template<typename Fn>
            bool traceLine(const KLS_Map2D_CellCoord& a,
                const KLS_Map2D_CellCoord& b,
                Fn&& fn) const
            {
                int32_t x0 = static_cast<int32_t>(a.m_X);
                int32_t z0 = static_cast<int32_t>(a.m_Z);
                const int32_t x1 = static_cast<int32_t>(b.m_X);
                const int32_t z1 = static_cast<int32_t>(b.m_Z);

                const int32_t dx = std::abs(x1 - x0);
                const int32_t dz = std::abs(z1 - z0);
                const int32_t sx = (x0 < x1) ? 1 : -1;
                const int32_t sz = (z0 < z1) ? 1 : -1;

                int32_t err = dx - dz;

                KLS_Map2D_CellCoord c;
                while (true)
                {
                    c.m_X = static_cast<uint32_t>(x0);
                    c.m_Z = static_cast<uint32_t>(z0);
                    if (!fn(c)) return false;
                    if (x0 == x1 && z0 == z1) break;

                    const int32_t e2 = err * 2;
                    const bool stepX = (e2 > -dz);
                    const bool stepZ = (e2 < dx);

                    if (stepX && stepZ)
                    {
                        KLS_Map2D_CellCoord sideX;
                        sideX.m_X = static_cast<uint32_t>(x0 + sx);
                        sideX.m_Z = static_cast<uint32_t>(z0);
                        if (!fn(sideX)) return false;

                        KLS_Map2D_CellCoord sideZ;
                        sideZ.m_X = static_cast<uint32_t>(x0);
                        sideZ.m_Z = static_cast<uint32_t>(z0 + sz);
                        if (!fn(sideZ)) return false;
                    }

                    if (stepX) { err -= dz; x0 += sx; }
                    if (stepZ) { err += dx; z0 += sz; }
                }
                return true;
            }

            // ---- Dirty tracking ----
            void markDirty(const KLS_Map2D_CellCoord& c, uint32_t radius = 0);
            void markRectDirty(uint32_t minX, uint32_t minZ, uint32_t maxX, uint32_t maxZ);
            const std::vector<KLS_Map2D_DirtyRect>& getDirtyRects() const noexcept;
            void clearDirtyRects() noexcept;

        private:
            KLS_Map2D_LayerInfo m_Info;

            std::vector<KLS_Map2D_CellHot>  m_HotCells;
            std::vector<KLS_Map2D_CellCold> m_ColdCells;

            std::vector<KLS_Map2D_DirtyRect> m_DirtyRects;

            uint64_t getCellIndex(const KLS_Map2D_CellCoord& c) const noexcept;
            void     appendDirty(const KLS_Map2D_DirtyRect& r);
        };

        // ============================================================
        // Free geometry helpers
        // ============================================================
        inline bool KLS_Map2D_IsWithinChebyshev(const KLS_Map2D_CellCoord& a,
            const KLS_Map2D_CellCoord& b,
            uint32_t radius) noexcept
        {
            const int32_t dx = static_cast<int32_t>(a.m_X) - static_cast<int32_t>(b.m_X);
            const int32_t dz = static_cast<int32_t>(a.m_Z) - static_cast<int32_t>(b.m_Z);
            const int32_t r = static_cast<int32_t>(radius);
            return std::abs(dx) <= r && std::abs(dz) <= r;
        }

        inline bool KLS_Map2D_RectIntersects(const KLS_Map2D_CellCoord& a,
            const KLS_Map2D_CellCoord& asize,
            const KLS_Map2D_CellCoord& b,
            const KLS_Map2D_CellCoord& bsize) noexcept
        {
            return !(a.m_X >= b.m_X + bsize.m_X ||
                b.m_X >= a.m_X + asize.m_X ||
                a.m_Z >= b.m_Z + bsize.m_Z ||
                b.m_Z >= a.m_Z + asize.m_Z);
        }

    } // namespace core
} // namespace KLS