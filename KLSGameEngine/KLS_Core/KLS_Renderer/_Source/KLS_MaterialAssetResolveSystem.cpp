#include <KLS_Core/KLS_Renderer/_Include/KLS_MaterialAssetResolveSystem.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <unordered_map>

namespace KLS::core
{
    bool KLS_MaterialAssetResolveSystem::prepareRender(const KLS_RenderFrameContext& frame,
        KLS_RenderData& output, std::string& error)
    {
        error.clear();
        const auto candidates = output.get<KLS_VisibleMeshFrameItem>();
        // A null snapshot marks a material that was attempted but is not ready, so it is not retried within the view.
        std::unordered_map<KLS_AssetId, bool> attempted;
        attempted.reserve(64);
        std::size_t resolvedUnique = 0;
        for (const auto& candidate : candidates)
        {
            const auto materialId = candidate.m_Item->m_Source.m_MaterialAsset;
            if (!materialId.isValid()) continue;
            if (!attempted.try_emplace(materialId).second) continue;

            auto asset = m_Assets.findAssetById(materialId);
            if (asset == nullptr)
            {
                const KLS_UUID requestedMaterial = m_Assets.getAssetById(materialId);
                if (requestedMaterial.m_UUID == 0) continue;
                asset = m_Assets.findAsset(KLS_ASSET_TYPE::KLSAT_MATERIAL, requestedMaterial);
            }
            auto material = std::dynamic_pointer_cast<KLS_Material_CPU>(asset);
            if (material == nullptr || !material->isReady()) continue;
            auto materialSnapshot = material->getSnapshot();
            if (materialSnapshot == nullptr || !materialSnapshot->m_ShaderProgram.isValid()) continue;
            // The entity is the first user only; consumers resolve materials by asset, not by entity.
            output.emplace<KLS_MeshMaterialFrameItem>(candidate.m_Item->m_Source.m_Entity, materialId);
            attempted[materialId] = true;
            ++resolvedUnique;
        }
        auto& previous = m_LastCounts[frame.m_View.m_ViewId];
        if (!previous.m_Reported || previous.m_Candidates != candidates.size() ||
            previous.m_ResolvedPackets != resolvedUnique || previous.m_UniqueMaterials != attempted.size() ||
            previous.m_ResolvedUniqueMaterials != resolvedUnique)
        {
            //KLS_INFO("Material resolution view {} retained {}/{} unique material assets for {} visible meshes",
                //frame.m_View.m_ViewId, resolvedUnique, attempted.size(), candidates.size());
            previous = { candidates.size(), resolvedUnique, attempted.size(), resolvedUnique, true };
        }
        return true;
    }
}
