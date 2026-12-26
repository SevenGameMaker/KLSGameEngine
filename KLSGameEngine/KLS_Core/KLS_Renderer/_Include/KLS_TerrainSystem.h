#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>
#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <array>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace KLS::core
{
    inline constexpr std::uint32_t KLS_TERRAIN_HEIGHT_SAMPLES = 33;

    struct KLS_TerrainInstanceFrameData final
    {
        KLS_Entity m_Entity;
        KLS_AssetId m_HeightmapAsset;
        KLS_AssetId m_MaterialAsset;
        KLSC_Transform m_Transform;
        float m_WorldSizeX = 0.0f;
        float m_WorldSizeZ = 0.0f;
        float m_HeightScale = 0.0f;
        float m_PatchWorldSize = 64.0f;
        std::array<float, KLS_TERRAIN_HEIGHT_SAMPLES * KLS_TERRAIN_HEIGHT_SAMPLES> m_HeightSamples{};
        bool m_UsesHeightmap = false;
    };

    struct KLS_TerrainSceneData final
    {
        std::vector<KLS_TerrainInstanceFrameData> m_Instances;
    };

    struct KLS_TerrainPatch final
    {
        const KLS_TerrainInstanceFrameData* m_Instance = nullptr;
        float m_LocalX = 0.0f;
        float m_LocalZ = 0.0f;
        float m_SizeX = 0.0f;
        float m_SizeZ = 0.0f;
    };

    struct KLS_TerrainPatchSet final
    {
        std::vector<KLS_TerrainPatch> m_Patches;
    };

    struct KLS_TerrainViewPacket final
    {
        std::vector<KLS_TriangleVertex> m_Vertices;
        std::uint32_t m_TerrainCount = 0;
        std::uint32_t m_VisiblePatchCount = 0;
        std::array<std::uint32_t, 3> m_PatchesByLod{};
    };

    class KLS_TerrainInstanceSystem final : public KLS_RenderPreparationSystem
    {
    public:
        explicit KLS_TerrainInstanceSystem(KLS_Application* application) noexcept
            : KLS_RenderPreparationSystem(application) {}
        const char* getName() const noexcept override { return "KLS Terrain Instance System"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.produces<KLS_TerrainSceneData>();
            contract.produces<KLS_TerrainPatchSet>();
        }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData&, std::string&) override;
    };

    class KLS_TerrainVisibilityLodSystem final : public KLS_RenderPreparationSystem
    {
    public:
        KLS_TerrainVisibilityLodSystem() noexcept : KLS_RenderPreparationSystem(nullptr) {}
        const char* getName() const noexcept override { return "KLS Terrain Visibility and LOD"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_TerrainPatchSet>();
            contract.produces<KLS_TerrainViewPacket>();
        }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData&, std::string&) override;

    private:
        static float sampleHeight(const KLS_TerrainInstanceFrameData&, float localX, float localZ) noexcept;
        static std::array<float, 3> toWorld(const KLS_TerrainInstanceFrameData&, float x, float y, float z) noexcept;
        static bool isVisible(const KLS_TerrainPatch&, const KLS_RenderViewContext&) noexcept;
        static void appendPatch(std::vector<KLS_TriangleVertex>&, const KLS_TerrainPatch&, std::uint32_t segments);
        static std::array<float, 4> colorForHeight(float) noexcept;
        mutable std::mutex m_StatsMutex;
        std::unordered_map<KLS_ViewId, std::array<std::uint32_t, 4>> m_LastViewCounts;
    };
}
