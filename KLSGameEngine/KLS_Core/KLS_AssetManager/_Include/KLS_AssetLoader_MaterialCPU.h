#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_CPU.h>
#include <string>

namespace KLS::core
{
    class KLS_AssetLoader_MaterialCPU final : public KLS_AssetLoader
    {
    public:
        KLS_ASSET_TYPE getAssetType() const noexcept override;
        bool supports(const std::filesystem::path& path) const override;
        std::unique_ptr<KLS_Asset> createAsset(const KLS_UUID& uuid) const override;
        std::unique_ptr<KLS_Asset> createDefaultAsset() const override;
        bool load(const std::filesystem::path& path, KLS_Asset& asset) const override;
        bool save(const std::filesystem::path& path, const KLS_Material_CPU& material, std::string& error) const;
    };
}
