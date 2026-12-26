#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>
#include <algorithm>
#include <filesystem>
#include <system_error>

namespace KLS::core
{
    std::uint32_t KLS_MeshAssetResolveSystem::internTexture(KLS_AssetId texture)
    {
        if (!texture.isValid()) return 0;
        const auto found = m_TextureIds.find(texture);
        if (found != m_TextureIds.end()) return found->second;
        const auto id = static_cast<std::uint32_t>(m_TextureIds.size() + 1);
        m_TextureIds.emplace(texture, id);
        return id;
    }

    // Resolves one unique mesh asset. A mesh that is not ready yet is reported through result.m_Ready, not an error.
    bool KLS_MeshAssetResolveSystem::resolveMesh(const KLS_RenderFrameContext& frame, KLS_AssetId meshAsset,
        FrameMesh& result, std::string& error)
    {
        result = {};
        auto cpuAsset = m_Assets.findAssetById(meshAsset);
        if (cpuAsset != nullptr && cpuAsset->getType() != KLS_ASSET_TYPE::KLSAT_MESH_CPU) cpuAsset.reset();
        if (cpuAsset == nullptr)
        {
            const KLS_UUID requestedCpuMeshId = m_Assets.getAssetById(meshAsset);
            if (requestedCpuMeshId.m_UUID == 0) { return true; }
            cpuAsset = m_Assets.findAsset(KLS_ASSET_TYPE::KLSAT_MESH_CPU, requestedCpuMeshId);
        }
        if (cpuAsset == nullptr || !cpuAsset->isReady()) { return true; }
        const KLS_UUID cpuMeshId = cpuAsset->getUUID();

        auto handle = m_GpuMeshAssets.find(meshAsset);
        if (handle == m_GpuMeshAssets.end())
        {
            const KLS_UUID gpuHandle = m_DerivedAssets.request(KLS_ASSET_TYPE::KLSAT_MESH_GPU,
                { { KLS_ASSET_TYPE::KLSAT_MESH_CPU, cpuMeshId } });
            if (gpuHandle.m_UUID == 0)
            {
                error = "Failed to request a derived GPU mesh for CPU mesh UUID " + meshAsset.toString();
                return false;
            }
            const KLS_AssetId gpuMeshAsset = m_DerivedAssets.getAssetId(KLS_ASSET_TYPE::KLSAT_MESH_GPU, gpuHandle);
            if (!gpuMeshAsset.isValid())
            {
                error = "Derived GPU mesh has no asset identity for " + meshAsset.toString();
                (void)m_DerivedAssets.release(KLS_ASSET_TYPE::KLSAT_MESH_GPU, gpuHandle);
                return false;
            }
            handle = m_GpuMeshAssets.emplace(meshAsset, GpuMeshAssetEntry{ gpuMeshAsset, frame.m_FrameIndex }).first;
        }

        handle->second.m_LastUsedFrame = frame.m_FrameIndex;
        auto gpuAsset = m_DerivedAssets.findById(KLS_ASSET_TYPE::KLSAT_MESH_GPU, handle->second.m_Asset);
        auto gpuMesh = std::dynamic_pointer_cast<const KLS_Mesh_GPU>(gpuAsset);
        if (gpuMesh == nullptr || !gpuMesh->isReady()) { return true; }

        const auto cpuMesh = std::dynamic_pointer_cast<const KLS_Mesh_CPU>(cpuAsset);
        const auto snapshot = cpuMesh != nullptr ? cpuMesh->getSnapshot() : nullptr;
        if (snapshot != nullptr)
        {
            auto cached = m_MeshInfo.find(meshAsset);
            if (cached == m_MeshInfo.end() || cached->second.m_Revision != snapshot->m_Revision)
            {
                MeshInfo info;
                info.m_Revision = snapshot->m_Revision;
                if (!snapshot->m_Vertices.empty())
                {
                    info.m_Bounds.m_IsValid = true;
                    const auto& first = snapshot->m_Vertices.front().m_Position;
                    info.m_Bounds.m_Min = { first.x, first.y, first.z };
                    info.m_Bounds.m_Max = info.m_Bounds.m_Min;
                    for (const auto& vertex : snapshot->m_Vertices)
                    {
                        info.m_Bounds.m_Min[0] = std::min(info.m_Bounds.m_Min[0], vertex.m_Position.x);
                        info.m_Bounds.m_Min[1] = std::min(info.m_Bounds.m_Min[1], vertex.m_Position.y);
                        info.m_Bounds.m_Min[2] = std::min(info.m_Bounds.m_Min[2], vertex.m_Position.z);
                        info.m_Bounds.m_Max[0] = std::max(info.m_Bounds.m_Max[0], vertex.m_Position.x);
                        info.m_Bounds.m_Max[1] = std::max(info.m_Bounds.m_Max[1], vertex.m_Position.y);
                        info.m_Bounds.m_Max[2] = std::max(info.m_Bounds.m_Max[2], vertex.m_Position.z);
                    }
                }
                info.m_TextureAssets.reserve(snapshot->m_SubMeshMaterialSources.size());
                info.m_TextureIds.reserve(snapshot->m_SubMeshMaterialSources.size());
                for (const auto& source : snapshot->m_SubMeshMaterialSources)
                {
                    KLS_AssetId textureAsset;
                    if (!source.m_DiffuseTexturePath.empty())
                    {
                        const auto texturePath = m_TextureDirectory / std::filesystem::path(source.m_DiffuseTexturePath).filename();
                        std::error_code ec;
                        if (std::filesystem::is_regular_file(texturePath, ec) && !ec)
                            textureAsset = m_Assets.getPersistentAssetId(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, texturePath);
                    }
                    info.m_TextureIds.push_back(internTexture(textureAsset));
                    info.m_TextureAssets.push_back(textureAsset);
                }
                cached = m_MeshInfo.insert_or_assign(meshAsset, std::move(info)).first;
            }
            // unordered_map nodes are stable, so the pointer survives later insertions this frame.
            result.m_Info = &cached->second;
        }
        result.m_SubMeshCount = gpuMesh->getDescription().m_SubMeshCount;
        result.m_GpuAssetId = handle->second.m_Asset;
        if (!result.m_GpuAssetId.isValid())
        {
            error = "Derived GPU mesh has no asset identity for " + meshAsset.toString();
            return false;
        }
        result.m_Ready = true;
        return true;
    }

    bool KLS_MeshAssetResolveSystem::prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output,
        std::string& error)
    {
        error.clear();
        const auto candidates = output.get<KLS_VisibleMeshCullCandidate>();
        const std::size_t firstResolvedItem = output.count<KLS_MeshGPUFrameItem>();
        std::size_t resolvedCount = 0;
        m_FrameMeshes.clear();
        for (const KLS_VisibleMeshCullCandidate& candidate : candidates)
        {
            if (candidate.m_Item == nullptr) continue;
            const KLS_MeshRenderItem& item = candidate.m_Item->m_Source;
            if (!item.m_MeshAsset.isValid()) { continue; }

            auto found = m_FrameMeshes.find(item.m_MeshAsset);
            if (found == m_FrameMeshes.end())
            {
                FrameMesh resolvedMesh;
                if (!resolveMesh(frame, item.m_MeshAsset, resolvedMesh, error)) { return false; }
                found = m_FrameMeshes.emplace(item.m_MeshAsset, std::move(resolvedMesh)).first;
            }
            const FrameMesh& mesh = found->second;
            if (!mesh.m_Ready) { continue; }

            const KLS_Bounds3 bounds = mesh.m_Info != nullptr ? mesh.m_Info->m_Bounds : KLS_Bounds3{};
            const auto applyTexture = [&mesh, this](KLS_MeshRenderItem& target, std::uint32_t subMeshIndex)
            {
                if (mesh.m_Info != nullptr && subMeshIndex < mesh.m_Info->m_TextureAssets.size())
                {
                    target.m_ImportedDiffuseTextureAsset = mesh.m_Info->m_TextureAssets[subMeshIndex];
                    target.m_ImportedDiffuseTextureId = mesh.m_Info->m_TextureIds[subMeshIndex];
                }
                else target.m_ImportedDiffuseTextureId = internTexture(target.m_ImportedDiffuseTextureAsset);
            };
            // Expand whole-mesh requests into per-submesh items so imported MTL texture metadata
            // and explicit KLS material overrides remain aligned with each draw range.
            if (item.m_SubMeshIndex == KLS_MESH_ALL_SUBMESHES)
            {
                for (std::uint32_t subMeshIndex = 0; subMeshIndex < mesh.m_SubMeshCount; ++subMeshIndex)
                {
                    KLS_MeshRenderItem expanded = item;
                    expanded.m_SubMeshIndex = subMeshIndex;
                    applyTexture(expanded, subMeshIndex);
                    if (subMeshIndex < KLS_MAX_SUBMESH_MATERIAL_OVERRIDES &&
                        expanded.m_SubMeshMaterials[subMeshIndex].isValid())
                        expanded.m_MaterialAsset = expanded.m_SubMeshMaterials[subMeshIndex];
                    output.emplace<KLS_MeshGPUFrameItem>(std::move(expanded), mesh.m_GpuAssetId, bounds);
                }
            }
            else
            {
                KLS_MeshRenderItem resolved = item;
                applyTexture(resolved, resolved.m_SubMeshIndex);
                if (resolved.m_SubMeshIndex < KLS_MAX_SUBMESH_MATERIAL_OVERRIDES &&
                    resolved.m_SubMeshMaterials[resolved.m_SubMeshIndex].isValid())
                    resolved.m_MaterialAsset = resolved.m_SubMeshMaterials[resolved.m_SubMeshIndex];
                output.emplace<KLS_MeshGPUFrameItem>(std::move(resolved), mesh.m_GpuAssetId, bounds);
            }
            ++resolvedCount;
        }
        constexpr std::uint64_t unusedFrameLimit = 180;
        for (auto cached = m_GpuMeshAssets.begin(); cached != m_GpuMeshAssets.end();)
        {
            if (frame.m_FrameIndex > cached->second.m_LastUsedFrame &&
                frame.m_FrameIndex - cached->second.m_LastUsedFrame > unusedFrameLimit)
            {
                auto gpuMesh = m_DerivedAssets.findById(KLS_ASSET_TYPE::KLSAT_MESH_GPU, cached->second.m_Asset);
                if (gpuMesh != nullptr) (void)m_DerivedAssets.release(KLS_ASSET_TYPE::KLSAT_MESH_GPU, gpuMesh->getUUID());
                m_MeshInfo.erase(cached->first);
                cached = m_GpuMeshAssets.erase(cached);
            }
            else ++cached;
        }
        const auto resolvedItems = output.get<KLS_MeshGPUFrameItem>();
        for (std::size_t index = firstResolvedItem; index < resolvedItems.size(); ++index)
            output.emplace<KLS_VisibleMeshFrameItem>(resolvedItems[index]);

        if (!m_HasReportedResolution || resolvedCount != m_LastReportedResolvedCount || candidates.size() != m_LastReportedSourceCount)
        {
            KLS_INFO("Mesh asset resolution retained {}/{} ready GPU meshes for rendering", resolvedCount, candidates.size());
            m_LastReportedResolvedCount = resolvedCount;
            m_LastReportedSourceCount = candidates.size();
            m_HasReportedResolution = true;
        }
        return true;
    }
}
