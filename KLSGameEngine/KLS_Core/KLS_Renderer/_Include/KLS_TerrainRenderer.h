#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_TerrainSystem.h>

#include <cstdint>
#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace KLS::core
{
    class KLS_TerrainRenderer final : public KLS_RendererModule
    {
    public:
        static constexpr const char* k_Name = "KLS Terrain Renderer";

        KLS_TerrainRenderer(KLS_DerivedAssetManager& assets, KLS_Driver& driver,
            KLS_AssetId shaderAsset, KLS_AssetId shaderSourceAsset) noexcept;
        const char* getName() const noexcept override { return k_Name; }
        KLS_RenderStage getStage() const noexcept override { return KLS_RenderStage::OPAQUE_GEOMETRY; }
        bool isViewScoped() const noexcept override { return true; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_TerrainViewPacket>();
        }
        bool addPasses(const KLS_RenderFrameContext&, const KLS_RenderData&, KLS_FrameGraph&, std::string&) override;
        bool updatePasses(const KLS_RenderFrameContext&, const KLS_RenderData&, KLS_FrameGraph&,
            bool& topologyChanged, std::string&) override;

    private:
        struct CachedPipeline
        {
            std::uint64_t m_Revision = 0;
            std::shared_ptr<KLS_GraphicsPipelineResource> m_Pipeline;
        };

        static std::string passName(KLS_ViewId);
        static std::array<float, 16> viewProjection(const KLS_RenderViewContext&);
        std::shared_ptr<KLS_GraphicsPipelineResource> getPipeline(KLS_WindowId);
        KLS_FrameGraph::ExecuteCallback makeExecute(const KLS_RenderFrameContext&, const KLS_RenderData&);

        KLS_DerivedAssetManager& m_Assets;
        KLS_Driver& m_Driver;
        KLS_AssetId m_ShaderAsset;
        KLS_AssetId m_ShaderSourceAsset;
        std::unordered_map<KLS_WindowId, CachedPipeline> m_Pipelines;
    };
}
