#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>

#include <cstddef>
#include <unordered_map>

namespace KLS::core
{
    struct KLS_MeshMaterialFrameItem final
    {
        KLS_Entity m_Entity;
        KLS_AssetId m_MaterialAsset;

        KLS_MeshMaterialFrameItem(KLS_Entity entity, KLS_AssetId materialAsset)
            : m_Entity(entity), m_MaterialAsset(materialAsset) {}
    };

    // Resolves persistent CPU material references after visibility selection. Snapshots remain
    // immutable even if an asynchronous material reload publishes a later revision.
    class KLS_MaterialAssetResolveSystem final : public KLS_RenderPreparationSystem
    {
    public:
        explicit KLS_MaterialAssetResolveSystem(KLS_AssetManager& assets) noexcept : KLS_RenderPreparationSystem(nullptr),m_Assets(assets) {}
        const char* getName() const noexcept override { return "KLS Material Asset Resolve System"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_VisibleMeshFrameItem>();
            contract.produces<KLS_MeshMaterialFrameItem>();
        }
        bool prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output, std::string& error) override;

    private:
        struct ViewCounts
        {
            std::size_t m_Candidates = 0;
            std::size_t m_ResolvedPackets = 0;
            std::size_t m_UniqueMaterials = 0;
            std::size_t m_ResolvedUniqueMaterials = 0;
            bool m_Reported = false;
        };
        KLS_AssetManager& m_Assets;
        std::unordered_map<KLS_ViewId, ViewCounts> m_LastCounts;
    };
}
