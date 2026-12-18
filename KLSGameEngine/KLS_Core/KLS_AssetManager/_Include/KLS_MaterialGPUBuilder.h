#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>

namespace KLS::core
{
    class KLS_MaterialGPUBuilder final : public KLS_AssetBuilder
    {
    public:
        explicit KLS_MaterialGPUBuilder(KLS_DerivedAssetManager& assets) noexcept : m_Assets(assets) {}
        KLS_ASSET_TYPE getDerivedType() const noexcept override { return KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU; }
        std::unique_ptr<KLS_Asset> createDefault(const KLS_UUID& uuid) override;
        bool build(const KLS_UUID& derivedUuid, std::span<const KLS_Asset* const> sources,
            std::shared_ptr<KLS_Asset>& derived) override;
    private:
        KLS_DerivedAssetManager& m_Assets;
    };
}