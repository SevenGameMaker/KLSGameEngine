#pragma once

#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>

#include <filesystem>
#include <memory>

namespace KLS
{
	namespace core
	{
		class KLS_AssetLoader
		{
		public:
			virtual ~KLS_AssetLoader() = default;

			virtual KLS_ASSET_TYPE getAssetType() const noexcept = 0;

			// Keep this as a cheap, side-effect-free format check; the first match is selected.
			// The asset manager calls it without holding its own lock.
			virtual bool supports(const std::filesystem::path& path) const = 0;

			virtual std::unique_ptr<KLS_Asset> createAsset(const KLS_UUID& uuid) const = 0;

			// Creates the fully loaded placeholder the asset manager returns while a requested asset of this
			// type is not ready. Return null if the type has no placeholder.
			virtual std::unique_ptr<KLS_Asset> createDefaultAsset() const { return nullptr; }

			// Runs on a job worker and must not throw; report failure with false and leave any
			// previously loaded asset data intact.
			virtual bool load(const std::filesystem::path& path, KLS_Asset& asset) const = 0;
		};
	}
}
