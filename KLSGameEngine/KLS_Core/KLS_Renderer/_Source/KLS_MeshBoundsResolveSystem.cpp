#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshBoundsResolveSystem.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>

#include <algorithm>
#include <unordered_map>

namespace KLS::core
{
    namespace
    {
        KLS_Bounds3 GetMeshBounds(const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& snapshot)
        {
            KLS_Bounds3 bounds;
            if (snapshot.m_Vertices.empty()) return bounds;

            bounds.m_IsValid = true;
            const auto& first = snapshot.m_Vertices.front().m_Position;
            bounds.m_Min = { first.x, first.y, first.z };
            bounds.m_Max = bounds.m_Min;
            for (const auto& vertex : snapshot.m_Vertices)
            {
                bounds.m_Min[0] = (std::min)(bounds.m_Min[0], vertex.m_Position.x);
                bounds.m_Min[1] = (std::min)(bounds.m_Min[1], vertex.m_Position.y);
                bounds.m_Min[2] = (std::min)(bounds.m_Min[2], vertex.m_Position.z);
                bounds.m_Max[0] = (std::max)(bounds.m_Max[0], vertex.m_Position.x);
                bounds.m_Max[1] = (std::max)(bounds.m_Max[1], vertex.m_Position.y);
                bounds.m_Max[2] = (std::max)(bounds.m_Max[2], vertex.m_Position.z);
            }
            return bounds;
        }
    }

    bool KLS_MeshBoundsResolveSystem::prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output,
        std::string& error)
    {
        error.clear();
        const auto sourceItems = output.get<KLS_MeshRenderItem>();
        std::unordered_map<KLS_AssetId, KLS_Bounds3> boundsByMesh;
        boundsByMesh.reserve(sourceItems.size());

        for (const KLS_MeshRenderItem& item : sourceItems)
        {
            KLS_Bounds3 bounds;
            if (item.m_MeshAsset.isValid())
            {
                auto found = boundsByMesh.find(item.m_MeshAsset);
                if (found == boundsByMesh.end())
                {
                    auto asset = m_Assets.findAssetById(item.m_MeshAsset);
                    if (asset != nullptr && asset->getType() != KLS_ASSET_TYPE::KLSAT_MESH_CPU) asset.reset();
                    if (asset == nullptr)
                    {
                        const KLS_UUID cpuId = m_Assets.getAssetById(item.m_MeshAsset);
                        if (cpuId.m_UUID != 0) asset = m_Assets.findAsset(KLS_ASSET_TYPE::KLSAT_MESH_CPU, cpuId);
                    }

                    const auto cpuMesh = std::dynamic_pointer_cast<const KLS_Mesh_CPU>(asset);
                    if (cpuMesh != nullptr && cpuMesh->isReady())
                    {
                        const auto snapshot = cpuMesh->getSnapshot();
                        if (snapshot != nullptr)
                        {
                            auto cached = m_BoundsCache.find(item.m_MeshAsset);
                            if (cached == m_BoundsCache.end() || cached->second.m_Revision != snapshot->m_Revision)
                            {
                                BoundsCacheEntry entry;
                                entry.m_Revision = snapshot->m_Revision;
                                entry.m_Bounds = GetMeshBounds(*snapshot);
                                cached = m_BoundsCache.insert_or_assign(item.m_MeshAsset, std::move(entry)).first;
                            }
                            cached->second.m_LastUsedFrame = frame.m_FrameIndex;
                            bounds = cached->second.m_Bounds;
                        }
                    }
                    found = boundsByMesh.emplace(item.m_MeshAsset, bounds).first;
                }
                bounds = found->second;
            }
            output.emplace<KLS_MeshCullCandidate>(item, bounds);
        }
        constexpr std::uint64_t unusedFrameLimit = 180;
        for (auto cached = m_BoundsCache.begin(); cached != m_BoundsCache.end();)
        {
            if (frame.m_FrameIndex > cached->second.m_LastUsedFrame &&
                frame.m_FrameIndex - cached->second.m_LastUsedFrame > unusedFrameLimit)
                cached = m_BoundsCache.erase(cached);
            else ++cached;
        }
        return true;
    }
}
