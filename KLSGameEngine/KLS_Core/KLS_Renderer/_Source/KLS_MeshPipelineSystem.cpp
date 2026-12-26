#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_GPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_GPU.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_EntityRenderData.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MaterialAssetResolveSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_PipelineVariantCache.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace KLS::core
{
     class KLS_MeshPipelineSystem final : public KLS::core::KLS_RenderPreparationSystem
    {
    private:
        struct MeshAssignmentKey
        {
            KLS::core::KLS_AssetId m_Mesh;
            KLS::core::KLS_AssetId m_Material;
            std::uint32_t m_SubMesh = 0;
            friend bool operator==(const MeshAssignmentKey&, const MeshAssignmentKey&) = default;
        };
        struct MeshAssignmentKeyHash
        {
            std::size_t operator()(const MeshAssignmentKey& key) const noexcept
            {
                std::size_t seed = std::hash<KLS::core::KLS_AssetId>{}(key.m_Mesh);
                seed ^= std::hash<KLS::core::KLS_AssetId>{}(key.m_Material) + static_cast<std::size_t>(0x9e3779b9u) +
                    (seed << 6) + (seed >> 2);
                seed ^= std::hash<std::uint32_t>{}(key.m_SubMesh) + static_cast<std::size_t>(0x9e3779b9u) +
                    (seed << 6) + (seed >> 2);
                return seed;
            }
        };

        std::string m_Name;
        std::unordered_set<MeshAssignmentKey, MeshAssignmentKeyHash> m_EmittedAssignments;
    public:
        KLS_MeshPipelineSystem(std::string name, KLS::core::KLS_AssetManager& sourceAssets, KLS::core::KLS_DerivedAssetManager& assets, KLS::core::KLS_Driver& driver,
            KLS::core::KLS_PipelineVariantCache& cache, KLS::core::KLS_AssetId shaderGPUAssetId, KLS::core::KLS_AssetId shaderAssetId,
            KLS::core::KLS_AssetId defaultShaderAssetId = {})
            : KLS_RenderPreparationSystem(nullptr),m_Name(std::move(name)), m_SourceAssets(sourceAssets), m_Assets(assets), m_Driver(driver), m_Cache(cache), m_ShaderGPUAssetId(shaderGPUAssetId),
            m_ShaderAssetId(shaderAssetId), m_DefaultShaderAssetId(defaultShaderAssetId.isValid() ? defaultShaderAssetId : shaderAssetId) {}
       
        const char* getName() const noexcept override { return m_Name.c_str(); }

        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_VisibleMeshFrameItem>();
            contract.require<KLS_MeshMaterialFrameItem>();
            contract.appends<KLS_MeshPipelineAssignment>();
        }

        bool prepareRender(const KLS::core::KLS_RenderFrameContext& frame, KLS::core::KLS_RenderData& output, std::string& error) override
        {
            using namespace KLS::core;
            if (!m_ShaderGPUAssetId.isValid()) return true;
            auto asset = m_Assets.findById(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, m_ShaderGPUAssetId);
            auto* shader = asset ? dynamic_cast<KLS_Shader_GPU*>(asset.get()) : nullptr;
            const auto snapshot = shader ? shader->getSnapshot() : nullptr;
            if (!snapshot || snapshot->m_Stages.empty()) return true;
            const bool shaderChanged = m_CachedShaderAsset != m_ShaderAssetId ||
                m_CachedShaderRevision != snapshot->m_SourceRevision;
            if (m_LastRevision != snapshot->m_SourceRevision || m_CachedShaderAsset != m_ShaderAssetId)
            {
                for (const KLS_AssetId id : m_Cache.invalidateShader(m_ShaderAssetId, snapshot->m_SourceRevision))
                    (void)m_Driver.releaseGraphicsPipeline(id);
                m_LastRevision = snapshot->m_SourceRevision;
            }
            if (shaderChanged)
            {
                m_Direct = {};
                m_Instanced = {};
                if (!buildVariant(m_Direct, snapshot->m_Stages, KLS_DRAW_MODE::KLS_DIRECT, snapshot->m_SourceRevision, error)) return false;
#if(1)
                if (!snapshot->m_InstancedStages.empty() && !buildVariant(m_Instanced, snapshot->m_InstancedStages, KLS_DRAW_MODE::KLS_INSTANCED, snapshot->m_SourceRevision, m_Instanced.m_Error))
                {
                    KLS_ERROR("HelloWorld instanced shader permutation is unusable and will fall back to direct draws: {}", m_Instanced.m_Error);
                    m_Instanced = {};
                }
#endif
                m_CachedShaderAsset = m_ShaderAssetId;
                m_CachedShaderRevision = snapshot->m_SourceRevision;
                if (!m_Direct.m_Valid && m_LastInvalidInterfaceRevision != snapshot->m_SourceRevision)
                {
                    KLS_ERROR("HelloWorld shader/pipeline interface mismatch: {}", m_Direct.m_Error);
                    m_LastInvalidInterfaceRevision = snapshot->m_SourceRevision;
                }
            }
            if (!m_Direct.m_Valid) return true;
            auto& key = m_Direct.m_Key;
            std::vector<KLS_ShaderModuleBinding> directModules;
            directModules.reserve(snapshot->m_Stages.size());
            for (const auto& stage : snapshot->m_Stages)
                directModules.push_back({ stage.m_Stage, stage.m_EntryPoint, stage.m_Module });
            std::shared_ptr<const KLS_GraphicsPipelineResource> pipeline = acquirePipeline(frame.m_WindowId, m_Direct, directModules);
            std::shared_ptr<const KLS_GraphicsPipelineResource> instancedPipeline;
            std::vector<KLS_ShaderModuleBinding> instancedModules;
            if (pipeline && m_Instanced.m_Valid && !snapshot->m_InstancedStages.empty())
            {
                instancedModules.reserve(snapshot->m_InstancedStages.size());
                for (const auto& stage : snapshot->m_InstancedStages)
                    instancedModules.push_back({ stage.m_Stage, stage.m_EntryPoint, stage.m_Module });
                instancedPipeline = acquirePipeline(frame.m_WindowId, m_Instanced, instancedModules);
            }
            if (pipeline)
            {
                m_EmittedAssignments.clear();
                // Only visible meshes need draw assignments; culled meshes are skipped entirely.
                const auto meshItems = output.get<KLS_VisibleMeshFrameItem>();
                std::unordered_map<KLS_AssetId, KLS_Material_CPU::Snapshot> materialsByAsset;
                materialsByAsset.reserve(output.count<KLS_MeshMaterialFrameItem>());
                for (const auto& item : output.get<KLS_MeshMaterialFrameItem>())
                {
                    auto materialAsset = m_SourceAssets.findAssetById(item.m_MaterialAsset);
                    if (!materialAsset)
                    {
                        const auto runtimeId = m_SourceAssets.getAssetById(item.m_MaterialAsset);
                        if (runtimeId.m_UUID != 0) materialAsset = m_SourceAssets.findAsset(KLS_ASSET_TYPE::KLSAT_MATERIAL, runtimeId);
                    }
                    auto* material = materialAsset ? dynamic_cast<KLS_Material_CPU*>(materialAsset.get()) : nullptr;
                    if (material && material->isReady()) materialsByAsset.emplace(item.m_MaterialAsset, material->getSnapshot());
                }
                struct MaterialGPUResolution
                {
                    std::shared_ptr<const KLS_Material_GPU> m_Asset;
                    KLS_Material_GPU::Snapshot m_Snapshot;
                    bool m_Ready = false;
                };
                std::unordered_map<KLS_AssetId, MaterialGPUResolution> materialGPUByAsset;
                materialGPUByAsset.reserve(output.count<KLS_MeshMaterialFrameItem>());
                std::unordered_map<KLS_AssetId, std::shared_ptr<const KLS_Texture_GPU>> importedTexturesByAsset;
                importedTexturesByAsset.reserve(meshItems.size());
                std::size_t materialResolutionCount = 0;
                std::size_t readyMaterialCount = 0;
                struct ViewBindingResolution
                {
                    bool m_Resolved = false;
                    bool m_Usable = false;
                    KLS_AssetId m_ResourceSetAsset;
                };
                // Meshes sharing a material and imported texture resolve to the same resource set within a view.
                // Keyed by interned texture id so the per-item path hashes integers, not path strings.
                std::unordered_map<KLS_AssetId, std::unordered_map<std::uint32_t, ViewBindingResolution>> bindingsByMaterial;
                bindingsByMaterial.reserve(64);
                const auto emitMeshAssignment = [this, &output, &pipeline, &instancedPipeline](
                    const KLS_MeshGPUFrameItem& mesh, KLS_AssetId materialId, KLS_AssetId resourceSet)
                {
                    const std::uint32_t subMesh = mesh.m_Source.m_SubMeshIndex;
                    const MeshAssignmentKey assignmentKey{ mesh.m_Source.m_MeshAsset, materialId, subMesh };
                    if (!m_EmittedAssignments.emplace(assignmentKey).second) return;
                    output.emplace<KLS_MeshPipelineAssignment>(KLS_MeshPipelineAssignment{
                        mesh.m_Source.m_MeshAsset, materialId, pipeline->getAssetId(), resourceSet, {}, subMesh,
                        instancedPipeline ? instancedPipeline->getAssetId() : KLS_AssetId{} });
                };

                for (const auto& visibleMesh : meshItems)
                {
                    const KLS_MeshGPUFrameItem& mesh = *visibleMesh.m_Item;
                    std::vector<std::shared_ptr<const KLS_Texture_GPU>> boundTextures;
                    std::shared_ptr<const KLS_ResourceSetResource> resourceSet;
                    const KLS_AssetId materialId = mesh.m_Source.m_MaterialAsset;
                    const KLS_AssetId importedTextureAsset = mesh.m_Source.m_ImportedDiffuseTextureAsset;
                    const KLS_MaterialCPUInfo* materialInfo = nullptr;
                    KLS_Material_GPU::Snapshot materialGPUSnapshot;
                    const auto foundMaterial = materialsByAsset.find(materialId);
                    if (foundMaterial != materialsByAsset.end() && foundMaterial->second)
                        materialInfo = foundMaterial->second.get();
                    if (!materialInfo)
                    {
                        if (m_ShaderAssetId != m_DefaultShaderAssetId) continue;
                    }
                    else if (materialInfo->m_ShaderProgram.isValid())
                    {
                        if (materialInfo->m_ShaderProgram != m_ShaderAssetId) continue;
                    }
                    else if (m_ShaderAssetId != m_DefaultShaderAssetId) continue;
                    ViewBindingResolution& bindingCache = bindingsByMaterial[materialId][mesh.m_Source.m_ImportedDiffuseTextureId];
                    if (bindingCache.m_Resolved)
                    {
                        if (bindingCache.m_Usable) emitMeshAssignment(mesh, materialId, bindingCache.m_ResourceSetAsset);
                        continue;
                    }
                    bindingCache.m_Resolved = true;
                    if (materialInfo != nullptr)                    {
                        auto resolved = materialGPUByAsset.find(materialId);
                        if (resolved == materialGPUByAsset.end())
                        {
                            MaterialGPUResolution resolution;
                            resolution.m_Asset = resolveMaterialGPU(materialId, *materialInfo, frame.m_FrameIndex);
                            resolution.m_Snapshot = resolution.m_Asset ? resolution.m_Asset->getSnapshot() : nullptr;
                            resolution.m_Ready = resolution.m_Snapshot && resolution.m_Snapshot->m_SourceMaterial &&
                                resolution.m_Snapshot->m_SourceRevision == materialInfo->m_Revision;
                            resolved = materialGPUByAsset.emplace(materialId, std::move(resolution)).first;
                            ++materialResolutionCount;
                            if (resolved->second.m_Ready) ++readyMaterialCount;
                        }
                        if (!resolved->second.m_Ready) continue;
                        materialGPUSnapshot = resolved->second.m_Snapshot;
                    }

                    std::vector<KLS_ResourceBindingValue> values;
                    std::vector<KLS_AssetId> boundTextureIds;
                    bool supported = true;
                    for (const auto& binding : key.m_ResourceBindings)
                    {
                        if (binding.m_Count != 1) { supported = false; break; }
                        KLS_ResourceBindingValue value;
                        value.m_Set = binding.m_Set;
                        value.m_Binding = binding.m_Binding;
                        value.m_Type = binding.m_Type;
                        if (binding.m_Type == KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE || binding.m_Type == KLS_RESOURCE_BINDING_TYPE::KLS_COMBINED_IMAGE_SAMPLER)
                        {
                            const KLS_MaterialTexture* authored = nullptr;
                            if (materialInfo)
                            {
                                const auto match = std::find_if(materialInfo->m_Textures.begin(), materialInfo->m_Textures.end(),
                                    [&binding](const auto& item) { return item.m_Set == binding.m_Set && item.m_Binding == binding.m_Binding; });
                                if (match != materialInfo->m_Textures.end()) authored = &*match;
                            }
                            std::shared_ptr<const KLS_Texture_GPU> bindingTexture;
                            if (importedTextureAsset.isValid())
                            {
                                auto imported = importedTexturesByAsset.find(importedTextureAsset);
                                if (imported == importedTexturesByAsset.end())
                                {
                                    bindingTexture = resolveTextureAsset(importedTextureAsset, frame.m_FrameIndex);
                                    imported = importedTexturesByAsset.emplace(importedTextureAsset, bindingTexture).first;
                                }
                                else bindingTexture = imported->second;
                            }
                            if ((!bindingTexture || !bindingTexture->isReady()) && authored && materialGPUSnapshot)
                            {
                                const auto resolved = std::find_if(materialGPUSnapshot->m_Textures.begin(), materialGPUSnapshot->m_Textures.end(),
                                    [&binding](const KLS_MaterialTextureGPU& texture)
                                    { return texture.m_Source.m_Set == binding.m_Set && texture.m_Source.m_Binding == binding.m_Binding; });
                                if (resolved != materialGPUSnapshot->m_Textures.end()) bindingTexture = resolved->m_Texture;
                            }
                            // Imported mesh textures take precedence when ready; an authored material texture
                            // keeps the mesh renderable while an imported texture loads or is missing.
                            if (!bindingTexture || !bindingTexture->isReady()) { supported = false; break; }
                            value.m_Texture = bindingTexture;
                            const KLS_AssetId textureId = m_Assets.getAssetId(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, bindingTexture->getUUID());
                            if (!textureId.isValid()) { supported = false; break; }
                            boundTextureIds.push_back(textureId);
                            boundTextures.push_back(bindingTexture);
                        }
                        else if (binding.m_Type != KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLER) { supported = false; break; }
                        values.push_back(std::move(value));
                    }
                    if (!supported) continue;

                    if (!key.m_ResourceBindings.empty())
                    {
                        const std::uint64_t materialRevision = materialInfo ? materialInfo->m_Revision : 0;
                        ResourceSetCacheKey cacheKey;
                        cacheKey.m_Pipeline = pipeline->getAssetId();
                        cacheKey.m_MaterialAsset = materialId;
                        cacheKey.m_MaterialRevision = materialRevision;
                        cacheKey.m_ShaderRevision = key.m_ShaderRevision;
                        cacheKey.m_Textures = boundTextureIds;
                        cacheKey.m_TextureRevisions.reserve(boundTextures.size());
                        for (const auto& texture : boundTextures)
                            cacheKey.m_TextureRevisions.push_back(texture->getRevision());
                        const auto cached = m_ResourceSets.find(cacheKey);
                        if (cached != m_ResourceSets.end())
                        {
                            resourceSet = m_Driver.findResourceSet(cached->second.m_ResourceSetAsset);
                            if (!resourceSet)
                            {
                                m_ResourceSets.erase(cached);
                            }
                            else
                            {
                                bindingCache.m_ResourceSetAsset = cached->second.m_ResourceSetAsset;
                                cached->second.m_LastUsedFrame = frame.m_FrameIndex;
                            }
                        }
                        if (!resourceSet)
                        {
                            auto created = m_Driver.createResourceSet(pipeline, values);
                            if (!created) continue;
                            bindingCache.m_ResourceSetAsset = created->getAssetId();
                            m_ResourceSets.insert_or_assign(std::move(cacheKey), ResourceSetCacheEntry{
                                pipeline->getAssetId(), materialId, materialRevision, boundTextureIds,
                                created->getAssetId(), key.m_ShaderRevision, frame.m_FrameIndex });
                            resourceSet = std::move(created);
                            //KLS_INFO("Created HelloWorld resource set for material {} revision {}", materialId.toString(), materialRevision);
                        }
                    }
                    bindingCache.m_Usable = true;
                    emitMeshAssignment(mesh, materialId, bindingCache.m_ResourceSetAsset);
                }
                auto& previousCounts = m_LastMaterialResolutionCounts[frame.m_View.m_ViewId];
                if (!previousCounts.m_Reported || previousCounts.m_Resolutions != materialResolutionCount ||
                    previousCounts.m_Ready != readyMaterialCount)
                {
                    //KLS_INFO("GPU material resolution view {} resolved {}/{} unique material assets",
                        //frame.m_View.m_ViewId, readyMaterialCount, materialResolutionCount);
                    previousCounts = { materialResolutionCount, readyMaterialCount, true };
                }
            }
            pruneCaches(frame.m_FrameIndex);
            return true;
        }
    private:
        struct VariantState
        {
            KLS::core::KLS_PipelineVariantDescription m_Key;
            std::string m_Error;
            bool m_Valid = false;
        };

        bool buildVariant(VariantState& result, const std::vector<KLS::core::KLS_ShaderGPUStage>& stages,
            KLS::core::KLS_DRAW_MODE drawMode, std::uint64_t shaderRevision, std::string& error)
        {
            using namespace KLS::core;
            result = {};
            error.clear();
            if (stages.empty()) { error = "Shader permutation has no compiled stages"; return false; }

            auto& key = result.m_Key;
            key.m_ShaderAsset = m_ShaderAssetId;
            key.m_ShaderRevision = shaderRevision;
            key.m_ColorFormats = { KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_SRGB };
            key.m_DepthFormat = KLS_RENDER_TARGET_FORMAT::KLS_D32_FLOAT;
            key.m_DrawMode = drawMode;
            key.m_VertexBindings.push_back({ 0, static_cast<std::uint32_t>(sizeof(KLS_Vertex)), KLS_VERTEX_RATE::KLS_PER_VERTEX });
            if (drawMode == KLS_DRAW_MODE::KLS_INSTANCED)
                key.m_VertexBindings.push_back({ 1, sizeof(float) * 16u, KLS_VERTEX_RATE::KLS_PER_INSTANCE });

            for (const auto& stage : stages)
            {
                if (!stage.m_Module || stage.m_EntryPoint.empty()) { error = "Compiled shader stage has no module or entry point"; return false; }
                key.m_PushConstantSize = std::max(key.m_PushConstantSize, stage.m_Interface.m_PushConstantSize);
                key.m_PushConstantStageMask |= stage.m_Interface.m_PushConstantStageMask;
                for (const auto& reflected : stage.m_Interface.m_Resources)
                {
                    auto found = std::find_if(key.m_ResourceBindings.begin(), key.m_ResourceBindings.end(), [&reflected](const auto& binding)
                        { return binding.m_Set == reflected.m_Set && binding.m_Binding == reflected.m_Binding; });
                    if (found == key.m_ResourceBindings.end()) key.m_ResourceBindings.push_back(reflected);
                    else if (found->m_Type != reflected.m_Type || found->m_Count != reflected.m_Count)
                    { error = "Shader stages disagree about a descriptor binding's type or array count"; return false; }
                    else found->m_StageMask |= reflected.m_StageMask;
                }
                if (stage.m_Stage != KLS_SHADER_STAGE::KLS_VERTEX) continue;
                for (const auto& input : stage.m_Interface.m_VertexInputs)
                {
                    std::uint32_t binding = 0;
                    std::uint32_t offset = 0;
                    if (drawMode == KLS_DRAW_MODE::KLS_INSTANCED && input.m_Location >= 4 && input.m_Location <= 7)
                    {
                        binding = 1;
                        offset = (input.m_Location - 4) * sizeof(float) * 4u;
                    }
                    else
                    {
                        switch (input.m_Location)
                        {
                        case 0: offset = static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_Position)); break;
                        case 1: offset = static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_Normal)); break;
                        case 2: offset = static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_UV)); break;
                        case 3: offset = static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_Tangent)); break;
                        default: error = "Shader vertex input location has no mesh or instance attribute mapping"; return false;
                        }
                    }
                    key.m_VertexAttributes.push_back({ input.m_Location, binding, input.m_Format, offset });
                }
            }
            if (key.m_PushConstantSize == 0) key.m_PushConstantStageMask = 0;
            std::vector<KLS_ShaderStageInterface> interfaces;
            interfaces.reserve(stages.size());
            for (const auto& stage : stages) interfaces.push_back(stage.m_Interface);
            if (!KLS_ValidatePipelineInterface(key, interfaces, error)) return false;
            result.m_Valid = true;
            return true;
        }

        std::shared_ptr<const KLS::core::KLS_GraphicsPipelineResource> acquirePipeline(
            KLS::core::KLS_WindowId windowId, VariantState& variant,
            std::span<const KLS::core::KLS_ShaderModuleBinding> modules)
        {
            if (!variant.m_Valid) return nullptr;
            const auto pipelineId = m_Cache.find(variant.m_Key);
            auto pipeline = pipelineId.isValid() ? m_Driver.findGraphicsPipeline(pipelineId) : nullptr;
            if (!pipeline)
            {
                pipeline = m_Driver.createGraphicsPipelineResource(windowId, variant.m_Key, modules);
                if (pipeline) (void)m_Cache.publish(variant.m_Key, pipeline->getAssetId());
            }
            return pipeline;
        }

        KLS::core::KLS_AssetManager& m_SourceAssets;
        KLS::core::KLS_DerivedAssetManager& m_Assets;
        KLS::core::KLS_Driver& m_Driver;
        KLS::core::KLS_PipelineVariantCache& m_Cache;
        KLS::core::KLS_AssetId m_ShaderGPUAssetId;
        KLS::core::KLS_AssetId m_ShaderAssetId;
        KLS::core::KLS_AssetId m_DefaultShaderAssetId;
        VariantState m_Direct;
        VariantState m_Instanced;
        KLS::core::KLS_AssetId m_CachedShaderAsset;
        std::uint64_t m_CachedShaderRevision = 0;
        KLS::core::KLS_PipelineVariantDescription m_CachedPipelineKey;
        std::string m_CachedInterfaceError;
        bool m_CachedInterfaceValid = false;
        struct SourceTextureAssetEntry
        {
            KLS::core::KLS_AssetId m_Asset;
            std::uint64_t m_LastUsedFrame = 0;
        };
        std::unordered_map<KLS::core::KLS_AssetId, SourceTextureAssetEntry> m_SourceTextureHandles;

        struct DerivedSourceIdentity
        {
            KLS::core::KLS_ASSET_TYPE m_Type = KLS::core::KLS_ASSET_TYPE::KLSAT_UNKNOWN;
            KLS::core::KLS_AssetId m_Asset;
            friend bool operator==(const DerivedSourceIdentity&, const DerivedSourceIdentity&) = default;
        };

        std::shared_ptr<const KLS::core::KLS_Material_GPU> resolveMaterialGPU(
            KLS::core::KLS_AssetId materialId, const KLS::core::KLS_MaterialCPUInfo& info, std::uint64_t frameIndex)
        {
            using namespace KLS::core;
            if (!materialId.isValid() || !m_ShaderGPUAssetId.isValid()) return nullptr;
            auto sourceMaterial = std::dynamic_pointer_cast<KLS_Material_CPU>(m_SourceAssets.findAssetById(materialId));
            if (!sourceMaterial || !sourceMaterial->isReady()) return nullptr;
            auto shaderAsset = std::dynamic_pointer_cast<KLS_Shader_GPU>(m_Assets.findById(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, m_ShaderGPUAssetId));
            if (!shaderAsset) return nullptr;

            auto cached = m_MaterialGPUHandles.find(materialId);
            if (cached != m_MaterialGPUHandles.end())
            {
                auto current = std::dynamic_pointer_cast<const KLS_Material_GPU>(
                    m_Assets.findById(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, cached->second.m_Asset));
                if (!current)
                {
                    releaseUnreferencedTextureSources(cached->second.m_Sources, {});
                    cached = m_MaterialGPUHandles.erase(cached);
                }
                else if (cached->second.m_MaterialRevision == info.m_Revision &&
                    cached->second.m_ShaderAsset == m_ShaderGPUAssetId)
                {
                    cached->second.m_LastUsedFrame = frameIndex;
                    return current->isReady() ? current : nullptr;
                }
            }
            std::vector<KLS_DerivedAssetManager::SourceRef> sources;
            std::vector<DerivedSourceIdentity> sourceAssets;
            sources.reserve(info.m_Textures.size() + 2);
            sourceAssets.reserve(info.m_Textures.size() + 2);
            sources.push_back({ KLS_ASSET_TYPE::KLSAT_MATERIAL, sourceMaterial->getUUID() });
            sourceAssets.push_back({ KLS_ASSET_TYPE::KLSAT_MATERIAL, materialId });
            sources.push_back({ KLS_ASSET_TYPE::KLSAT_SHADER_GPU, shaderAsset->getUUID() });
            sourceAssets.push_back({ KLS_ASSET_TYPE::KLSAT_SHADER_GPU, m_ShaderGPUAssetId });
            for (const auto& texture : info.m_Textures)
            {
                auto cpuTexture = std::dynamic_pointer_cast<KLS_Texture_CPU>(m_SourceAssets.findAssetById(texture.m_TextureAsset));
                if (!cpuTexture)
                {
                    const KLS_UUID cpuHandle = m_SourceAssets.getAssetById(texture.m_TextureAsset);
                    if (cpuHandle.m_UUID == 0) return nullptr;
                    cpuTexture = std::dynamic_pointer_cast<KLS_Texture_CPU>(m_SourceAssets.findAsset(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, cpuHandle));
                }
                if (!cpuTexture || !cpuTexture->isReady()) return nullptr;
                const KLS_UUID gpuHandle = m_Assets.request(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU,
                    { { KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, cpuTexture->getUUID() } });
                if (gpuHandle.m_UUID == 0) return nullptr;
                const KLS_AssetId gpuAsset = m_Assets.getAssetId(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, gpuHandle);
                if (!gpuAsset.isValid()) return nullptr;
                sources.push_back({ KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, gpuHandle });
                sourceAssets.push_back({ KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, gpuAsset });
            }

            KLS_AssetId materialGpuAsset;
            if (cached == m_MaterialGPUHandles.end())
            {
                const KLS_UUID handle = m_Assets.request(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, sources);
                if (handle.m_UUID == 0) return nullptr;
                materialGpuAsset = m_Assets.getAssetId(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, handle);
                if (!materialGpuAsset.isValid()) { (void)m_Assets.release(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, handle); return nullptr; }
                m_MaterialGPUHandles.emplace(materialId, MaterialGPUAssetEntry{
                    materialId, materialGpuAsset, frameIndex, info.m_Revision, m_ShaderGPUAssetId, std::move(sourceAssets) });
            }
            else
            {
                materialGpuAsset = cached->second.m_Asset;
                auto current = m_Assets.findById(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, materialGpuAsset);
                if (!current || !m_Assets.updateSources(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, current->getUUID(), sources)) return nullptr;
                releaseUnreferencedTextureSources(cached->second.m_Sources, sourceAssets);
                cached->second.m_Sources = std::move(sourceAssets);
                cached->second.m_LastUsedFrame = frameIndex;
                cached->second.m_MaterialRevision = info.m_Revision;
                cached->second.m_ShaderAsset = m_ShaderGPUAssetId;
            }
            auto material = std::dynamic_pointer_cast<const KLS_Material_GPU>(
                m_Assets.findById(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, materialGpuAsset));
            return material && material->isReady() ? material : nullptr;
        }

        void pruneCaches(std::uint64_t frameIndex)
        {
            using namespace KLS::core;
            constexpr std::uint64_t unusedFrameLimit = 180;
            if (frameIndex <= m_LastCacheMaintenanceFrame || frameIndex - m_LastCacheMaintenanceFrame < 30) return;
            m_LastCacheMaintenanceFrame = frameIndex;
            std::size_t resourceSetEntriesPruned = 0;
            std::size_t resourceSetsReleased = 0;
            std::size_t materialHandlesPruned = 0;
            std::size_t materialAssetsReleased = 0;
            std::size_t textureHandlesPruned = 0;
            std::size_t textureAssetsReleased = 0;
            for (auto entry = m_ResourceSets.begin(); entry != m_ResourceSets.end();)
            {
                if (frameIndex > entry->second.m_LastUsedFrame && frameIndex - entry->second.m_LastUsedFrame > unusedFrameLimit)
                {
                    ++resourceSetEntriesPruned;
                    if (m_Driver.releaseResourceSet(entry->second.m_ResourceSetAsset)) ++resourceSetsReleased;
                    entry = m_ResourceSets.erase(entry);
                }
                else ++entry;
            }
            for (auto entry = m_MaterialGPUHandles.begin(); entry != m_MaterialGPUHandles.end();)
            {
                if (frameIndex > entry->second.m_LastUsedFrame && frameIndex - entry->second.m_LastUsedFrame > unusedFrameLimit)
                {
                    auto material = m_Assets.findById(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, entry->second.m_Asset);
                    ++materialHandlesPruned;
                    if (material && m_Assets.release(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, material->getUUID())) ++materialAssetsReleased;
                    releaseUnreferencedTextureSources(entry->second.m_Sources, {});
                    entry = m_MaterialGPUHandles.erase(entry);
                }
                else ++entry;
            }
            for (auto texture = m_SourceTextureHandles.begin(); texture != m_SourceTextureHandles.end();)
            {
                if (frameIndex > texture->second.m_LastUsedFrame && frameIndex - texture->second.m_LastUsedFrame > unusedFrameLimit)
                {
                    auto asset = m_Assets.findById(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, texture->second.m_Asset);
                    ++textureHandlesPruned;
                    if (asset && m_Assets.release(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, asset->getUUID())) ++textureAssetsReleased;
                    texture = m_SourceTextureHandles.erase(texture);
                }
                else ++texture;
            }
            if (resourceSetEntriesPruned != 0 || materialHandlesPruned != 0 || textureHandlesPruned != 0)
            {
                //KLS_INFO("Render asset cache eviction at frame {}: resource sets {}/{} released, material GPU assets {}/{} released, source textures {}/{} released",
                    //frameIndex, resourceSetsReleased, resourceSetEntriesPruned,
                    //materialAssetsReleased, materialHandlesPruned, textureAssetsReleased, textureHandlesPruned);
            }
        }

        void releaseUnreferencedTextureSources(const std::vector<DerivedSourceIdentity>& oldSources,
            const std::vector<DerivedSourceIdentity>& newSources)
        {
            using namespace KLS::core;
            for (const auto& oldSource : oldSources)
            {
                if (oldSource.m_Type != KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU) continue;
                const bool retained = std::find(newSources.begin(), newSources.end(), oldSource) != newSources.end();
                if (retained) continue;
                auto texture = m_Assets.findById(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, oldSource.m_Asset);
                if (texture) (void)m_Assets.release(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, texture->getUUID());
                for (auto cached = m_SourceTextureHandles.begin(); cached != m_SourceTextureHandles.end();)
                {
                    if (cached->second.m_Asset == oldSource.m_Asset) cached = m_SourceTextureHandles.erase(cached);
                    else ++cached;
                }
            }
        }

        std::shared_ptr<const KLS::core::KLS_Texture_GPU> resolveTextureAsset(KLS::core::KLS_AssetId textureAsset, std::uint64_t frameIndex)
        {
            using namespace KLS::core;
            if (!textureAsset.isValid()) return nullptr;
            auto cpuTexture = std::dynamic_pointer_cast<KLS_Texture_CPU>(m_SourceAssets.findAssetById(textureAsset));
            if (!cpuTexture)
            {
                const KLS_UUID cpuHandle = m_SourceAssets.getAssetById(textureAsset);
                if (cpuHandle.m_UUID == 0) return nullptr;
                cpuTexture = std::dynamic_pointer_cast<KLS_Texture_CPU>(m_SourceAssets.findAsset(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, cpuHandle));
            }
            if (!cpuTexture || !cpuTexture->isReady()) return nullptr;

            auto cached = m_SourceTextureHandles.find(textureAsset);
            if (cached != m_SourceTextureHandles.end())
            {
                auto gpuTexture = std::dynamic_pointer_cast<const KLS_Texture_GPU>(
                    m_Assets.findById(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, cached->second.m_Asset));
                if (gpuTexture)
                {
                    cached->second.m_LastUsedFrame = frameIndex;
                    return gpuTexture;
                }
                m_SourceTextureHandles.erase(cached);
            }
            const KLS_UUID gpuHandle = m_Assets.request(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU,
                { { KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, cpuTexture->getUUID() } });
            if (gpuHandle.m_UUID == 0) return nullptr;
            const KLS_AssetId gpuAsset = m_Assets.getAssetId(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, gpuHandle);
            if (!gpuAsset.isValid()) { (void)m_Assets.release(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, gpuHandle); return nullptr; }
            m_SourceTextureHandles.emplace(textureAsset, SourceTextureAssetEntry{ gpuAsset, frameIndex });
            return std::dynamic_pointer_cast<const KLS_Texture_GPU>(m_Assets.findById(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, gpuAsset));
        }
        struct ResourceSetCacheKey
        {
            KLS::core::KLS_AssetId m_Pipeline;
            KLS::core::KLS_AssetId m_MaterialAsset;
            std::uint64_t m_MaterialRevision = 0;
            std::uint64_t m_ShaderRevision = 0;
            std::vector<KLS::core::KLS_AssetId> m_Textures;
            std::vector<std::uint64_t> m_TextureRevisions;
            friend bool operator==(const ResourceSetCacheKey&, const ResourceSetCacheKey&) = default;
        };
        struct ResourceSetCacheKeyHash
        {
            std::size_t operator()(const ResourceSetCacheKey& key) const noexcept
            {
                std::size_t seed = std::hash<KLS::core::KLS_AssetId>{}(key.m_Pipeline);
                const auto combine = [&seed](std::size_t value)
                { seed ^= value + static_cast<std::size_t>(0x9e3779b9u) + (seed << 6) + (seed >> 2); };
                combine(std::hash<KLS::core::KLS_AssetId>{}(key.m_MaterialAsset));
                combine(std::hash<std::uint64_t>{}(key.m_MaterialRevision));
                combine(std::hash<std::uint64_t>{}(key.m_ShaderRevision));
                for (std::size_t index = 0; index < key.m_Textures.size(); ++index)
                {
                    combine(std::hash<KLS::core::KLS_AssetId>{}(key.m_Textures[index]));
                    if (index < key.m_TextureRevisions.size())
                        combine(std::hash<std::uint64_t>{}(key.m_TextureRevisions[index]));
                }
                return seed;
            }
        };
        struct ResourceSetCacheEntry
        {
            KLS::core::KLS_AssetId m_PipelineAsset;
            KLS::core::KLS_AssetId m_MaterialAsset;
            std::uint64_t m_MaterialRevision = 0;
            std::vector<KLS::core::KLS_AssetId> m_TextureAssets;
            KLS::core::KLS_AssetId m_ResourceSetAsset;
            std::uint64_t m_ShaderRevision = 0;
            std::uint64_t m_LastUsedFrame = 0;
        };
        struct MaterialGPUAssetEntry
        {
            KLS::core::KLS_AssetId m_MaterialAsset;
            KLS::core::KLS_AssetId m_Asset;
            std::uint64_t m_LastUsedFrame = 0;
            std::uint64_t m_MaterialRevision = 0;
            KLS::core::KLS_AssetId m_ShaderAsset;
            std::vector<DerivedSourceIdentity> m_Sources;
        };
        std::unordered_map<ResourceSetCacheKey, ResourceSetCacheEntry, ResourceSetCacheKeyHash> m_ResourceSets;
        std::unordered_map<KLS::core::KLS_AssetId, MaterialGPUAssetEntry> m_MaterialGPUHandles;
        struct MaterialResolutionCounts
        {
            std::size_t m_Resolutions = 0;
            std::size_t m_Ready = 0;
            bool m_Reported = false;
        };
        std::unordered_map<KLS::core::KLS_ViewId, MaterialResolutionCounts> m_LastMaterialResolutionCounts;
        std::uint64_t m_LastCacheMaintenanceFrame = 0;
        std::uint64_t m_LastRevision = 0;
        std::uint64_t m_LastUnsupportedResourceRevision = 0;
        std::uint64_t m_LastResourceSetFailureRevision = 0;
        std::uint64_t m_LastInvalidInterfaceRevision = 0;
    };

    std::shared_ptr<KLS_RenderPreparationSystem> KLS_CreateMeshPipelineSystem(std::string name,
        KLS_AssetManager& sourceAssets, KLS_DerivedAssetManager& assets, KLS_Driver& driver,
        KLS_PipelineVariantCache& cache, KLS_AssetId shaderGPUAssetId, KLS_AssetId shaderAssetId,
        KLS_AssetId defaultShaderAssetId)
    {
        return std::make_shared<KLS_MeshPipelineSystem>(std::move(name), sourceAssets, assets, driver,
            cache, shaderGPUAssetId, shaderAssetId, defaultShaderAssetId);
    }

} // namespace

