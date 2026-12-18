#pragma once

#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace KLS
{
namespace core
{
	// Owns assets derived from other assets and keeps them current.
	//
	// Nothing is polled per asset. The asset manager reports each finished load or reload, the dependency
	// graph maps that to the derived assets built from it, and only those are rebuilt, in dependency order.
	// A frame with no changes costs one empty-queue check however many assets exist.
	//
	// Every call must come from one thread (the main/render thread).
	class KLS_DerivedAssetManager final
	{
	public:
		struct SourceRef
		{
			KLS_ASSET_TYPE m_Type = KLS_ASSET_TYPE::KLSAT_UNKNOWN;
			KLS_UUID m_UUID;
		};

		explicit KLS_DerivedAssetManager(KLS_AssetManager& assetManager);
		~KLS_DerivedAssetManager();

		KLS_DerivedAssetManager(const KLS_DerivedAssetManager&) = delete;
		KLS_DerivedAssetManager& operator=(const KLS_DerivedAssetManager&) = delete;

		bool registerBuilder(std::shared_ptr<KLS_AssetBuilder> builder);

		// Returns a handle that stays valid while the derived object behind it is rebuilt or replaced.
		// Every source must already exist (loaded by the asset manager or derived earlier), which keeps the
		// graph free of cycles. Requesting the same derived type from the same sources returns the same handle.
		// Returns a UUID of 0 on failure.
		KLS_UUID request(KLS_ASSET_TYPE derivedType, std::vector<SourceRef> sources);
		// Replaces the source list for a stable derived handle after dynamic asset references change.
		bool updateSources(KLS_ASSET_TYPE type, const KLS_UUID& uuid, std::vector<SourceRef> sources);
		// Queues a rebuild from the current sources, for example to retry after a transient build failure.
		bool requestRebuild(KLS_ASSET_TYPE type, const KLS_UUID& uuid);
		// Releases manager ownership when a cached derived handle is no longer used; outstanding shared references remain valid.
		bool release(KLS_ASSET_TYPE type, const KLS_UUID& uuid);
		// Stable for the lifetime of this derived-manager record; lets renderer packets retain identity only.
		KLS_AssetId getAssetId(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const noexcept;
		std::shared_ptr<KLS_Asset> findById(KLS_ASSET_TYPE type, KLS_AssetId id) const;

		// Returns the derived asset once it is ready. Until then (not built yet, failed, or unknown handle)
		// returns the default asset for the type, which is null only if the builder provides none.
		// The returned object stays alive for as long as the caller holds it, even if the derived asset is
		// rebuilt, replaced or invalidated by a later update().
		std::shared_ptr<KLS_Asset> get(KLS_ASSET_TYPE type, const KLS_UUID& uuid);

		// UNLOADED for an unknown handle, LOADING while waiting for sources or a first build, LOADED once built,
		// FAILED if the latest build failed or a source never loaded. After a failed rebuild the last good
		// asset is still returned by get().
		KLS_ASSET_STATUS getStatus(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const;

		// The built asset in whatever state it is in, or null. No default fallback.
		std::shared_ptr<KLS_Asset> find(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const;
		std::vector<std::string> getAssetNames(KLS_ASSET_TYPE type) const;

		// The default for the type, created on first use by the builder. Null if there is none.
		std::shared_ptr<KLS_Asset> getDefault(KLS_ASSET_TYPE type);

		// Rebuilds whatever the asset manager reported as changed since the last call.
		void update();

		// Destroys all derived assets. Call while the objects they depend on (such as the driver) are alive.
		bool cleanup();

	private:
		struct Record
		{
			KLS_ASSET_TYPE m_Type = KLS_ASSET_TYPE::KLSAT_UNKNOWN;
			KLS_AssetId m_AssetId;
			std::shared_ptr<KLS_AssetBuilder> m_Builder;
			std::vector<SourceRef> m_Sources;
			std::vector<std::uint64_t> m_BuiltRevisions;
			std::shared_ptr<KLS_Asset> m_Asset;
			// Build output is staged separately so a failed or pending replacement cannot mutate
			// the last published asset held by render packets and callers.
			std::shared_ptr<KLS_Asset> m_PendingAsset;
			std::uint64_t m_Order = 0;
			bool m_Invalidate = false;
			bool m_BuildPending = false;
			KLS_ASSET_STATUS m_Status = KLS_ASSET_STATUS::KLSAS_LOADING;
		};

		const KLS_Asset* resolveSource(const SourceRef& source, std::shared_ptr<KLS_Asset>& keepAlive) const;
		void markDirty(const KLS_UUID& derivedUuid);
		void markDependentsDirty(const KLS_UUID& sourceUuid);
		bool rebuild(const KLS_UUID& derivedUuid, Record& record);

		KLS_AssetManager& m_AssetManager;
		std::unordered_map<KLS_ASSET_TYPE, std::shared_ptr<KLS_AssetBuilder>> m_Builders;
		std::unordered_map<KLS_ASSET_TYPE, std::shared_ptr<KLS_Asset>> m_Defaults;
		std::unordered_map<KLS_UUID, Record> m_Records;
		std::unordered_map<KLS_AssetId, KLS_UUID> m_AssetIds;
		// source UUID -> derived UUIDs built from it
		std::unordered_map<KLS_UUID, std::vector<KLS_UUID>> m_Dependents;
		// Keyed by creation order: a source always exists before what is built from it, so ascending order
		// is a valid dependency order and a record marked dirty twice is rebuilt once.
		std::map<std::uint64_t, KLS_UUID> m_Dirty;
		std::vector<KLS_AssetEvent> m_Events;
		std::uint64_t m_NextOrder = 1;
	};
}
}


