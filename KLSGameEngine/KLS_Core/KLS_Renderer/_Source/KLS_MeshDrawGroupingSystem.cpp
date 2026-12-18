#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshDrawGroupingSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MaterialAssetResolveSystem.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <utility>

namespace KLS::core
{
    namespace
    {
        void combineHash(std::size_t& seed, std::size_t value) noexcept
        {
            seed ^= value + static_cast<std::size_t>(0x9e3779b9u) + (seed << 6) + (seed >> 2);
        }

        // Instancing trades one upload plus an instance-rate fetch for fewer draw calls, so tiny groups stay direct.
        constexpr std::size_t k_MinInstancedItems = 4;
    }

    std::size_t KLS_MeshDrawGroupingSystem::AssignmentKeyHash::operator()(const AssignmentKey& key) const noexcept
    {
        std::size_t seed = KLS_EntityHash{}(key.m_Entity);
        combineHash(seed, std::hash<KLS_AssetId>{}(key.m_Mesh));
        combineHash(seed, std::hash<KLS_AssetId>{}(key.m_Material));
        combineHash(seed, std::hash<std::uint32_t>{}(key.m_SubMesh));
        return seed;
    }

    std::size_t KLS_MeshDrawGroupingSystem::DrawStateKeyHash::operator()(const DrawStateKey& key) const noexcept
    {
        std::size_t seed = std::hash<KLS_AssetId>{}(key.m_MeshAsset);
        combineHash(seed, std::hash<KLS_AssetId>{}(key.m_MaterialAsset));
        combineHash(seed, std::hash<KLS_AssetId>{}(key.m_PipelineAsset));
        combineHash(seed, std::hash<KLS_AssetId>{}(key.m_ResourceSetAsset));
        combineHash(seed, std::hash<KLS_AssetId>{}(key.m_InstancedPipelineAsset));
        combineHash(seed, std::hash<std::uint32_t>{}(key.m_SubMesh));
        combineHash(seed, std::hash<std::uint32_t>{}(key.m_LOD));
        return seed;
    }

    bool KLS_MeshDrawGroupingSystem::prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output,
        std::string& error)
    {
        error.clear();
        const auto visible = output.get<KLS_VisibleMeshFrameItem>();
        const auto assignments = output.get<KLS_MeshPipelineAssignment>();

        m_Assignments.clear();
        m_GroupIndices.clear();
        m_GroupOrder.clear();
        m_ActiveGroupCount = 0;
        m_HasEntityAssignments = false;
        m_Assignments.reserve(assignments.size());
        m_GroupIndices.reserve(visible.size());
        m_GroupOrder.reserve(visible.size());
        for (const auto& assignment : assignments)
        {
            if (!assignment.m_PipelineAsset.isValid()) continue;
            // Entity-targeted assignments carry no mesh in the key; mesh-targeted ones carry no entity.
            AssignmentKey key;
            if (assignment.m_Entity.isValid())
            {
                key.m_Entity = assignment.m_Entity;
                m_HasEntityAssignments = true;
            }
            else key.m_Mesh = assignment.m_MeshAsset;
            key.m_Material = assignment.m_MaterialAsset;
            key.m_SubMesh = assignment.m_SubMeshIndex;
            m_Assignments.emplace(key, &assignment);
        }

        const auto findAssignment = [this](const KLS_Entity& entity, KLS_AssetId mesh, KLS_AssetId material,
            std::uint32_t subMesh) -> const KLS_MeshPipelineAssignment*
        {
            if (m_HasEntityAssignments)
            {
                const AssignmentKey entityProbes[] = {
                    { entity, {}, material, subMesh }, { entity, {}, material, KLS_MESH_ALL_SUBMESHES } };
                for (const AssignmentKey& probe : entityProbes)
                {
                    const auto found = m_Assignments.find(probe);
                    if (found != m_Assignments.end()) return found->second;
                }
            }
            const AssignmentKey meshProbes[] = {
                { {}, mesh, material, subMesh }, { {}, mesh, material, KLS_MESH_ALL_SUBMESHES } };
            for (const AssignmentKey& probe : meshProbes)
            {
                const auto found = m_Assignments.find(probe);
                if (found != m_Assignments.end()) return found->second;
            }
            return nullptr;
        };

        for (std::size_t index = 0; index < visible.size(); ++index)
        {
            const KLS_MeshGPUFrameItem& candidate = *visible[index].m_Item;
            const auto& source = candidate.m_Source;
            const KLS_MeshPipelineAssignment* assignment =
                findAssignment(source.m_Entity, source.m_MeshAsset, source.m_MaterialAsset, source.m_SubMeshIndex);
            DrawStateKey key;
            key.m_MeshAsset = source.m_MeshAsset;
            key.m_MaterialAsset = source.m_MaterialAsset;
            key.m_PipelineAsset = assignment != nullptr ? assignment->m_PipelineAsset : KLS_AssetId{};
            key.m_ResourceSetAsset = assignment != nullptr ? assignment->m_ResourceSetAsset : KLS_AssetId{};
            key.m_InstancedPipelineAsset = assignment != nullptr ? assignment->m_InstancedPipelineAsset : KLS_AssetId{};
            key.m_SubMesh = source.m_SubMeshIndex;
            key.m_LOD = source.m_LOD;

            const std::size_t bucketIndex = m_ActiveGroupCount;
            const auto [bucket, inserted] = m_GroupIndices.try_emplace(key, bucketIndex);
            if (inserted)
            {
                ++m_ActiveGroupCount;
                if (bucketIndex == m_GroupBuckets.size()) m_GroupBuckets.emplace_back();
                GroupBucket& created = m_GroupBuckets[bucketIndex];
                created.m_Key = key;
                created.m_GpuMeshAsset = candidate.m_GpuMeshAsset;
                created.m_InstancedPipelineAsset = key.m_InstancedPipelineAsset;
                created.m_PipelineHash = std::hash<KLS_AssetId>{}(key.m_PipelineAsset);
                created.m_ResourceSetHash = std::hash<KLS_AssetId>{}(key.m_ResourceSetAsset);
                created.m_InstancedPipelineHash = std::hash<KLS_AssetId>{}(key.m_InstancedPipelineAsset);
                created.m_MeshHash = std::hash<KLS_AssetId>{}(key.m_MeshAsset);
                created.m_MaterialHash = std::hash<KLS_AssetId>{}(key.m_MaterialAsset);
                created.m_VisibleItemIndices.clear();
                m_GroupOrder.push_back(bucketIndex);
            }
            m_GroupBuckets[bucket->second].m_VisibleItemIndices.push_back(index);
        }

        // Bucket by exact state in linear time, then sort only the usually small set of unique draw groups.
        // This preserves opaque state ordering without sorting every visible mesh instance each frame.
        std::sort(m_GroupOrder.begin(), m_GroupOrder.end(), [this](std::size_t leftIndex, std::size_t rightIndex)
        {
            const GroupBucket& left = m_GroupBuckets[leftIndex];
            const GroupBucket& right = m_GroupBuckets[rightIndex];
            if (left.m_PipelineHash != right.m_PipelineHash) return left.m_PipelineHash < right.m_PipelineHash;
            if (left.m_ResourceSetHash != right.m_ResourceSetHash) return left.m_ResourceSetHash < right.m_ResourceSetHash;
            if (left.m_InstancedPipelineHash != right.m_InstancedPipelineHash)
                return left.m_InstancedPipelineHash < right.m_InstancedPipelineHash;
            if (left.m_MeshHash != right.m_MeshHash) return left.m_MeshHash < right.m_MeshHash;
            if (left.m_MaterialHash != right.m_MaterialHash) return left.m_MaterialHash < right.m_MaterialHash;
            if (left.m_Key.m_SubMesh != right.m_Key.m_SubMesh) return left.m_Key.m_SubMesh < right.m_Key.m_SubMesh;
            if (left.m_Key.m_LOD != right.m_Key.m_LOD) return left.m_Key.m_LOD < right.m_Key.m_LOD;
            return leftIndex < rightIndex;
        });

        std::size_t instancedGroups = 0;
        for (const std::size_t bucketIndex : m_GroupOrder)
        {
            const GroupBucket& bucket = m_GroupBuckets[bucketIndex];
            KLS_MeshDrawGroup group;
            group.m_MeshAsset = bucket.m_Key.m_MeshAsset;
            group.m_MaterialAsset = bucket.m_Key.m_MaterialAsset;
            group.m_GpuMeshAsset = bucket.m_GpuMeshAsset;
            group.m_PipelineAsset = bucket.m_Key.m_PipelineAsset;
            group.m_ResourceSetAsset = bucket.m_Key.m_ResourceSetAsset;
            group.m_InstancedPipelineAsset = bucket.m_InstancedPipelineAsset;
            group.m_SubMeshIndex = bucket.m_Key.m_SubMesh;
            group.m_LOD = bucket.m_Key.m_LOD;
            group.m_Items.reserve(bucket.m_VisibleItemIndices.size());
            for (const std::size_t itemIndex : bucket.m_VisibleItemIndices)
                group.m_Items.emplace_back(*visible[itemIndex].m_Item);
            if (group.m_InstancedPipelineAsset.isValid() && group.m_Items.size() >= k_MinInstancedItems)
            {
                group.m_Instanced = true;
                ++instancedGroups;
            }
            output.emplace<KLS_MeshDrawGroup>(std::move(group));
        }

        const std::size_t groupCount = m_GroupOrder.size();
        auto& previous = m_LastCounts[frame.m_View.m_ViewId];
        if (!previous.m_Reported || groupCount != previous.m_Groups || visible.size() != previous.m_Items ||
            assignments.size() != previous.m_Assignments)
        {
           // KLS_INFO("Mesh draw grouping view {} resolved {} assignments into {} state-sorted groups ({} instanced) for {} visible meshes",
              //  frame.m_View.m_ViewId, assignments.size(), groupCount, instancedGroups, visible.size());
            previous = { groupCount, visible.size(), assignments.size(), true };
        }
        return true;
    }
}
