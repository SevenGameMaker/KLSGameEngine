#pragma once

#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>

#include <cstdint>
#include <memory>
#include <span>

namespace KLS
{
namespace core
{
	// Turns source assets into a derived asset (for example a CPU texture into a GPU texture).
	// One builder is registered per derived asset type. Builders run on the thread that calls
	// KLS_DerivedAssetManager::update(), which is the main/render thread, so they may touch GPU resources.
	enum class KLS_ASSET_BUILD_RESULT : std::uint8_t { FAILED, COMPLETE, PENDING };

	class KLS_AssetBuilder
	{
	public:
		virtual ~KLS_AssetBuilder() = default;

		virtual KLS_ASSET_TYPE getDerivedType() const noexcept = 0;

		// False while the builder cannot create its default yet (for example the GPU device does not exist yet).
		virtual bool canCreateDefault() { return true; }

		// False while the backend cannot build derived resources; pending work remains queued.
		virtual bool canBuild() { return true; }

		// Creates the ready placeholder
		// Called lazily on the main/render thread. Return null if the type has no placeholder.
		virtual std::unique_ptr<KLS_Asset> createDefault(const KLS_UUID& uuid) { (void)uuid; return nullptr; }

		// Builds a replacement from the sources. 'derived' is a private staging candidate (null until the
		// builder creates one); it is never the last published object. A PENDING result may retain this
		// candidate for a later call. On failure the manager discards it and keeps the last good asset
		// published. On success the manager atomically publishes it; callers already holding the previous
		// object keep it alive until their references are released.
		virtual bool build(const KLS_UUID& derivedUuid, std::span<const KLS_Asset* const> sources,
			std::shared_ptr<KLS_Asset>& derived) = 0;

		// Async-capable builders return PENDING while worker-side CPU work is underway.
		// The derived manager will poll again on a later update without blocking the render thread.
		virtual KLS_ASSET_BUILD_RESULT buildResult(const KLS_UUID& derivedUuid,
			std::span<const KLS_Asset* const> sources, std::shared_ptr<KLS_Asset>& derived)
		{
			return build(derivedUuid, sources, derived) ? KLS_ASSET_BUILD_RESULT::COMPLETE : KLS_ASSET_BUILD_RESULT::FAILED;
		}
	};
}
}
