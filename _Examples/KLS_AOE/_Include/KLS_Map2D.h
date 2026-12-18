#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <cstddef>
#include <memory>
#include <vector>
#include <limits>
#include <cmath>

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D_Layer.h>

namespace KLS
{
    namespace core
    {
        class KLS_JobSystem;

        // ============================================================
        // Source heightmap input to KLS_Map2D::create().
        // Consumed once; the logical grid is authoritative afterwards.
        // ============================================================
        struct KLS_Map2D_SourceData final
        {
            glm::vec2 m_Origin = glm::vec2(0.0f);
            glm::vec2 m_Size = glm::vec2(0.0f);

            uint32_t m_Width = 0;
            uint32_t m_Height = 0;

            std::vector<float> m_Heights;
        };

        // ============================================================
        // KLS_Map2D (top-level container)
        //
        // Layers are owned via unique_ptr so that pointers returned by
        // getLayer(i) remain valid across addLayer/removeLayer calls.
        // Cached layer pointers in game code are therefore safe.
        // ============================================================
        class KLS_Map2D final
        {
        public:
            KLS_Map2D();
            ~KLS_Map2D();

            KLS_Map2D(const KLS_Map2D&) = delete;
            KLS_Map2D& operator=(const KLS_Map2D&) = delete;
            KLS_Map2D(KLS_Map2D&&) noexcept = default;
            KLS_Map2D& operator=(KLS_Map2D&&) noexcept = default;

            bool create(const KLS_Map2D_SourceData& source, KLS_JobSystem* jobs = nullptr);
            bool cleanup();

            bool isInitialized() const noexcept;

            const glm::vec2& getOrigin() const noexcept;
            const glm::vec2& getSize() const noexcept;

            uint32_t getSourceWidth()  const noexcept;
            uint32_t getSourceHeight() const noexcept;

            bool sampleHeight(const glm::vec2& world, float& outHeight) const noexcept;
            bool sampleTerrain(const glm::vec2& world, float& outHeight, glm::vec3& outNormal) const noexcept;

            bool addLayer(const KLS_Map2D_LayerConfig& config, uint32_t& outLayerIndex);
            bool removeLayer(uint32_t layerIndex);

            KLS_Map2D_Layer* getLayer(uint32_t layerIndex) noexcept;
            const KLS_Map2D_Layer* getLayer(uint32_t layerIndex) const noexcept;
            size_t                 getLayerCount() const noexcept;

            bool sampleCell(uint32_t layerIndex, const KLS_Map2D_CellCoord& c);
            bool sampleAllCells(uint32_t layerIndex, KLS_JobSystem* jobs = nullptr);

        private:
            glm::vec2 m_Origin = glm::vec2(0.0f);
            glm::vec2 m_Size = glm::vec2(0.0f);

            uint32_t m_SourceWidth = 0;
            uint32_t m_SourceHeight = 0;

            std::vector<float>     m_Heights;
            std::vector<glm::vec2> m_Slopes;

            std::vector<std::unique_ptr<KLS_Map2D_Layer>> m_Layers;

            bool m_Initialized = false;

            float getHeightAt(uint32_t x, uint32_t z) const noexcept;
            bool  sampleHeightInternal(const glm::vec2& world, float& outHeight) const noexcept;
            void  buildSlopeTable(KLS_JobSystem* jobs);
            void  sampleCellCold(KLS_Map2D_Layer& layer, const KLS_Map2D_CellCoord& c) const;
        };

    } // namespace core
} // namespace KLS