#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>

#include <cstdint>
#include <unordered_map>

namespace KLS::core
{
    // Reads CPU mesh snapshots and publishes conservative bounds for scene-wide candidates.
    // This stage does not request derived GPU assets; per-view visibility runs before that work.
    class KLS_MeshBoundsResolveSystem final : public KLS_RenderPreparationSystem
    {
    public:
        explicit KLS_MeshBoundsResolveSystem(KLS_AssetManager& assets) noexcept
            : KLS_RenderPreparationSystem(nullptr), m_Assets(assets) {}

        const char* getName() const noexcept override { return "KLS Mesh Bounds Resolve System"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_MeshRenderItem>();
            contract.produces<KLS_MeshCullCandidate>();
        }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output, std::string& error) override;

    private:
        struct BoundsCacheEntry
        {
            std::uint64_t m_Revision = 0;
            std::uint64_t m_LastUsedFrame = 0;
            KLS_Bounds3 m_Bounds;
        };
        KLS_AssetManager& m_Assets;
        std::unordered_map<KLS_AssetId, BoundsCacheEntry> m_BoundsCache;
    };
}
