#pragma once

#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>

namespace KLS::core
{
    KLS_FrameGraph::ExecuteCallback KLS_MakeMeshDrawExecute(KLS_DerivedAssetManager& assets, KLS_Driver& driver, const KLS_RenderFrameContext& frame, const KLS_RenderData& data);
    KLS_FrameGraph::ExecuteCallback KLS_MakeClearedMeshDrawExecute(KLS_DerivedAssetManager& assets, KLS_Driver& driver, const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_ClearColor clearColor);

    class KLS_MeshRenderer final : public KLS_RendererModule
    {
    public:
        KLS_MeshRenderer(KLS_DerivedAssetManager& assets, KLS_Driver& driver) noexcept : m_Assets(assets), m_Driver(driver) {}
        const char* getName() const noexcept override { return "KLS Entity Mesh Renderer"; }
        KLS_RenderStage getStage() const noexcept override { return KLS_RenderStage::OPAQUE_GEOMETRY; }
        bool isViewScoped() const noexcept override { return true; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_MeshDrawGroup>();
        }
        bool addPasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, std::string& error) override;
        bool updatePasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, bool& topologyChanged, std::string& error) override;
    private:
        KLS_DerivedAssetManager& m_Assets;
        KLS_Driver& m_Driver;
    };
}
