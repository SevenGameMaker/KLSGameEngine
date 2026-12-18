#include <KLS_Core/KLS_Renderer/_Include/KLS_TerrainRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_TerrainSystem.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_ShaderInterface.h>

#include <array>
#include <cstddef>
#include <span>
#include <utility>

namespace KLS::core
{
    KLS_TerrainRenderer::KLS_TerrainRenderer(KLS_DerivedAssetManager& assets, KLS_Driver& driver,
        KLS_AssetId shaderAsset, KLS_AssetId shaderSourceAsset) noexcept
        : m_Assets(assets), m_Driver(driver), m_ShaderAsset(shaderAsset), m_ShaderSourceAsset(shaderSourceAsset) {}

    bool KLS_TerrainRenderer::addPasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data,
        KLS_FrameGraph& graph, std::string& error)
    {
        const auto color = graph.getBackbuffer();
        const auto depth = graph.importDepthAttachment(frame.m_WindowId);
        if (!color.isValid() || !depth.isValid()) { error = "Terrain renderer could not access its view attachments"; return false; }
        const auto describe = [color, depth](KLS_FrameGraph::PassBuilder& builder, std::string& describeError)
        {
            if (!builder.write(color, KLS_FrameGraph::LoadOp::LOAD) ||
                !builder.writeDepth(depth, KLS_FrameGraph::LoadOp::LOAD, KLS_FrameGraph::StoreOp::STORE))
            { describeError = builder.error(); return false; }
            return true;
        };
        return graph.addPass(passName(frame.m_View.m_ViewId), describe, makeExecute(frame, data), error);
    }

    bool KLS_TerrainRenderer::updatePasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data,
        KLS_FrameGraph& graph, bool& topologyChanged, std::string& error)
    {
        topologyChanged = false;
        if (!graph.updateCustomPass(passName(frame.m_View.m_ViewId), makeExecute(frame, data)))
        { error = "Terrain renderer could not refresh its view packet"; return false; }
        return true;
    }

    std::string KLS_TerrainRenderer::passName(KLS_ViewId view)
    { return std::string(k_Name) + " View " + std::to_string(view); }

    std::array<float, 16> KLS_TerrainRenderer::viewProjection(const KLS_RenderViewContext& view)
    {
        std::array<float, 16> result{};
        for (std::size_t column = 0; column < 4; ++column)
            for (std::size_t row = 0; row < 4; ++row)
                for (std::size_t k = 0; k < 4; ++k)
                    result[column * 4 + row] += view.m_ProjectionMatrix[k * 4 + row] * view.m_ViewMatrix[column * 4 + k];
        return result;
    }

    std::shared_ptr<KLS_GraphicsPipelineResource> KLS_TerrainRenderer::getPipeline(KLS_WindowId windowId)
    {
        auto asset = m_Assets.findById(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, m_ShaderAsset);
        auto shader = std::dynamic_pointer_cast<KLS_Shader_GPU>(std::move(asset));
        const auto snapshot = shader ? shader->getSnapshot() : nullptr;
        if (!snapshot || snapshot->m_Stages.empty()) return nullptr;
        auto& cached = m_Pipelines[windowId];
        if (cached.m_Pipeline && cached.m_Revision == snapshot->m_SourceRevision) return cached.m_Pipeline;
        if (cached.m_Pipeline)
        {
            (void)m_Driver.releaseGraphicsPipeline(cached.m_Pipeline->getAssetId());
            cached.m_Pipeline.reset();
        }

        KLS_PipelineVariantDescription description;
        description.m_ShaderAsset = m_ShaderSourceAsset;
        description.m_ShaderRevision = snapshot->m_SourceRevision;
        description.m_VertexBindings.push_back({ 0, static_cast<std::uint32_t>(sizeof(KLS_TriangleVertex)), KLS_VERTEX_RATE::KLS_PER_VERTEX });
        description.m_VertexAttributes.push_back({ 0, 0, KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT3,
            static_cast<std::uint32_t>(offsetof(KLS_TriangleVertex, m_Position)) });
        description.m_VertexAttributes.push_back({ 1, 0, KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT4,
            static_cast<std::uint32_t>(offsetof(KLS_TriangleVertex, m_Color)) });
        description.m_ColorFormats = { KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_SRGB };
        description.m_DepthFormat = KLS_RENDER_TARGET_FORMAT::KLS_D32_FLOAT;
        description.m_Topology = KLS_PIPELINE_TOPOLOGY::KLS_TRIANGLE_LIST;
        description.m_CullMode = KLS_PIPELINE_CULL_MODE::KLS_NONE;
        description.m_DepthMode = KLS_PIPELINE_DEPTH_MODE::KLS_READ_WRITE;
        description.m_PushConstantSize = sizeof(float) * 16;
        description.m_PushConstantStageMask = KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_VERTEX);

        std::vector<KLS_ShaderStageInterface> interfaces;
        std::vector<KLS_ShaderModuleBinding> modules;
        interfaces.reserve(snapshot->m_Stages.size());
        modules.reserve(snapshot->m_Stages.size());
        for (const auto& stage : snapshot->m_Stages)
        {
            if (!stage.m_Module || stage.m_EntryPoint.empty()) return nullptr;
            interfaces.push_back(stage.m_Interface);
            modules.push_back({ stage.m_Stage, stage.m_EntryPoint, stage.m_Module });
        }
        std::string validationError;
        if (!KLS_ValidatePipelineInterface(description, interfaces, validationError))
        {
            KLS_ERROR("Terrain shader interface is invalid: {}", validationError);
            return nullptr;
        }
        auto pipeline = m_Driver.createGraphicsPipelineResource(windowId, description, modules);
        if (!pipeline) return nullptr;
        cached.m_Revision = snapshot->m_SourceRevision;
        cached.m_Pipeline = std::move(pipeline);
        return cached.m_Pipeline;
    }

    KLS_FrameGraph::ExecuteCallback KLS_TerrainRenderer::makeExecute(const KLS_RenderFrameContext& frame,
        const KLS_RenderData& data)
    {
        auto vertices = std::make_shared<std::vector<KLS_TriangleVertex>>();
        const auto packets = data.get<KLS_TerrainViewPacket>();
        if (!packets.empty()) *vertices = packets.front().m_Vertices;
        auto pipeline = vertices->empty() ? nullptr : getPipeline(frame.m_WindowId);
        const auto vp = viewProjection(frame.m_View);
        const auto view = frame.m_View;
        return [vertices = std::move(vertices), pipeline = std::move(pipeline), vp, view](KLS_RenderPassContext& context, std::string&)
        {
            if (vertices->empty()) return context.drawTriangles(KLS_TriangleDrawCommand{});
            if (!pipeline) return true;
            if (!context.setViewport(view.m_ViewportX, view.m_ViewportY, view.m_ViewportWidth, view.m_ViewportHeight)) return false;
            KLS_TriangleDrawCommand draw;
            draw.m_Vertices = std::span<const KLS_TriangleVertex>(*vertices);
            draw.m_Pipeline = pipeline.get();
            draw.m_ViewProjection = vp;
            return context.drawTriangles(draw);
        };
    }
}
