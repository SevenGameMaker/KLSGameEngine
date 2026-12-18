#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshRenderer.h>

#include <array>
#include <cmath>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace KLS::core
{
    namespace
    {
        using Matrix = std::array<float, 16>;

        Matrix multiply(const Matrix& a, const Matrix& b)
        {
            Matrix result{};
            for (std::size_t column = 0; column < 4; ++column)
            {
                for (std::size_t row = 0; row < 4; ++row)
                {
                    for (std::size_t k = 0; k < 4; ++k)
                    {
                        result[column * 4 + row] += a[k * 4 + row] * b[column * 4 + k];
                    }
                }
            }
            return result;
        }

        Matrix makeModel(const KLSC_Transform& transform)
        {
            const float x = transform.m_Rotation[0], y = transform.m_Rotation[1];
            const float z = transform.m_Rotation[2], w = transform.m_Rotation[3];
            const float sx = transform.m_Scale[0], sy = transform.m_Scale[1], sz = transform.m_Scale[2];
            Matrix result{};
            result[0] = (1.0f - 2.0f * (y*y + z*z)) * sx;
            result[1] = (2.0f * (x*y + z*w)) * sx;
            result[2] = (2.0f * (x*z - y*w)) * sx;
            result[4] = (2.0f * (x*y - z*w)) * sy;
            result[5] = (1.0f - 2.0f * (x*x + z*z)) * sy;
            result[6] = (2.0f * (y*z + x*w)) * sy;
            result[8] = (2.0f * (x*z + y*w)) * sz;
            result[9] = (2.0f * (y*z - x*w)) * sz;
            result[10] = (1.0f - 2.0f * (x*x + y*y)) * sz;
            result[12] = transform.m_Translation[0];
            result[13] = transform.m_Translation[1];
            result[14] = transform.m_Translation[2];
            result[15] = 1.0f;
            return result;
        }

        std::array<float, 12> makeNormalMatrix(const Matrix& model, const KLSC_Transform& transform)
        {
            std::array<float, 12> result{};
            const float scales[] = { transform.m_Scale[0], transform.m_Scale[1], transform.m_Scale[2] };
            for (std::size_t column = 0; column < 3; ++column)
            {
                const float scale = scales[column];
                const float divisor = std::abs(scale) > 1.0e-8f ? scale * scale : 1.0f;
                for (std::size_t row = 0; row < 3; ++row)
                    result[column * 4 + row] = std::abs(scale) > 1.0e-8f ? model[column * 4 + row] / divisor : 0.0f;
            }
            return result;
        }

        using InstanceModels = std::shared_ptr<const std::vector<std::array<float, 16>>>;

        KLS_FrameGraph::ExecuteCallback makeExecute(KLS_DerivedAssetManager& assets, KLS_Driver& driver,
            std::vector<KLS_MeshDrawCommand> draws, std::optional<KLS_RenderViewContext> view,
            InstanceModels instanceModels, std::optional<KLS_ClearColor> clearColor = std::nullopt)
        {
            return [&assets, &driver, draws = std::move(draws),
                view, instanceModels = std::move(instanceModels), clearColor](KLS_RenderPassContext& context, std::string& error) mutable
            {
                (void)instanceModels;
                struct ClearResolvedPointers final
                {
                    std::vector<KLS_MeshDrawCommand>& m_Draws;
                    ~ClearResolvedPointers()
                    {
                        for (auto& draw : m_Draws)
                        {
                            draw.m_Mesh = nullptr;
                            draw.m_Pipeline = nullptr;
                            draw.m_ResourceSet = nullptr;
                        }
                    }
                } clearResolvedPointers{ draws };
                std::vector<std::shared_ptr<const KLS_Mesh_GPU>> resolvedMeshes;
                std::vector<std::shared_ptr<const KLS_GraphicsPipelineResource>> resolvedPipelines;
                std::vector<std::shared_ptr<const KLS_ResourceSetResource>> resolvedResourceSets;
                resolvedMeshes.reserve(draws.size());
                resolvedPipelines.reserve(draws.size());
                resolvedResourceSets.reserve(draws.size());
                for (KLS_MeshDrawCommand& draw : draws)
                {
                    if (!draw.m_MeshAsset.isValid()) continue;
                    auto asset = assets.findById(KLS_ASSET_TYPE::KLSAT_MESH_GPU, draw.m_MeshAsset);
                    auto mesh = std::dynamic_pointer_cast<const KLS_Mesh_GPU>(std::move(asset));
                    auto pipeline = draw.m_PipelineAsset.isValid() ? driver.findGraphicsPipeline(draw.m_PipelineAsset) : nullptr;
                    auto resourceSet = draw.m_ResourceSetAsset.isValid() ? driver.findResourceSet(draw.m_ResourceSetAsset) : nullptr;
                    if (mesh == nullptr || !mesh->isReady() || (draw.m_PipelineAsset.isValid() && pipeline == nullptr) ||
                        (draw.m_ResourceSetAsset.isValid() && resourceSet == nullptr))
                    {
                        error = "Mesh draw resource is unavailable at pass execution: " + draw.m_MeshAsset.toString();
                        return false;
                    }
                    draw.m_Mesh = mesh.get();
                    draw.m_Pipeline = pipeline.get();
                    draw.m_ResourceSet = resourceSet.get();
                    resolvedMeshes.push_back(std::move(mesh));
                    resolvedPipelines.push_back(std::move(pipeline));
                    if (resourceSet) resolvedResourceSets.push_back(std::move(resourceSet));
                }
                if (clearColor && !context.clearColor(*clearColor)) return false;
                if (view && !context.setViewport(view->m_ViewportX, view->m_ViewportY,
                    view->m_ViewportWidth, view->m_ViewportHeight)) return false;
                return context.drawMeshes(draws);
            };
        }

        InstanceModels buildDraws(const KLS_RenderFrameContext& frame, const KLS_RenderData& data,
            std::vector<KLS_MeshDrawCommand>& draws)
        {
            const auto groups = data.get<KLS_MeshDrawGroup>();
            std::size_t itemCount = 0;
            std::size_t instancedItemCount = 0;
            for (const auto& group : groups)
            {
                itemCount += group.m_Items.size();
                if (group.m_Instanced) instancedItemCount += group.m_Items.size();
            }
            draws.reserve(itemCount);
            // Reserved up front: draw commands point into this array, so it must never reallocate.
            auto models = std::make_shared<std::vector<std::array<float, 16>>>();
            models->reserve(instancedItemCount);
            const Matrix viewProjection = multiply(frame.m_View.m_ProjectionMatrix, frame.m_View.m_ViewMatrix);
            std::array<float, 4> lightDirectionIntensity{ -0.45f, 0.8f, -0.35f, 0.95f };
            const auto lights = data.get<KLS_LightRenderItem>();
            std::unordered_map<KLS_Entity, std::array<float, 4>, KLS_EntityHash> lightMarkerRotations;
            lightMarkerRotations.reserve(lights.size());
            for (const auto& light : lights)
            {
                if (lightMarkerRotations.empty()) lightDirectionIntensity = light.m_DirectionIntensity;
                lightMarkerRotations.emplace(light.m_Entity, light.m_MarkerRotation);
            }
            for (const auto& group : groups)
            {
                if (!group.m_GpuMeshAsset.isValid()) { continue; }
                if (group.m_Instanced && group.m_InstancedPipelineAsset.isValid())
                {
                    KLS_MeshDrawCommand draw;
                    draw.m_MeshAsset = group.m_GpuMeshAsset;
                    draw.m_PipelineAsset = group.m_InstancedPipelineAsset;
                    draw.m_ResourceSetAsset = group.m_ResourceSetAsset;
                    draw.m_SubMeshIndex = group.m_SubMeshIndex;
                    draw.m_LOD = group.m_LOD;
                    draw.m_ViewProjection = viewProjection;
                    draw.m_LightDirectionIntensity = lightDirectionIntensity;
                    draw.m_InstanceCount = static_cast<std::uint32_t>(group.m_Items.size());
                    draw.m_InstanceModels = models->data() + models->size();
                    for (const auto& prepared : group.m_Items)
                    {
                        KLSC_Transform drawTransform = prepared.m_Transform;
                        if (!lightMarkerRotations.empty())
                        {
                            const auto lightMarker = lightMarkerRotations.find(prepared.m_Entity);
                            if (lightMarker != lightMarkerRotations.end()) { drawTransform.m_Rotation = lightMarker->second; }
                        }
                        models->push_back(makeModel(drawTransform));
                    }
                    draws.push_back(std::move(draw));
                    continue;
                }
                for (const auto& prepared : group.m_Items)
                {
                    KLS_MeshDrawCommand draw;
                    draw.m_MeshAsset = group.m_GpuMeshAsset;
                    draw.m_PipelineAsset = group.m_PipelineAsset;
                    draw.m_ResourceSetAsset = group.m_ResourceSetAsset;
                    draw.m_SubMeshIndex = prepared.m_SubMeshIndex;
                    draw.m_LOD = prepared.m_LOD;
                    KLSC_Transform drawTransform = prepared.m_Transform;
                    if (!lightMarkerRotations.empty())
                    {
                        const auto lightMarker = lightMarkerRotations.find(prepared.m_Entity);
                        if (lightMarker != lightMarkerRotations.end()) { drawTransform.m_Rotation = lightMarker->second; }
                    }
                    const Matrix model = makeModel(drawTransform);
                    draw.m_ModelViewProjection = multiply(viewProjection, model);
                    draw.m_NormalMatrix = makeNormalMatrix(model, drawTransform);
                    draw.m_LightDirectionIntensity = lightDirectionIntensity;
                    draws.push_back(std::move(draw));
                }
            }
            return models;
        }
    }

    KLS_FrameGraph::ExecuteCallback KLS_MakeMeshDrawExecute(KLS_DerivedAssetManager& assets, KLS_Driver& driver, const KLS_RenderFrameContext& frame, const KLS_RenderData& data)
    {
        std::vector<KLS_MeshDrawCommand> draws;
        auto instanceModels = buildDraws(frame, data, draws);
        return makeExecute(assets, driver, std::move(draws), frame.m_View, std::move(instanceModels));
    }

    KLS_FrameGraph::ExecuteCallback KLS_MakeClearedMeshDrawExecute(KLS_DerivedAssetManager& assets, KLS_Driver& driver, const KLS_RenderFrameContext& frame,
        const KLS_RenderData& data, KLS_ClearColor clearColor)
    {
        std::vector<KLS_MeshDrawCommand> draws;
        auto instanceModels = buildDraws(frame, data, draws);
        return makeExecute(assets, driver, std::move(draws), std::nullopt, std::move(instanceModels), clearColor);
    }

    bool KLS_MeshRenderer::addPasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data,
        KLS_FrameGraph& graph, std::string& error)
    {
        const auto backbuffer = graph.getBackbuffer();
        const auto depth = graph.importDepthAttachment(frame.m_WindowId);
        if (!backbuffer.isValid() || !depth.isValid()) { error = "Mesh renderer could not import its color/depth targets"; return false; }
        const std::string passName = "Entity Meshes View " + std::to_string(frame.m_View.m_ViewId);
        auto describe = [backbuffer, depth](KLS_FrameGraph::PassBuilder& builder, std::string& describeError)
        {
            // Preserve earlier output when something already drew; otherwise this pass owns the initial contents.
            const auto colorLoad = builder.isWritten(backbuffer) ? KLS_FrameGraph::LoadOp::LOAD : KLS_FrameGraph::LoadOp::CLEAR;
            const auto depthLoad = builder.isWritten(depth) ? KLS_FrameGraph::LoadOp::LOAD : KLS_FrameGraph::LoadOp::CLEAR;
            if (!builder.write(backbuffer, colorLoad)) { describeError = builder.error(); return false; }
            if (!builder.writeDepth(depth, depthLoad)) { describeError = builder.error(); return false; }
            return true;
        };
        if (!graph.addPass(passName, std::move(describe), KLS_MakeMeshDrawExecute(m_Assets, m_Driver, frame, data), error))
        {
            if (error.empty()) { error = "Failed to register entity mesh pass"; }
            return false;
        }
        return true;
    }

    bool KLS_MeshRenderer::updatePasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data,
        KLS_FrameGraph& graph, bool& topologyChanged, std::string& error)
    {
        topologyChanged = false;
        error.clear();
        const std::string passName = "Entity Meshes View " + std::to_string(frame.m_View.m_ViewId);
        if (!graph.updateCustomPass(passName, KLS_MakeMeshDrawExecute(m_Assets, m_Driver, frame, data)))
        {
            error = "Failed to update entity mesh pass data";
            return false;
        }
        return true;
    }
}
