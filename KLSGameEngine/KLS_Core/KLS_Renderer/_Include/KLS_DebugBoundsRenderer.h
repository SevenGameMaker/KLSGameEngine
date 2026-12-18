#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>
#include <KLS_Core/_Include/KLS_ShaderInterface.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace KLS::core
{
    struct KLS_DebugBoundsPacket final
    {
        std::vector<KLS_LineVertex> m_Vertices;
    };

    // Converts resolved mesh-local AABBs to stable world-space line vertices. It is a scene node,
    // independent of camera selection and GPU execution.
    class KLS_DebugBoundsPreparationSystem final : public KLS_RenderPreparationSystem
    {
    public:
        KLS_DebugBoundsPreparationSystem() noexcept : KLS_RenderPreparationSystem(nullptr) {}
        const char* getName() const noexcept override { return "KLS Debug Bounds Preparation"; }

        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output, std::string&) override
        {
            auto& packet = output.emplace<KLS_DebugBoundsPacket>();
            const auto meshes = output.get<KLS_MeshGPUFrameItem>();
            packet.m_Vertices.reserve(meshes.size() * 24);
            std::unordered_set<KLS_Entity, KLS_EntityHash> processedEntities;
            processedEntities.reserve(meshes.size());
            for (const KLS_MeshGPUFrameItem& mesh : meshes)
            {
                if (!mesh.m_LocalBounds.m_IsValid || !processedEntities.insert(mesh.m_Source.m_Entity).second) { continue; }
                std::array<std::array<float, 3>, 8> corners{};
                const auto& bounds = mesh.m_LocalBounds;
                const auto& transform = mesh.m_Source.m_Transform;
                const float qx = transform.m_Rotation[0], qy = transform.m_Rotation[1];
                const float qz = transform.m_Rotation[2], qw = transform.m_Rotation[3];
                const float sx = transform.m_Scale[0], sy = transform.m_Scale[1], sz = transform.m_Scale[2];
                const float r00 = 1.0f - 2.0f * (qy*qy + qz*qz), r01 = 2.0f * (qx*qy - qz*qw), r02 = 2.0f * (qx*qz + qy*qw);
                const float r10 = 2.0f * (qx*qy + qz*qw), r11 = 1.0f - 2.0f * (qx*qx + qz*qz), r12 = 2.0f * (qy*qz - qx*qw);
                const float r20 = 2.0f * (qx*qz - qy*qw), r21 = 2.0f * (qy*qz + qx*qw), r22 = 1.0f - 2.0f * (qx*qx + qy*qy);
                for (unsigned index = 0; index < corners.size(); ++index)
                {
                    const float x = (index & 1u) ? bounds.m_Max[0] : bounds.m_Min[0];
                    const float y = (index & 2u) ? bounds.m_Max[1] : bounds.m_Min[1];
                    const float z = (index & 4u) ? bounds.m_Max[2] : bounds.m_Min[2];
                    corners[index] = {
                        r00 * sx * x + r01 * sy * y + r02 * sz * z + transform.m_Translation[0],
                        r10 * sx * x + r11 * sy * y + r12 * sz * z + transform.m_Translation[1],
                        r20 * sx * x + r21 * sy * y + r22 * sz * z + transform.m_Translation[2]
                    };
                }
                constexpr unsigned edges[][2] = { {0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7} };
                for (const auto& edge : edges)
                {
                    packet.m_Vertices.push_back({ corners[edge[0]], { 1.0f, 0.35f, 0.04f, 1.0f } });
                    packet.m_Vertices.push_back({ corners[edge[1]], { 1.0f, 0.35f, 0.04f, 1.0f } });
                }
            }
            return true;
        }
    };

    // View-scoped renderer: each camera gets its own view-projection matrix and viewport. The
    // pass remains present for an empty/missing packet so producer and renderer toggles are independent.
    class KLS_DebugBoundsRenderer final : public KLS_RendererModule
    {
    public:
        static constexpr const char* k_Name = "KLS Debug Bounds Renderer";

        KLS_DebugBoundsRenderer(KLS_DerivedAssetManager& assets, KLS_Driver& driver,
            KLS_AssetId shaderAsset, KLS_AssetId shaderSourceAsset) noexcept
            : m_Assets(assets), m_Driver(driver), m_ShaderAsset(shaderAsset), m_ShaderSourceAsset(shaderSourceAsset) {}

        const char* getName() const noexcept override { return k_Name; }
        KLS_RenderStage getStage() const noexcept override { return KLS_RenderStage::OVERLAY; }
        bool isViewScoped() const noexcept override { return true; }

        bool addPasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data,
            KLS_FrameGraph& graph, std::string& error) override
        {
            const auto color = graph.getBackbuffer();
            const auto depth = graph.importDepthAttachment(frame.m_WindowId);
            if (!color.isValid() || !depth.isValid()) { error = "Debug bounds renderer could not access its view attachments"; return false; }
            const std::string name = passName(frame.m_View.m_ViewId);
            auto describe = [color, depth](KLS_FrameGraph::PassBuilder& builder, std::string& describeError)
            {
                if (!builder.write(color, KLS_FrameGraph::LoadOp::LOAD) ||
                    !builder.readDepth(depth))
                { describeError = builder.error(); return false; }
                return true;
            };
            auto execute = makeExecute(frame, data);
            return graph.addPass(name, std::move(describe), std::move(execute), error);
        }

        bool updatePasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data,
            KLS_FrameGraph& graph, bool& topologyChanged, std::string& error) override
        {
            topologyChanged = false;
            if (!graph.updateCustomPass(passName(frame.m_View.m_ViewId), makeExecute(frame, data)))
            { error = "Debug bounds renderer could not refresh its view packet"; return false; }
            return true;
        }

    private:
        struct CachedPipeline
        {
            std::uint64_t m_Revision = 0;
            std::shared_ptr<KLS_GraphicsPipelineResource> m_Pipeline;
        };

        static std::string passName(KLS_ViewId view) { return std::string(k_Name) + " View " + std::to_string(view); }

        static std::array<float, 16> viewProjection(const KLS_RenderViewContext& view)
        {
            std::array<float, 16> result{};
            for (std::size_t column = 0; column < 4; ++column)
                for (std::size_t row = 0; row < 4; ++row)
                    for (std::size_t k = 0; k < 4; ++k)
                        result[column * 4 + row] += view.m_ProjectionMatrix[k * 4 + row] * view.m_ViewMatrix[column * 4 + k];
            return result;
        }

        std::shared_ptr<KLS_GraphicsPipelineResource> getPipeline(KLS_WindowId windowId)
        {
            auto asset = m_Assets.findById(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, m_ShaderAsset);
            auto shader = std::dynamic_pointer_cast<KLS_Shader_GPU>(std::move(asset));
            const auto snapshot = shader ? shader->getSnapshot() : nullptr;
            if (!snapshot || snapshot->m_Stages.empty()) { return nullptr; }
            auto& cached = m_Pipelines[windowId];
            if (cached.m_Pipeline && cached.m_Revision == snapshot->m_SourceRevision) { return cached.m_Pipeline; }
            if (cached.m_Pipeline)
            {
                (void)m_Driver.releaseGraphicsPipeline(cached.m_Pipeline->getAssetId());
                cached.m_Pipeline.reset();
            }

            KLS_PipelineVariantDescription description;
            description.m_ShaderAsset = m_ShaderSourceAsset;
            description.m_ShaderRevision = snapshot->m_SourceRevision;
            description.m_VertexBindings.push_back({ 0, static_cast<std::uint32_t>(sizeof(KLS_LineVertex)), KLS_VERTEX_RATE::KLS_PER_VERTEX });
            description.m_VertexAttributes.push_back({ 0, 0, KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT3,
                static_cast<std::uint32_t>(offsetof(KLS_LineVertex, m_Position)) });
            description.m_VertexAttributes.push_back({ 1, 0, KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT4,
                static_cast<std::uint32_t>(offsetof(KLS_LineVertex, m_Color)) });
            description.m_ColorFormats = { KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_SRGB };
            description.m_DepthFormat = KLS_RENDER_TARGET_FORMAT::KLS_D32_FLOAT;
            description.m_Topology = KLS_PIPELINE_TOPOLOGY::KLS_LINE_LIST;
            description.m_CullMode = KLS_PIPELINE_CULL_MODE::KLS_NONE;
            description.m_DepthMode = KLS_PIPELINE_DEPTH_MODE::KLS_READ_ONLY;
            description.m_PushConstantSize = sizeof(float) * 16;
            description.m_PushConstantStageMask = KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_VERTEX);

            std::vector<KLS_ShaderStageInterface> interfaces;
            std::vector<KLS_ShaderModuleBinding> modules;
            interfaces.reserve(snapshot->m_Stages.size());
            modules.reserve(snapshot->m_Stages.size());
            for (const auto& stage : snapshot->m_Stages)
            {
                if (!stage.m_Module || stage.m_EntryPoint.empty()) { return nullptr; }
                interfaces.push_back(stage.m_Interface);
                modules.push_back({ stage.m_Stage, stage.m_EntryPoint, stage.m_Module });
            }
            std::string validationError;
            if (!KLS_ValidatePipelineInterface(description, interfaces, validationError))
            {
                KLS_ERROR("Debug bounds shader interface is invalid: {}", validationError);
                return nullptr;
            }
            auto pipeline = m_Driver.createGraphicsPipelineResource(windowId, description, modules);
            if (!pipeline) { return nullptr; }
            cached.m_Revision = snapshot->m_SourceRevision;
            cached.m_Pipeline = std::move(pipeline);
            return cached.m_Pipeline;
        }

        KLS_FrameGraph::ExecuteCallback makeExecute(const KLS_RenderFrameContext& frame, const KLS_RenderData& data)
        {
            auto vertices = std::make_shared<std::vector<KLS_LineVertex>>();
            const auto packets = data.get<KLS_DebugBoundsPacket>();
            if (!packets.empty()) { *vertices = packets.front().m_Vertices; }
            auto pipeline = vertices->empty() ? nullptr : getPipeline(frame.m_WindowId);
            const auto vp = viewProjection(frame.m_View);
            const auto view = frame.m_View;
            return [vertices = std::move(vertices), pipeline = std::move(pipeline), vp, view](KLS_RenderPassContext& context, std::string&)
            {
                if (vertices->empty()) { return context.drawLines(KLS_LineDrawCommand{}); }
                // The shader is loaded asynchronously; skip this frame until its pipeline is available.
                if (!pipeline) { return true; }
                if (!context.setViewport(view.m_ViewportX, view.m_ViewportY, view.m_ViewportWidth, view.m_ViewportHeight)) { return false; }
                KLS_LineDrawCommand draw;
                draw.m_Vertices = std::span<const KLS_LineVertex>(*vertices);
                draw.m_Pipeline = pipeline.get();
                draw.m_ViewProjection = vp;
                return context.drawLines(draw);
            };
        }

        KLS_DerivedAssetManager& m_Assets;
        KLS_Driver& m_Driver;
        KLS_AssetId m_ShaderAsset;
        KLS_AssetId m_ShaderSourceAsset;
        std::unordered_map<KLS_WindowId, CachedPipeline> m_Pipelines;
    };
}
