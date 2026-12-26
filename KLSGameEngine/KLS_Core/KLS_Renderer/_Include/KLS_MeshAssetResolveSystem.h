#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_GPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_CPU.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_EntityRenderData.h>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <unordered_map>

namespace KLS::core
{
    class KLS_ResourceSetResource;
    class KLS_GraphicsPipelineResource;
    // A mesh entity paired with the identity of its derived GPU mesh. Consumers resolve it
    // through KLS_DerivedAssetManager immediately before issuing backend work.
    struct KLS_MeshGPUFrameItem final
    {
        KLS_MeshRenderItem m_Source;
        KLS_AssetId m_GpuMeshAsset;
        KLS_Bounds3 m_LocalBounds;

        KLS_MeshGPUFrameItem(KLS_MeshRenderItem source, KLS_AssetId gpuMeshAsset, KLS_Bounds3 bounds)
            : m_Source(std::move(source)), m_GpuMeshAsset(gpuMeshAsset), m_LocalBounds(std::move(bounds)) {}
    };

    // CPU-only culling input. Bounds are extracted from the mesh snapshot without requesting
    // or realizing a GPU mesh, allowing per-view visibility to reject work before upload.
    struct KLS_MeshCullCandidate final
    {
        KLS_MeshRenderItem m_Source;
        KLS_Bounds3 m_LocalBounds;
        KLS_MeshCullCandidate(KLS_MeshRenderItem source, KLS_Bounds3 bounds)
            : m_Source(std::move(source)), m_LocalBounds(std::move(bounds)) {}
    };

    struct KLS_VisibleMeshCullCandidate final
    {
        const KLS_MeshCullCandidate* m_Item = nullptr;
        explicit KLS_VisibleMeshCullCandidate(const KLS_MeshCullCandidate& item) noexcept : m_Item(&item) {}
    };

    // Non-owning reference to a GPU item in the sealed per-view packet store. The view store outlives
    // material resolution, grouping, and renderer contribution for this view.
    struct KLS_VisibleMeshFrameItem final
    {
        const KLS_MeshGPUFrameItem* m_Item = nullptr;
        explicit KLS_VisibleMeshFrameItem(const KLS_MeshGPUFrameItem& item) noexcept : m_Item(&item) {}
    };

    // Per-instance draw data. Mesh identity is carried by the enclosing draw group.
    struct KLS_PreparedMeshFrameItem final
    {
        KLS_Entity m_Entity;
        KLSC_Transform m_Transform;
        std::uint32_t m_SubMeshIndex = 0;
        std::uint32_t m_LOD = 0;

        explicit KLS_PreparedMeshFrameItem(const KLS_MeshGPUFrameItem& item)
            : m_Entity(item.m_Source.m_Entity), m_Transform(item.m_Source.m_Transform),
              m_SubMeshIndex(item.m_Source.m_SubMeshIndex), m_LOD(item.m_Source.m_LOD) {}
    };

    // A run of draws sharing mesh, material, pipeline and resource set. Grouping sorts by draw state, so it
    // assumes opaque draws; transparent items need a separate depth-ordered path.
    struct KLS_MeshDrawGroup final
    {
        KLS_AssetId m_MeshAsset;
        KLS_AssetId m_MaterialAsset;
        // Every item in a group shares mesh, submesh, LOD, material, pipeline and resource set,
        // so a group is exactly one instanceable draw.
        std::uint32_t m_SubMeshIndex = KLS_MESH_ALL_SUBMESHES;
        std::uint32_t m_LOD = 0;
        KLS_AssetId m_GpuMeshAsset;
        KLS_AssetId m_PipelineAsset;
        // Set by grouping when the group is submitted as one instanced draw; the direct variant remains the fallback.
        KLS_AssetId m_InstancedPipelineAsset;
        bool m_Instanced = false;
        KLS_AssetId m_ResourceSetAsset;
        std::vector<KLS_PreparedMeshFrameItem> m_Items;
    };

    // Optional upstream pipeline/resource selection. Assignments can target an entity/material/submesh;
    // KLS_MESH_ALL_SUBMESHES provides a fallback shared across the entity or mesh.
    struct KLS_MeshPipelineAssignment final
    {
        KLS_AssetId m_MeshAsset;
        KLS_AssetId m_MaterialAsset;
        KLS_AssetId m_PipelineAsset;
        KLS_AssetId m_ResourceSetAsset;
        KLS_Entity m_Entity;
        std::uint32_t m_SubMeshIndex = KLS_MESH_ALL_SUBMESHES;
        // Optional instanced permutation of m_Pipeline; it shares m_ResourceSet. Null when the shader has none.
        KLS_AssetId m_InstancedPipelineAsset;
    };

    // Resolves CPU mesh
    // issue backend commands; renderer modules consume the retained frame items later.
    class KLS_MeshAssetResolveSystem final : public KLS_RenderPreparationSystem
    {
    public:
        KLS_MeshAssetResolveSystem(KLS_AssetManager& assets, KLS_DerivedAssetManager& derivedAssets,
            std::filesystem::path textureDirectory) noexcept
            : KLS_RenderPreparationSystem(nullptr), m_Assets(assets), m_DerivedAssets(derivedAssets), m_TextureDirectory(std::move(textureDirectory)) {}

        const char* getName() const noexcept override { return "KLS Mesh Asset Resolve System"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_VisibleMeshCullCandidate>();
            contract.produces<KLS_MeshGPUFrameItem>();
            contract.produces<KLS_VisibleMeshFrameItem>();
        }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output, std::string& error) override;

    private:
        KLS_AssetManager& m_Assets;
        KLS_DerivedAssetManager& m_DerivedAssets;
        std::filesystem::path m_TextureDirectory;
        struct GpuMeshAssetEntry { KLS_AssetId m_Asset; std::uint64_t m_LastUsedFrame = 0; };
        std::unordered_map<KLS_AssetId, GpuMeshAssetEntry> m_GpuMeshAssets;
        // Revision-keyed data derived from the CPU mesh; rebuilt only when the CPU snapshot revision changes.
        struct MeshInfo
        {
            std::uint64_t m_Revision = 0;
            KLS_Bounds3 m_Bounds;
            std::vector<KLS_AssetId> m_TextureAssets;
            std::vector<std::uint32_t> m_TextureIds;
        };
        std::unordered_map<KLS_AssetId, MeshInfo> m_MeshInfo;
        // Interned imported-texture paths. Id 0 means "no imported texture"; ids are stable for the process.
        std::unordered_map<KLS_AssetId, std::uint32_t> m_TextureIds;
        // Per-frame result of resolving each unique mesh once, so per-item work is a single lookup.
        struct FrameMesh
        {
            bool m_Ready = false;
            KLS_AssetId m_GpuAssetId;
            const MeshInfo* m_Info = nullptr;
            std::uint32_t m_SubMeshCount = 0;
        };
        std::unordered_map<KLS_AssetId, FrameMesh> m_FrameMeshes;
        bool resolveMesh(const KLS_RenderFrameContext& frame, KLS_AssetId meshAsset, FrameMesh& result, std::string& error);
        std::uint32_t internTexture(KLS_AssetId texture);
        bool m_HasReportedResolution = false;
        std::size_t m_LastReportedResolvedCount = 0;
        std::size_t m_LastReportedSourceCount = 0;
    };
}
