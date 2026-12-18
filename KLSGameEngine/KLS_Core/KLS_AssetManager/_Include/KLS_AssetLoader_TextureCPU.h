#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader.h>

namespace KLS
{
	namespace core
	{
		// Asset loader for CPU textures. The asset manager calls this on a job worker thread.
		class KLS_AssetLoader_TextureCPU final : public KLS_AssetLoader
		{
		public:

			// Returns the asset type this loader handles.
			KLS_ASSET_TYPE getAssetType() const noexcept override;

			// Returns true if the loader can handle the file at the given path. The asset manager calls this without holding its own lock.
			bool supports(const std::filesystem::path& path) const override;

			// Creates a new asset of the loader's type with the given UUID. The asset manager calls this without holding its own lock.
			std::unique_ptr<KLS_Asset> createAsset(const KLS_UUID& uuid) const override;

			// Creates the fully loaded placeholder the asset manager returns while a requested asset of this type is not ready. Return null if the type has no placeholder.
			std::unique_ptr<KLS_Asset> createDefaultAsset() const override;

			// Loads the asset from the file at the given path. The asset manager calls this on a job worker thread; on failure, leave any previously loaded asset data intact.
			bool load(const std::filesystem::path& path, KLS_Asset& asset) const override;
		};
	}
}
