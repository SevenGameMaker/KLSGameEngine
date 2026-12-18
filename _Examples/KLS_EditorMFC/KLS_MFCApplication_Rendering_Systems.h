#pragma once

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

#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>
#include <unordered_map>

namespace
{

    class HelloWorldMeshPipelineSystem final : public KLS::core::KLS_RenderPreparationSystem
    {
    public:
        HelloWorldMeshPipelineSystem(KLS::core::KLS_AssetManager& sourceAssets, KLS::core::KLS_DerivedAssetManager& assets, KLS::core::KLS_Driver& driver,
            KLS::core::KLS_PipelineVariantCache& cache, KLS::core::KLS_AssetId shaderGPUAssetId, KLS::core::KLS_AssetId shaderAssetId)
            : KLS::core::KLS_RenderPreparationSystem(nullptr), m_SourceAssets(sourceAssets), m_Assets(assets), m_Driver(driver), m_Cache(cache), m_ShaderGPUAssetId(shaderGPUAssetId),
            m_ShaderAssetId(shaderAssetId) {}
        const char* getName() const noexcept override { return "HelloWorld Mesh Pipeline System"; }
        bool prepareRender(const KLS::core::KLS_RenderFrameContext& frame, KLS::core::KLS_RenderData& output, std::string& error) override
        {
            using namespace KLS::core;
            if (!m_ShaderGPUAssetId.isValid()) return true;
            auto asset = m_Assets.findById(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, m_ShaderGPUAssetId);
            auto* shader = asset ? dynamic_cast<KLS_Shader_GPU*>(asset.get()) : nullptr;
            const auto snapshot = shader ? shader->getSnapshot() : nullptr;
            if (!snapshot || snapshot->m_Stages.empty()) return true;
            KLS_PipelineVariantDescription key;
            key.m_ShaderAsset = m_ShaderAssetId;
            key.m_ShaderRevision = snapshot->m_SourceRevision;
            if (m_LastRevision != key.m_ShaderRevision)
            {
                for (const KLS_AssetId id : m_Cache.invalidateShader(m_ShaderAssetId, key.m_ShaderRevision))
                    (void)m_Driver.releaseGraphicsPipeline(id);
                m_LastRevision = key.m_ShaderRevision;
            }
            key.m_CullMode = KLS_PIPELINE_CULL_MODE::KLS_NONE;
            key.m_PushConstantSize = 0;
            key.m_PushConstantStageMask = 0;
            key.m_VertexBindings.push_back({ 0, sizeof(KLS_Vertex), KLS_VERTEX_RATE::KLS_PER_VERTEX });
            std::vector<KLS_ShaderModuleBinding> modules;
            for (const auto& stage : snapshot->m_Stages)
            {
                modules.push_back({ stage.m_Stage, stage.m_EntryPoint, stage.m_Module });
                key.m_PushConstantSize = std::max(key.m_PushConstantSize, stage.m_Interface.m_PushConstantSize);
                key.m_PushConstantStageMask |= stage.m_Interface.m_PushConstantStageMask;
                if (stage.m_Stage == KLS_SHADER_STAGE::KLS_VERTEX)
                {
                    for (const auto& input : stage.m_Interface.m_VertexInputs)
                    {
                        std::uint32_t offset = 0;
                        switch (input.m_Location)
                        {
                        case 0: offset = static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_Position)); break;
                        case 1: offset = static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_Normal)); break;
                        case 2: offset = static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_UV)); break;
                        case 3: offset = static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_Tangent)); break;
                        default: error = "HelloWorld mesh vertex layout has no stream for reflected input location " + std::to_string(input.m_Location); return false;
                        }
                        key.m_VertexAttributes.push_back({ input.m_Location, 0, input.m_Format, offset });
                    }
                }
                for (const auto& reflected : stage.m_Interface.m_Resources)
                {
                    const auto existing = std::find_if(key.m_ResourceBindings.begin(), key.m_ResourceBindings.end(), [&reflected](const auto& item)
                        { return item.m_Set == reflected.m_Set && item.m_Binding == reflected.m_Binding; });
                    if (existing == key.m_ResourceBindings.end()) key.m_ResourceBindings.push_back(reflected);
                    else if (existing->m_Type != reflected.m_Type || existing->m_Count != reflected.m_Count)
                    {
                        error = "Shader stages disagree on a descriptor binding layout"; return false;
                    }
                    else existing->m_StageMask |= reflected.m_StageMask;
                }
            }
            std::vector<KLS_ShaderStageInterface> interfaces;
            interfaces.reserve(snapshot->m_Stages.size());
            for (const auto& stage : snapshot->m_Stages) interfaces.push_back(stage.m_Interface);
            std::string interfaceError;
            if (!KLS_ValidatePipelineInterface(key, interfaces, interfaceError))
            {
                if (m_LastInvalidInterfaceRevision != snapshot->m_SourceRevision)
                {
                    KLS_ERROR("HelloWorld shader/pipeline interface mismatch: {}", interfaceError);
                    m_LastInvalidInterfaceRevision = snapshot->m_SourceRevision;
                }
                return true;
            }
            constexpr KLS_RENDER_TARGET_FORMAT colors[] = { KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_SRGB, KLS_RENDER_TARGET_FORMAT::KLS_RGBA8_SRGB,
                KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_UNORM, KLS_RENDER_TARGET_FORMAT::KLS_RGBA8_UNORM };
            constexpr KLS_RENDER_TARGET_FORMAT depths[] = { KLS_RENDER_TARGET_FORMAT::KLS_D32_FLOAT, KLS_RENDER_TARGET_FORMAT::KLS_D24_UNORM_S8 };
            std::shared_ptr<const KLS_GraphicsPipelineResource> pipeline;
            for (auto color : colors)
            {
                if (pipeline) break;
                key.m_ColorFormats = { color };
                for (auto depth : depths)
                {
                    key.m_DepthFormat = depth;
                    const auto pipelineId = m_Cache.find(key);
                    pipeline = pipelineId.isValid() ? m_Driver.findGraphicsPipeline(pipelineId) : nullptr;
                    if (!pipeline) pipeline = m_Driver.createGraphicsPipelineResource(frame.m_WindowId, key, modules);
                    if (pipeline) { m_Cache.publish(key, pipeline->getAssetId()); break; }
                }
            }
            if (pipeline)
            {
                std::unordered_map<KLS_Entity, std::vector<const KLS_MeshMaterialFrameItem*>, KLS_EntityHash> materialsByEntity;
                for (const auto& item : output.get<KLS_MeshMaterialFrameItem>()) materialsByEntity[item.m_Entity].push_back(&item);

                for (const auto& mesh : output.get<KLS_MeshGPUFrameItem>())
                {
                    std::vector<std::shared_ptr<const KLS_Texture_GPU>> boundTextures;
                    std::vector<KLS_AssetId> boundTextureIds;
                    std::shared_ptr<const KLS_ResourceSetResource> resourceSet;
                    const KLS_AssetId materialId = mesh.m_Source.m_MaterialAsset;
                    const KLS_AssetId importedTextureAsset = mesh.m_Source.m_ImportedDiffuseTextureAsset;
                    const KLS_MaterialCPUInfo* materialInfo = nullptr;
                    std::shared_ptr<const KLS_Material_GPU> materialGPU;
                    KLS_Material_GPU::Snapshot materialGPUSnapshot;
                    const auto foundMaterial = materialsByEntity.find(mesh.m_Source.m_Entity);
                    if (foundMaterial != materialsByEntity.end())
                    {
                        const auto resolved = std::find_if(foundMaterial->second.begin(), foundMaterial->second.end(),
                            [&materialId](const auto* item) { return item->m_MaterialAsset == materialId; });
                        if (resolved != foundMaterial->second.end() && (*resolved)->m_Material)
                            materialInfo = (*resolved)->m_Material.get();
                    }
                    if (materialInfo && materialInfo->m_ShaderProgram.isValid() && materialInfo->m_ShaderProgram != m_ShaderAssetId)
                        continue;
                    if (materialInfo != nullptr)
                    {
                        materialGPU = resolveMaterialGPU(materialId, *materialInfo, frame.m_FrameIndex);
                        materialGPUSnapshot = materialGPU ? materialGPU->getSnapshot() : nullptr;
                        if (!materialGPUSnapshot || !materialGPUSnapshot->m_SourceMaterial ||
                            materialGPUSnapshot->m_SourceRevision != materialInfo->m_Revision) continue;
                    }

                    std::vector<KLS_ResourceBindingValue> values;
                    bool supported = true;
                    for (const auto& binding : key.m_ResourceBindings)
                    {
                        if (binding.m_Count != 1) { supported = false; break; }
                        KLS_ResourceBindingValue value;
                        value.m_Set = binding.m_Set;
                        value.m_Binding = binding.m_Binding;
                        value.m_Type = binding.m_Type;
                        if (binding.m_Type == KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE ||
                            binding.m_Type == KLS_RESOURCE_BINDING_TYPE::KLS_COMBINED_IMAGE_SAMPLER)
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
                                bindingTexture = resolveTextureAsset(importedTextureAsset, frame.m_FrameIndex);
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
                        std::vector<std::uint64_t> boundTextureRevisions;
                        boundTextureRevisions.reserve(boundTextures.size());
                        for (const auto& texture : boundTextures) boundTextureRevisions.push_back(texture->getRevision());
                        const std::uint64_t materialRevision = materialInfo ? materialInfo->m_Revision : 0;
                        m_ResourceSets.erase(std::remove_if(m_ResourceSets.begin(), m_ResourceSets.end(),
                            [this, &materialId, materialRevision, &key](const ResourceSetCacheEntry& entry)
                            {
                                const bool stale = entry.m_MaterialAsset == materialId &&
                                    (entry.m_MaterialRevision != materialRevision || entry.m_ShaderRevision != key.m_ShaderRevision);
                                if (stale) (void)m_Driver.releaseResourceSet(entry.m_ResourceSetAsset);
                                return stale;
                            }),
                            m_ResourceSets.end());
                        const auto cached = std::find_if(m_ResourceSets.begin(), m_ResourceSets.end(),
                            [&pipeline, &boundTextureIds, &boundTextureRevisions, &key, &materialId, materialRevision](const ResourceSetCacheEntry& entry)
                            { return entry.m_PipelineAsset == pipeline->getAssetId() && entry.m_TextureAssets == boundTextureIds && entry.m_TextureRevisions == boundTextureRevisions &&
                            entry.m_MaterialAsset == materialId && entry.m_MaterialRevision == materialRevision &&
                            entry.m_ShaderRevision == key.m_ShaderRevision; });
                        if (cached != m_ResourceSets.end())
                        {
                            resourceSet = m_Driver.findResourceSet(cached->m_ResourceSetAsset);
                            cached->m_LastUsedFrame = frame.m_FrameIndex;
                        }
                        if (!resourceSet)
                        {
                            auto created = m_Driver.createResourceSet(pipeline, values);
                            if (!created) continue;
                            const KLS_AssetId resourceSetId = created->getAssetId();
                            if (cached != m_ResourceSets.end())
                            {
                                (void)m_Driver.releaseResourceSet(cached->m_ResourceSetAsset);
                                *cached = { pipeline->getAssetId(), materialId, materialRevision, boundTextureIds, boundTextureRevisions,
                                    resourceSetId, key.m_ShaderRevision, frame.m_FrameIndex };
                            }
                            else
                            {
                                m_ResourceSets.push_back({ pipeline->getAssetId(), materialId, materialRevision,
                                    boundTextureIds, boundTextureRevisions, resourceSetId, key.m_ShaderRevision, frame.m_FrameIndex });
                            }
                            resourceSet = std::move(created);
                            KLS_INFO("Created HelloWorld resource set for material {} revision {}", materialId.toString(), materialRevision);
                        }
                    }
                    output.emplace<KLS_MeshPipelineAssignment>(KLS_MeshPipelineAssignment{
                        mesh.m_Source.m_MeshAsset, materialId, pipeline->getAssetId(),
                        resourceSet ? resourceSet->getAssetId() : KLS_AssetId{}, mesh.m_Source.m_Entity, mesh.m_Source.m_SubMeshIndex });
                }
            }
            pruneCaches(frame.m_FrameIndex);
            return true;
        }
    private:
        KLS::core::KLS_AssetManager& m_SourceAssets;
        KLS::core::KLS_DerivedAssetManager& m_Assets;
        KLS::core::KLS_Driver& m_Driver;
        KLS::core::KLS_PipelineVariantCache& m_Cache;
        KLS::core::KLS_AssetId m_ShaderGPUAssetId;
        KLS::core::KLS_AssetId m_ShaderAssetId;
        struct SourceTextureHandleEntry
        {
            KLS::core::KLS_UUID m_Handle{ 0 };
            std::uint64_t m_LastUsedFrame = 0;
        };
        std::unordered_map<KLS::core::KLS_AssetId, SourceTextureHandleEntry> m_SourceTextureHandles;

        std::shared_ptr<const KLS::core::KLS_Material_GPU> resolveMaterialGPU(
            KLS::core::KLS_AssetId materialId, const KLS::core::KLS_MaterialCPUInfo& info, std::uint64_t frameIndex)
        {
            using namespace KLS::core;
            if (!materialId.isValid() || !m_ShaderGPUAssetId.isValid()) return nullptr;
            auto sourceMaterial = std::dynamic_pointer_cast<KLS_Material_CPU>(m_SourceAssets.findAssetById(materialId));
            if (sourceMaterial == nullptr || !sourceMaterial->isReady()) return nullptr;
            auto shaderAsset = std::dynamic_pointer_cast<KLS_Shader_GPU>(m_Assets.findById(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, m_ShaderGPUAssetId));
            if (!shaderAsset) return nullptr;
            const KLS_UUID shaderHandle = shaderAsset->getUUID();

            std::vector<KLS_DerivedAssetManager::SourceRef> sources;
            sources.reserve(info.m_Textures.size() + 2);
            sources.push_back({ KLS_ASSET_TYPE::KLSAT_MATERIAL, sourceMaterial->getUUID() });
            sources.push_back({ KLS_ASSET_TYPE::KLSAT_SHADER_GPU, shaderHandle });
            for (const auto& texture : info.m_Textures)
            {
                auto cpuTexture = std::dynamic_pointer_cast<KLS_Texture_CPU>(m_SourceAssets.findAssetById(texture.m_TextureAsset));
                if (cpuTexture == nullptr)
                {
                    (void)m_SourceAssets.getAssetById(texture.m_TextureAsset);
                    return nullptr;
                }
                if (!cpuTexture->isReady()) return nullptr;
                const KLS_UUID gpuHandle = m_Assets.request(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU,
                    { { KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, cpuTexture->getUUID() } });
                if (gpuHandle.m_UUID == 0) return nullptr;
                sources.push_back({ KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, gpuHandle });
            }

            auto cached = std::find_if(m_MaterialGPUHandles.begin(), m_MaterialGPUHandles.end(),
                [materialId](const MaterialGPUHandleEntry& entry) { return entry.m_MaterialAsset == materialId; });
            KLS_UUID handle{ 0 };
            if (cached == m_MaterialGPUHandles.end())
            {
                handle = m_Assets.request(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, sources);
                if (handle.m_UUID == 0) return nullptr;
                m_MaterialGPUHandles.push_back({ materialId, handle, frameIndex, std::move(sources) });
            }
            else
            {
                handle = cached->m_Handle;
                cached->m_LastUsedFrame = frameIndex;
                if (!m_Assets.updateSources(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, handle, sources)) return nullptr;
                releaseUnreferencedTextureSources(cached->m_Sources, sources);
                cached->m_Sources = std::move(sources);
            }
            auto asset = m_Assets.find(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, handle);
            auto material = std::dynamic_pointer_cast<const KLS_Material_GPU>(asset);
            return material != nullptr && material->isReady() ? material : nullptr;
        }

        void pruneCaches(std::uint64_t frameIndex)
        {
            using namespace KLS::core;
            constexpr std::uint64_t unusedFrameLimit = 180;
            if (frameIndex <= m_LastCacheMaintenanceFrame || frameIndex - m_LastCacheMaintenanceFrame < 30) return;
            m_LastCacheMaintenanceFrame = frameIndex;
            m_ResourceSets.erase(std::remove_if(m_ResourceSets.begin(), m_ResourceSets.end(),
                [this, frameIndex](const ResourceSetCacheEntry& entry)
                {
                    const bool unused = frameIndex > entry.m_LastUsedFrame && frameIndex - entry.m_LastUsedFrame > unusedFrameLimit;
                    if (unused) (void)m_Driver.releaseResourceSet(entry.m_ResourceSetAsset);
                    return unused;
                }), m_ResourceSets.end());
            for (auto entry = m_MaterialGPUHandles.begin(); entry != m_MaterialGPUHandles.end();)
            {
                if (frameIndex > entry->m_LastUsedFrame && frameIndex - entry->m_LastUsedFrame > unusedFrameLimit)
                {
                    if (m_Assets.release(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, entry->m_Handle))
                    {
                        releaseUnreferencedTextureSources(entry->m_Sources, {});
                        entry = m_MaterialGPUHandles.erase(entry);
                    }
                    else ++entry;
                }
                else ++entry;
            }
            for (auto texture = m_SourceTextureHandles.begin(); texture != m_SourceTextureHandles.end();)
            {
                if (frameIndex > texture->second.m_LastUsedFrame && frameIndex - texture->second.m_LastUsedFrame > unusedFrameLimit &&
                    m_Assets.release(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, texture->second.m_Handle))
                    texture = m_SourceTextureHandles.erase(texture);
                else ++texture;
            }
        }

        void releaseUnreferencedTextureSources(const std::vector<KLS::core::KLS_DerivedAssetManager::SourceRef>& oldSources,
            const std::vector<KLS::core::KLS_DerivedAssetManager::SourceRef>& newSources)
        {
            using namespace KLS::core;
            for (const auto& oldSource : oldSources)
            {
                if (oldSource.m_Type != KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU) continue;
                const bool retained = std::any_of(newSources.begin(), newSources.end(), [&oldSource](const auto& source)
                    { return source.m_Type == oldSource.m_Type && source.m_UUID == oldSource.m_UUID; });
                if (retained || !m_Assets.release(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, oldSource.m_UUID)) continue;
                for (auto texture = m_SourceTextureHandles.begin(); texture != m_SourceTextureHandles.end();) {
                    if (texture->second.m_Handle == oldSource.m_UUID) texture = m_SourceTextureHandles.erase(texture);
                    else ++texture;
                }
            }
        }

        std::shared_ptr<const KLS::core::KLS_Texture_GPU> resolveTextureAsset(KLS::core::KLS_AssetId textureAsset, std::uint64_t frameIndex)
        {
            using namespace KLS::core;
            if (!textureAsset.isValid()) return nullptr;
            auto cached = m_SourceTextureHandles.find(textureAsset);
            KLS_UUID gpuHandle{ 0 };
            if (cached != m_SourceTextureHandles.end()) { gpuHandle = cached->second.m_Handle; cached->second.m_LastUsedFrame = frameIndex; }
            else
            {
                try
                {
                    const KLS_UUID cpuHandle = m_SourceAssets.getAssetById(textureAsset);
                    if (cpuHandle.m_UUID == 0) return nullptr;
                    gpuHandle = m_Assets.request(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU,
                        { { KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, cpuHandle } });
                    if (gpuHandle.m_UUID == 0) return nullptr;
                    m_SourceTextureHandles.emplace(textureAsset, SourceTextureHandleEntry{ gpuHandle, frameIndex });
                }
                catch (const std::exception& exception)
                {
                    KLS_WARN("Unable to request mesh-authored texture asset {}: {}", textureAsset.toString(), exception.what());
                    return nullptr;
                }
            }
            return std::dynamic_pointer_cast<const KLS_Texture_GPU>(m_Assets.find(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, gpuHandle));
        }
        struct ResourceSetCacheEntry
        {
            KLS::core::KLS_AssetId m_PipelineAsset;
            KLS::core::KLS_AssetId m_MaterialAsset;
            std::uint64_t m_MaterialRevision = 0;
            std::vector<KLS::core::KLS_AssetId> m_TextureAssets;
            std::vector<std::uint64_t> m_TextureRevisions;
            KLS::core::KLS_AssetId m_ResourceSetAsset;
            std::uint64_t m_ShaderRevision = 0;
            std::uint64_t m_LastUsedFrame = 0;
        };
        struct MaterialGPUHandleEntry
        {
            KLS::core::KLS_AssetId m_MaterialAsset;
            KLS::core::KLS_UUID m_Handle{ 0 };
            std::uint64_t m_LastUsedFrame = 0;
            std::vector<KLS::core::KLS_DerivedAssetManager::SourceRef> m_Sources;
        };
        std::vector<ResourceSetCacheEntry> m_ResourceSets;
        std::vector<MaterialGPUHandleEntry> m_MaterialGPUHandles;
        std::uint64_t m_LastCacheMaintenanceFrame = 0;
        std::uint64_t m_LastRevision = 0;
        std::uint64_t m_LastUnsupportedResourceRevision = 0;
        std::uint64_t m_LastResourceSetFailureRevision = 0;
        std::uint64_t m_LastInvalidInterfaceRevision = 0;
    };

} // namespace
