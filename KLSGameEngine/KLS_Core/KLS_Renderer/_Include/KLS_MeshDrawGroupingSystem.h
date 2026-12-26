#pragma once

#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace KLS::core
{
    // Resolves per-entity/fallback draw assignments once and groups visible mesh items by draw state
    // (pipeline, resource set, mesh, material). Sorting assumes opaque draws; transparent items need a
    // separate depth-ordered path. Scratch storage is reused, so one instance must not run concurrently.
    class KLS_MeshDrawGroupingSystem : public KLS_RenderPreparationSystem
    {
    public:
		KLS_MeshDrawGroupingSystem(KLS_Application* app) : KLS_RenderPreparationSystem(app) {}
        const char* getName() const noexcept override { return "KLS Mesh Draw Grouping System"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_VisibleMeshFrameItem>();
            contract.optional<KLS_MeshPipelineAssignment>();
            contract.produces<KLS_MeshDrawGroup>();
        }
        bool prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output, std::string& error) override;

    private:
        struct AssignmentKey
        {
            KLS_Entity m_Entity;
            KLS_AssetId m_Mesh;
            KLS_AssetId m_Material;
            std::uint32_t m_SubMesh = 0;
            friend bool operator==(const AssignmentKey&, const AssignmentKey&) = default;
        };
        struct AssignmentKeyHash { std::size_t operator()(const AssignmentKey& key) const noexcept; };
        struct DrawStateKey
        {
            KLS_AssetId m_MeshAsset;
            KLS_AssetId m_MaterialAsset;
            KLS_AssetId m_PipelineAsset;
            KLS_AssetId m_ResourceSetAsset;
            KLS_AssetId m_InstancedPipelineAsset;
            std::uint32_t m_SubMesh = 0;
            std::uint32_t m_LOD = 0;
            friend bool operator==(const DrawStateKey&, const DrawStateKey&) = default;
        };
        struct DrawStateKeyHash { std::size_t operator()(const DrawStateKey& key) const noexcept; };
        struct GroupBucket
        {
            DrawStateKey m_Key;
            KLS_AssetId m_GpuMeshAsset;
            KLS_AssetId m_InstancedPipelineAsset;
            std::size_t m_PipelineHash = 0;
            std::size_t m_ResourceSetHash = 0;
            std::size_t m_InstancedPipelineHash = 0;
            std::size_t m_MeshHash = 0;
            std::size_t m_MaterialHash = 0;
            std::vector<std::size_t> m_VisibleItemIndices;
        };
        struct ViewCounts { std::size_t m_Groups = 0; std::size_t m_Items = 0; std::size_t m_Assignments = 0; bool m_Reported = false; };

        std::unordered_map<KLS_ViewId, ViewCounts> m_LastCounts;
        std::unordered_map<AssignmentKey, const KLS_MeshPipelineAssignment*, AssignmentKeyHash> m_Assignments;
        std::unordered_map<DrawStateKey, std::size_t, DrawStateKeyHash> m_GroupIndices;
        std::vector<GroupBucket> m_GroupBuckets;
        std::vector<std::size_t> m_GroupOrder;
        std::size_t m_ActiveGroupCount = 0;
        bool m_HasEntityAssignments = false;
    };
}
