#pragma once

#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <future>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace KLS
{
	namespace core
	{
		class KLS_Script_CPU;
		class KLS_Texture_CPU;
		class KLS_Mesh_CPU;
		class KLS_Shader_CPU;
		class KLS_Material_CPU;

		// Raised once an asset finishes a successful load or reload and its new content is visible.
		struct KLS_AssetEvent
		{
			KLS_ASSET_TYPE m_Type = KLS_ASSET_TYPE::KLSAT_UNKNOWN;
			KLS_UUID m_UUID;
			std::uint64_t m_Revision = 0;
			// True when the asset was unloaded since the last drain, even if it has been loaded again since. Anything built from the old content must be discarded.
			bool m_Removed = false;
		};

		// Read-only catalog/runtime state for an authored AssetId. Querying this never starts a load.
		struct KLS_AssetDiagnostic
		{
			KLS_AssetId m_AssetId;
			KLS_ASSET_TYPE m_Type = KLS_ASSET_TYPE::KLSAT_UNKNOWN;
			KLS_ASSET_STATUS m_Status = KLS_ASSET_STATUS::KLSAS_UNLOADED;
			std::string m_DisplayName;
			std::uint64_t m_Revision = 0;
			bool m_Known = false;
			bool m_Present = false;
			bool m_Persistent = false;
		};

		struct KLS_WatchedDirectory
		{
			std::filesystem::path m_Path;
			bool m_Recursive = true;
		};

		struct KLS_PendingChange
		{
			std::filesystem::path m_Path;
			std::chrono::steady_clock::time_point m_LastEvent;
			bool m_Deleted = false;
		};

		struct KLS_LoadRequest
		{
			KLS_UUID m_AssetUUID;
			KLS_ASSET_TYPE m_Type = KLS_ASSET_TYPE::KLSAT_UNKNOWN;
			std::shared_ptr<KLS_AssetLoader> m_Loader;
			bool m_HadLoadedAsset = false;
			std::promise<void> m_Promise;
			std::shared_future<void> m_Future;
		};

		struct KLS_AssetPath
		{
			KLS_ASSET_TYPE m_Type;
			KLS_UUID m_UUID;
			KLS_AssetId m_AssetId;
			bool m_IsPersistent = false;
			bool m_IsPresent = true;
			std::string m_DisplayName;
		};

		class KLS_AssetManager final
		{
		public:
			// Shared ownership keeps an asset alive for as long as a caller holds it, even if it is unloaded.
			using AssetHandle = std::shared_ptr<KLS_Asset>;
			using AssetBucket = std::unordered_map<KLS_UUID, AssetHandle>;

			bool IsDirty() const { return m_IsDirty.load(std::memory_order_acquire); }
			void SetDirty(bool dirty) { m_IsDirty.store(dirty, std::memory_order_release); }

			explicit KLS_AssetManager(KLS_JobSystem& jobSystem);
			~KLS_AssetManager();

			KLS_AssetManager(const KLS_AssetManager&) = delete;
			KLS_AssetManager& operator=(const KLS_AssetManager&) = delete;

			// Stops watching, waits for loads in flight and releases every asset. Serialize against other manager calls; must not be called from a job worker.
			bool cleanup();

			/* WATCH DIRECTORIES */
			// Watcher callbacks only enqueue changes. Call update() on the application thread to apply reloads/unloads.
			bool watchDirectory(const std::filesystem::path& directory, bool recursive = true);
			// All or nothing: if any directory fails, the ones this call already started watching are released again.
			bool watchDirectories(const std::vector<KLS_WatchedDirectory>& directories);
			std::vector<KLS_WatchedDirectory> getWatchedDirectories() const;
			void stopWatching();
			// Applies queued file changes (reloads and unloads). Application-thread only; call once per frame.
			void update();

			/* LOADERS*/
			// Matching loaders are selected in registration order for the requested type. Registering a loader also stores the default asset it creates, unless the type already has one.
			bool registerLoader(std::shared_ptr<KLS_AssetLoader> loader);
			// Requests the asset at 'path' (starting an asynchronous load if needed) and returns its UUID.
			// A path keeps its UUID for the life of the manager, also across unload and reload.
			// Returns UUID 0 and logs a diagnostic if the type/path is unsupported or the manager is stopped.
			KLS_UUID getAsset(KLS_ASSET_TYPE type, const std::filesystem::path& path);

			/* ASSET ACCESS */
			// Request, catalog, default and handle lookup methods below synchronize manager-owned state internally.
			// The thread safety of the returned asset's contents follows that concrete asset type's contract.
			// Returns the asset when it is ready. Otherwise (still loading, failed, unloaded or unknown UUID)
			// returns the default asset for the type, which is null only if the type has none.
			AssetHandle getAsset(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const;

			// Returns the asset in whatever state it is in, or null if it does not exist. No default fallback.
			AssetHandle findAsset(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const;
			// Persistent IDs resolve authored source assets without exposing their current runtime UUID.
			AssetHandle findAssetById(KLS_AssetId id) const;
			// Reports catalog presence and current load state without loading or returning a default asset.
			KLS_AssetDiagnostic getAssetDiagnostic(KLS_AssetId id) const;
			// Snapshot catalog entries of one type, including unloaded/missing sources, without starting loads.
			std::vector<KLS_AssetDiagnostic> getAssetCatalog(KLS_ASSET_TYPE type) const;
            // Starts an asynchronous load for a known persistent ID and returns its runtime UUID.
            KLS_UUID getAssetById(KLS_AssetId id);
			KLS_AssetId getPersistentAssetId(KLS_ASSET_TYPE type, const std::filesystem::path& path);
			// Registers a ready, CPU/runtime asset that has no source file or loader. Its AssetId is session-only.
			KLS_AssetId registerRuntimeAsset(AssetHandle asset);
			bool unregisterRuntimeAsset(KLS_AssetId id);

			// Typed accessors for authored/source CPU assets. Like getAsset(), these return the type's default
			// when the requested asset is missing or not ready. AssetId overloads start a load for persistent assets.
			// Use findAsset()/findAssetById() when absence must be distinguished from a default fallback.
			std::shared_ptr<KLS_Script_CPU> getScript(const KLS_UUID& uuid) const;
			std::shared_ptr<KLS_Script_CPU> getScript(KLS_AssetId id);
			std::shared_ptr<KLS_Texture_CPU> getTexture(const KLS_UUID& uuid) const;
			std::shared_ptr<KLS_Texture_CPU> getTexture(KLS_AssetId id);
			std::shared_ptr<KLS_Mesh_CPU> getMesh(const KLS_UUID& uuid) const;
			std::shared_ptr<KLS_Mesh_CPU> getMesh(KLS_AssetId id);
			std::shared_ptr<KLS_Shader_CPU> getShader(const KLS_UUID& uuid) const;
			std::shared_ptr<KLS_Shader_CPU> getShader(KLS_AssetId id);
			std::shared_ptr<KLS_Material_CPU> getMaterial(const KLS_UUID& uuid) const;
			std::shared_ptr<KLS_Material_CPU> getMaterial(KLS_AssetId id);

			// Returns the asset in whatever state it is in, or null if it does not exist. No default fallback.
			std::vector<std::string> getAssetNames(KLS_ASSET_TYPE type) const;

			// Fails (returns false) while a load of this type is in flight. Raises removal events for what it unloads.
			bool unloadAllAssets(KLS_ASSET_TYPE type);

			// Returns a nonzero UUID that no asset or reserved path uses, and reserves it. Thread-safe.
			// Every asset id in the engine, source or derived, comes from here so ids never collide.
			KLS_UUID allocateUuid();

			/* DEFAULT ASSETS */
			// Stores 'asset' as the default for its type, replacing any previous one. The asset must be ready.
			bool registerDefaultAsset(std::shared_ptr<KLS_Asset> asset);
			AssetHandle getDefaultAsset(KLS_ASSET_TYPE type) const;

			// Moves the events raised since the last call into 'events'. Repeated publishes of the same asset are coalesced to the latest one. Intended for a single consumer (the derived asset manager).
			void drainPublishedAssets(std::vector<KLS_AssetEvent>& events);

		private:
			// Owns the file watcher so its headers stay out of this file.
			struct WatcherImpl;
			struct AssetIdentity { KLS_AssetId m_Id; bool m_IsPersistent = false; };
			struct RuntimeAssetLocation { KLS_ASSET_TYPE m_Type; KLS_UUID m_UUID; };

			KLS_UUID loadAssetAsync(KLS_ASSET_TYPE type, const std::filesystem::path& path);
			bool unloadAsset(const std::filesystem::path& path);
			// Calls the loaders' supports() without holding the manager lock.
			std::shared_ptr<KLS_AssetLoader> findLoader(KLS_ASSET_TYPE type, const std::filesystem::path& path) const;

			static std::wstring makePathKey(const std::filesystem::path& path);
			AssetIdentity loadOrCreateAssetIdentity(const std::filesystem::path& path);
			void migrateAssetIdentitySidecar(const std::filesystem::path& oldPath, const std::filesystem::path& newPath);
			KLS_ASSET_TYPE detectAssetType(const std::filesystem::path& path) const;
			AssetHandle findAssetLocked(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const;

			// True if the UUID belongs to a loaded asset or is reserved for a known path.
			bool isUuidInUseLocked(const KLS_UUID& uuid) const;
			bool indexAssetPath(KLS_ASSET_TYPE type, const std::filesystem::path& path);

			void handleFileEvent(std::int64_t watchId, const std::string& directory, const std::string& filename, bool deleted, const std::string& movedFrom);
			void queueFileChange(const std::filesystem::path& path, bool deleted);
			void completeLoad(const std::wstring& key, const std::filesystem::path& path, const std::shared_ptr<KLS_LoadRequest>& request, bool succeeded);

			KLS_JobSystem& m_JobSystem;
			mutable std::mutex m_Mutex;
			mutable std::shared_mutex m_AssetsMutex;
			std::mutex m_WatcherLifecycleMutex;
			std::mutex m_IdentityFileMutex;
			std::unordered_map<KLS_ASSET_TYPE, AssetBucket> m_Assets;
			std::unordered_map<KLS_ASSET_TYPE, AssetHandle> m_DefaultAssets;
			std::unordered_map<KLS_ASSET_TYPE, std::vector<std::shared_ptr<KLS_AssetLoader>>> m_Loaders;
			std::unordered_map<std::wstring, KLS_AssetPath> m_AssetPaths;
			std::unordered_map<KLS_AssetId, std::wstring> m_AssetIdPaths;
			std::unordered_map<KLS_AssetId, RuntimeAssetLocation> m_RuntimeAssetIds;
			std::unordered_map<std::wstring, AssetIdentity> m_IdentityCache;
			std::unordered_set<KLS_UUID> m_PathUuids;
			std::unordered_map<std::wstring, std::shared_ptr<KLS_LoadRequest>> m_InFlight;
			std::unordered_map<std::wstring, KLS_PendingChange> m_PendingChanges;
			std::unordered_map<std::wstring, std::unordered_set<std::wstring>> m_AssetReloadDependencies;
			std::unordered_map<std::wstring, std::unordered_set<std::wstring>> m_ReloadDependents;
			std::unordered_map<KLS_UUID, KLS_AssetEvent> m_PublishedAssets;
			std::unordered_map<std::wstring, KLS_WatchedDirectory> m_WatchedDirectories;
			std::unordered_map<std::int64_t, std::wstring> m_WatchPaths;
			std::unique_ptr<WatcherImpl> m_Watcher;
			bool m_IsWatching = false;
			bool m_IsStopping = false;
			bool m_IsCleanedUp = false;
			std::atomic<bool> m_IsDirty{ true };
		};
	}
}
