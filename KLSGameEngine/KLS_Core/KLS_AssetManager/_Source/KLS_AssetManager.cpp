#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_TextureCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_MeshCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_ShaderCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_MaterialCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Script_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_CPU.h>

#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Utils.h>
#include <efsw/efsw.hpp>

#include <algorithm>
#include <fstream>
#include <cwctype>
#include <stdexcept>
#include <system_error>

namespace
{
	template<typename TAsset>
	std::shared_ptr<TAsset> GetTypedAssetOrDefault(
		const KLS::core::KLS_AssetManager& manager,
		KLS::core::KLS_ASSET_TYPE type,
		const KLS::core::KLS_UUID& uuid)
	{
		auto asset = std::dynamic_pointer_cast<TAsset>(manager.getAsset(type, uuid));
		if (asset != nullptr) return asset;
		return std::dynamic_pointer_cast<TAsset>(manager.getDefaultAsset(type));
	}

	template<typename TAsset>
	std::shared_ptr<TAsset> GetTypedAssetById(
		KLS::core::KLS_AssetManager& manager,
		KLS::core::KLS_ASSET_TYPE type,
		KLS::core::KLS_AssetId id)
	{
		auto defaultAsset = std::dynamic_pointer_cast<TAsset>(manager.getDefaultAsset(type));
		if (!id.isValid()) return defaultAsset;

		// Check the catalog type before resolving by ID, since resolution may schedule a load.
		const auto diagnostic = manager.getAssetDiagnostic(id);
		if (!diagnostic.m_Known || diagnostic.m_Type != type) return defaultAsset;

		const KLS::core::KLS_UUID uuid = manager.getAssetById(id);
		return uuid.m_UUID != 0 ? GetTypedAssetOrDefault<TAsset>(manager, type, uuid) : defaultAsset;
	}
}

namespace KLS
{
	namespace core
	{
		// Owns the efsw watcher and forwards its callbacks, so efsw stays out of the public header.
		struct KLS_AssetManager::WatcherImpl final : public efsw::FileWatchListener
		{
			explicit WatcherImpl(KLS_AssetManager& owner) : m_Owner(owner) {}

			void handleFileAction(efsw::WatchID watchId, const std::string& directory, const std::string& filename,
				efsw::Action action, std::string oldFilename) override
			{
				m_Owner.handleFileEvent(watchId, directory, filename, action == efsw::Actions::Delete,
					action == efsw::Actions::Moved ? oldFilename : std::string());
			}

			KLS_AssetManager& m_Owner;
			efsw::FileWatcher m_FileWatcher;
		};

		KLS_AssetManager::KLS_AssetManager(KLS_JobSystem& jobSystem) : m_JobSystem(jobSystem)
		{
			registerLoader(std::make_shared<KLS_AssetLoader_TextureCPU>());
			registerLoader(std::make_shared<KLS_AssetLoader_MeshCPU>());
			registerLoader(std::make_shared<KLS_AssetLoader_ShaderCPU>());
            registerLoader(std::make_shared<KLS_AssetLoader_MaterialCPU>());

			// Runtime scripts have no file loader, but typed lookups still need the same
			// ready fallback semantics as file-backed CPU assets.
			auto defaultScript = std::make_shared<KLS_Script_CPU>(KLS_UUID(0));
			if (defaultScript->createDefaultData())
			{
				defaultScript->setName("Default Script");
				defaultScript->setExecuteFunction([](KLS::core::KLS_ECSWorld*, KLS::core::KLS_Entity, float)
				{
					return KLS::core::KLS_SCRIPT_RESULT::KLSR_SUCCESS;
				});
				if (!registerDefaultAsset(std::move(defaultScript)))
					KLS_ERROR("Failed to register the default runtime script asset");
			}
			else
			{
				KLS_ERROR("Failed to create default runtime script data");
			}
		}

		KLS_AssetManager::~KLS_AssetManager()
		{
			cleanup();
		}

		std::wstring KLS_AssetManager::makePathKey(const std::filesystem::path& path)
		{
			std::error_code m_Error;
			auto m_NormalizedPath = std::filesystem::absolute(path, m_Error);
			if (m_Error) { KLS_WARN("Failed to make asset path absolute '{}': {}; using its normalized relative path", path.string(), m_Error.message()); m_NormalizedPath = path; }

			std::wstring m_Key = m_NormalizedPath.lexically_normal().wstring();
#ifdef _WIN32
			// Windows paths are case-insensitive; on other systems names that differ by case are different files.
			std::transform(m_Key.begin(), m_Key.end(), m_Key.begin(), [](wchar_t m_Character) { return static_cast<wchar_t>(std::towlower(m_Character)); });
#endif
			return m_Key;
		}

		KLS_AssetManager::AssetIdentity KLS_AssetManager::loadOrCreateAssetIdentity(const std::filesystem::path& path)
		{
			const std::wstring key = makePathKey(path);
			std::lock_guard<std::mutex> identityLock(m_IdentityFileMutex);
			const auto cached = m_IdentityCache.find(key);
			if (cached != m_IdentityCache.end()) { return cached->second; }

			std::filesystem::path sidecar = path;
			sidecar += L".klsmeta";
			const auto readSidecar = [&sidecar]() -> AssetIdentity
			{
				auto invalidSidecar = [&sidecar]()
				{
					KLS_WARN("Ignoring unreadable or invalid asset identity sidecar '{}'; using a session-only ID", sidecar.string());
					return AssetIdentity{ KLS_AssetId::generate(), false };
				};
				std::ifstream input(sidecar, std::ios::binary);
				if (!input) { return invalidSidecar(); }
				std::string version;
				std::string encodedId;
				std::string extra;
				if (!std::getline(input, version) || version != "KLS_ASSET_META 1" ||
					!std::getline(input, encodedId) || std::getline(input, extra))
				{
					return invalidSidecar();
				}
				KLS_AssetId id;
				if (!KLS_AssetId::parse(encodedId, id))
				{
					return invalidSidecar();
				}
				return AssetIdentity{ id, true };
			};

			std::error_code error;
			const bool hasSidecar = std::filesystem::exists(sidecar, error);
			if (error) { KLS_WARN("Unable to inspect asset identity sidecar '{}': {}", sidecar.string(), error.message()); }
			if (hasSidecar)
			{
				AssetIdentity identity = readSidecar();
				m_IdentityCache.emplace(key, identity);
				return identity;
			}

			AssetIdentity identity{ KLS_AssetId::generate(), false };
			const std::string encodedId = identity.m_Id.toString();
			std::filesystem::path temporary = sidecar;
			temporary += L".tmp." + std::wstring(encodedId.begin(), encodedId.end());
			{
				std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
				if (output)
				{
					output << "KLS_ASSET_META 1\n" << encodedId << '\n';
					output.flush();
					if (output.good())
					{
						output.close();
						error.clear();
						std::filesystem::rename(temporary, sidecar, error);
						if (!error) { identity.m_IsPersistent = true; }
					}
				}
			}
			if (!identity.m_IsPersistent)
			{
				std::error_code removeError;
				std::filesystem::remove(temporary, removeError);
				// Another process may have created the metadata between the initial check and rename.
				error.clear();
				if (std::filesystem::exists(sidecar, error) && !error)
				{
					identity = readSidecar();
				}
				else
				{
					KLS_WARN("Could not persist asset identity for '{}'; this asset ID is valid only for this manager session", path.string());
				}
			}
			m_IdentityCache.emplace(key, identity);
			return identity;
		}

		void KLS_AssetManager::migrateAssetIdentitySidecar(const std::filesystem::path& oldPath,
			const std::filesystem::path& newPath)
		{
			std::lock_guard<std::mutex> identityLock(m_IdentityFileMutex);
			std::filesystem::path oldSidecar = oldPath;
			oldSidecar += L".klsmeta";
			std::filesystem::path newSidecar = newPath;
			newSidecar += L".klsmeta";
			std::error_code error;
			if (!std::filesystem::exists(oldSidecar, error) || error) { return; }
			if (std::filesystem::exists(newSidecar, error) || error)
			{
				KLS_ERROR("Cannot migrate asset identity from '{}' to '{}': destination sidecar already exists", oldPath.string(), newPath.string());
				return;
			}
			std::filesystem::rename(oldSidecar, newSidecar, error);
			if (error)
			{
				KLS_WARN("Could not move asset identity sidecar from '{}' to '{}': {}", oldPath.string(), newPath.string(), error.message());
				return;
			}
			const std::wstring oldKey = makePathKey(oldPath);
			const std::wstring newKey = makePathKey(newPath);
			const auto cached = m_IdentityCache.find(oldKey);
			if (cached != m_IdentityCache.end())
			{
				m_IdentityCache[newKey] = cached->second;
				m_IdentityCache.erase(cached);
			}
		}
		KLS_ASSET_TYPE KLS_AssetManager::detectAssetType(const std::filesystem::path& path) const
		{
			// The registered loaders are the single source of truth for which formats exist.
			for (int m_TypeIndex = 1; m_TypeIndex < static_cast<int>(KLS_ASSET_TYPE::KLSAT_COUNT); ++m_TypeIndex)
			{
				const auto m_Type = static_cast<KLS_ASSET_TYPE>(m_TypeIndex);
				if (findLoader(m_Type, path) != nullptr) { return m_Type; }
			}
			return KLS_ASSET_TYPE::KLSAT_UNKNOWN;
		}

		bool KLS_AssetManager::watchDirectory(const std::filesystem::path& directory, bool recursive)
		{
			return watchDirectories({ KLS_WatchedDirectory{ directory, recursive } });
		}

		bool KLS_AssetManager::watchDirectories(const std::vector<KLS_WatchedDirectory>& directories)
		{
			std::lock_guard<std::mutex> m_LifecycleLock(m_WatcherLifecycleMutex);

			// Watches started by this call, so a later failure can undo them.
			std::vector<std::pair<std::int64_t, std::wstring>> m_AddedWatches;
			const auto m_Rollback = [this, &m_AddedWatches]()
			{
				for (const auto& m_Added : m_AddedWatches)
				{
					m_Watcher->m_FileWatcher.removeWatch(static_cast<efsw::WatchID>(m_Added.first));
				}
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				for (const auto& m_Added : m_AddedWatches)
				{
					m_WatchPaths.erase(m_Added.first);
					m_WatchedDirectories.erase(m_Added.second);
				}
				m_IsWatching = !m_WatchPaths.empty();
			};
			const auto m_Fail = [this, &m_Rollback](const std::string& message)
			{
				m_Rollback();
				KLS_ERROR("Failed to watch asset directories: {}", message);
				return KLS_FAILURE;
			};

			for (const auto& m_DirectoryConfig : directories)
			{
				std::error_code m_Error;
				const auto m_Directory = std::filesystem::absolute(m_DirectoryConfig.m_Path, m_Error).lexically_normal();
				if (m_Error) { return m_Fail("Failed to resolve '" + m_DirectoryConfig.m_Path.string() + "': " + m_Error.message()); }

				std::filesystem::create_directories(m_Directory, m_Error);
				if (m_Error) { return m_Fail("Failed to create '" + m_Directory.string() + "': " + m_Error.message()); }

				if (!std::filesystem::is_directory(m_Directory, m_Error) || m_Error)
				{
					return m_Fail("Asset watch path is not an accessible directory: '" + m_Directory.string() + "'");
				}

				const std::wstring m_DirectoryKey = makePathKey(m_Directory);
				bool m_Stopped = false;
				bool m_RecursionConflict = false;
				{
					std::lock_guard<std::mutex> m_Lock(m_Mutex);
					m_Stopped = m_IsStopping;
					const auto m_Existing = m_WatchedDirectories.find(m_DirectoryKey);
					if (!m_Stopped && m_Existing != m_WatchedDirectories.end())
					{
						const bool m_IsActive = std::any_of(m_WatchPaths.begin(), m_WatchPaths.end(), [&m_DirectoryKey](const auto& m_Watch) { return m_Watch.second == m_DirectoryKey; });
						if (m_IsActive)
						{
							m_RecursionConflict = m_Existing->second.m_Recursive != m_DirectoryConfig.m_Recursive;
							if (!m_RecursionConflict) { continue; }
						}
					}
				}
				if (m_Stopped) { return m_Fail("Asset manager has already been stopped"); }
				if (m_RecursionConflict) { return m_Fail("Asset directory is already watched with different recursion settings"); }

				if (!m_Watcher) { m_Watcher = std::make_unique<WatcherImpl>(*this); }

					const efsw::WatchID m_NewWatchId = m_Watcher->m_FileWatcher.addWatch(PathToUtf8(m_Directory), m_Watcher.get(), m_DirectoryConfig.m_Recursive);
				if (m_NewWatchId < 0) { return m_Fail("EFSW failed to watch asset directory: " + efsw::Errors::Log::getLastErrorLog()); }

					{
						std::lock_guard<std::mutex> m_Lock(m_Mutex);
						m_WatchedDirectories[m_DirectoryKey] = KLS_WatchedDirectory{ m_Directory, m_DirectoryConfig.m_Recursive };
						m_WatchPaths.emplace(m_NewWatchId, m_DirectoryKey);
						m_IsWatching = true;
					}
					m_AddedWatches.emplace_back(m_NewWatchId, m_DirectoryKey);
					m_Watcher->m_FileWatcher.watch();

					std::filesystem::recursive_directory_iterator m_Iterator(m_Directory, std::filesystem::directory_options::skip_permission_denied, m_Error);
					const std::filesystem::recursive_directory_iterator m_End;
					while (!m_Error && m_Iterator != m_End)
					{
						if (!m_DirectoryConfig.m_Recursive && m_Iterator->is_directory(m_Error))
						{
							m_Iterator.disable_recursion_pending();
						}
						if (!m_Error && m_Iterator->is_regular_file(m_Error) && !m_Error)
						{
							const auto& m_Path = m_Iterator->path();
							const auto m_Type = detectAssetType(m_Path);
							if (m_Type != KLS_ASSET_TYPE::KLSAT_UNKNOWN)
							{
								if (!indexAssetPath(m_Type, m_Path)) { KLS_WARN("Skipping invalid asset path '{}'", m_Path.string()); }
							}
						}
						m_Iterator.increment(m_Error);
					}
				if (m_Error) { return m_Fail("Failed while scanning '" + m_Directory.string() + "': " + m_Error.message()); }
			}

			return KLS_SUCCESS;
		}

		std::vector<KLS_WatchedDirectory>	KLS_AssetManager::getWatchedDirectories() const
		{
			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			std::vector<KLS_WatchedDirectory> m_Directories;
			m_Directories.reserve(m_WatchedDirectories.size());
			for (const auto& m_Directory : m_WatchedDirectories) { m_Directories.emplace_back(m_Directory.second); }
			return m_Directories;
		}

		void KLS_AssetManager::stopWatching()
		{
			std::lock_guard<std::mutex> m_LifecycleLock(m_WatcherLifecycleMutex);
			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				m_IsWatching = false;
				m_WatchPaths.clear();
				m_WatchedDirectories.clear();
				m_PendingChanges.clear();
			}
			m_Watcher.reset();
		}

		void KLS_AssetManager::update()
		{
			std::vector<KLS_PendingChange> m_ReadyChanges;
			const auto m_Now = std::chrono::steady_clock::now();
			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				for (auto m_Iterator = m_PendingChanges.begin(); m_Iterator != m_PendingChanges.end();)
				{
					if (m_Now - m_Iterator->second.m_LastEvent < KLS_FILE_CHANGE_DEBOUNCE ||
						m_InFlight.find(m_Iterator->first) != m_InFlight.end())
					{
						++m_Iterator;
						continue;
					}

					m_ReadyChanges.emplace_back(std::move(m_Iterator->second));
					m_Iterator = m_PendingChanges.erase(m_Iterator);
				}
			}

			for (const auto& m_Change : m_ReadyChanges)
			{
				const KLS_ASSET_TYPE m_Type = detectAssetType(m_Change.m_Path);
				// Source/include paths may not be assets themselves. Reload their owning program assets.
				if (m_Type == KLS_ASSET_TYPE::KLSAT_UNKNOWN)
				{
					const std::wstring dependencyKey = makePathKey(m_Change.m_Path);
					std::vector<std::pair<KLS_ASSET_TYPE, std::filesystem::path>> dependents;
					{
						std::lock_guard<std::mutex> lock(m_Mutex);
						const auto owners = m_ReloadDependents.find(dependencyKey);
						if (owners != m_ReloadDependents.end())
						{
							for (const std::wstring& ownerKey : owners->second)
							{
								const auto owner = m_AssetPaths.find(ownerKey);
								if (owner != m_AssetPaths.end()) { dependents.emplace_back(owner->second.m_Type, std::filesystem::path(ownerKey)); }
							}
						}
					}
					for (const auto& dependent : dependents)
					{
						KLS_INFO("Watched source dependency '{}' changed; reloading owner '{}'", m_Change.m_Path.string(), dependent.second.string());
						if (loadAssetAsync(dependent.first, dependent.second).m_UUID == 0)
							KLS_ERROR("Failed to schedule dependent asset reload '{}'", dependent.second.string());
					}
					continue;
				}

				if (m_Change.m_Deleted)
				{
					// A load that started after the debounce check blocks the unload; retry next update.
					if (!unloadAsset(m_Change.m_Path))
					{
						std::lock_guard<std::mutex> m_Lock(m_Mutex);
						const std::wstring m_Key = makePathKey(m_Change.m_Path);
						if (m_InFlight.find(m_Key) != m_InFlight.end() && !m_IsStopping)
						{
							m_PendingChanges.emplace(m_Key, KLS_PendingChange{ m_Change.m_Path, m_Change.m_LastEvent, true });
						}
					}
					continue;
				}

				// getAsset() returns early for loaded assets; a file change must force a reload.
				KLS_INFO("File change detected by asset watcher '{}'; reloading", m_Change.m_Path.string());
				if (loadAssetAsync(m_Type, m_Change.m_Path).m_UUID == 0)
					KLS_ERROR("Failed to schedule asset reload '{}'", m_Change.m_Path.string());
			}
		}

		bool KLS_AssetManager::registerLoader(std::shared_ptr<KLS_AssetLoader> loader)
		{
			if (loader == nullptr) { KLS_ERROR("Cannot register a null asset loader"); return KLS_FAILURE; }

			const KLS_ASSET_TYPE m_Type = loader->getAssetType();
			if (m_Type == KLS_ASSET_TYPE::KLSAT_UNKNOWN || m_Type >= KLS_ASSET_TYPE::KLSAT_COUNT) { KLS_ERROR("Asset loader must declare a valid asset type"); return KLS_FAILURE; }

			std::unique_ptr<KLS_Asset> m_Default = loader->createDefaultAsset();
			if (m_Default != nullptr && (m_Default->getType() != m_Type || !m_Default->isReady()))
			{
				KLS_ERROR("Ignoring default asset from loader: wrong type or not ready (type {})", static_cast<int>(m_Type));
				m_Default.reset();
			}

			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			if (m_IsStopping)
			{
				KLS_ERROR("Cannot register a loader with a stopped asset manager");
				return KLS_FAILURE;
			}
			if (m_DefaultAssets.find(m_Type) == m_DefaultAssets.end())
			{
				// Every asset type must have a ready default before any caller can use the manager.
				if (m_Default == nullptr)
				{
					KLS_ERROR("Asset loader must provide a valid, ready default asset for its type");
					return KLS_FAILURE;
				}
				m_Default->markAsDefault();
				std::unique_lock<std::shared_mutex> m_AssetsLock(m_AssetsMutex);
				m_DefaultAssets.emplace(m_Type, AssetHandle(std::move(m_Default)));
			}
			m_Loaders[m_Type].emplace_back(std::move(loader));
			return KLS_SUCCESS;
		}

		bool KLS_AssetManager::registerDefaultAsset(std::shared_ptr<KLS_Asset> asset)
		{
			if (asset == nullptr || asset->getType() == KLS_ASSET_TYPE::KLSAT_UNKNOWN ||
				asset->getType() >= KLS_ASSET_TYPE::KLSAT_COUNT || !asset->isReady())
			{
				KLS_ERROR("A default asset must be non-null, have a valid type and be ready");
				return KLS_FAILURE;
			}

			asset->markAsDefault();
			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			if (m_IsStopping) { return KLS_FAILURE; }
			std::unique_lock<std::shared_mutex> m_AssetsLock(m_AssetsMutex);
			m_DefaultAssets[asset->getType()] = std::move(asset);
			return KLS_SUCCESS;
		}

		KLS_AssetManager::AssetHandle KLS_AssetManager::getDefaultAsset(KLS_ASSET_TYPE type) const
		{
			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			const auto m_Default = m_DefaultAssets.find(type);
			return m_Default != m_DefaultAssets.end() ? m_Default->second : nullptr;
		}

		KLS_AssetId KLS_AssetManager::registerRuntimeAsset(AssetHandle asset)
		{
			if (!asset || asset->getUUID().m_UUID == 0 || asset->getType() == KLS_ASSET_TYPE::KLSAT_UNKNOWN ||
				asset->getType() >= KLS_ASSET_TYPE::KLSAT_COUNT || asset->isDefault() || !asset->isReady() || asset->hasPersistentAssetId())
			{
				KLS_ERROR("Runtime asset registration requires a ready, non-default, non-file asset with a valid type and UUID");
				KLS_ERROR(" Asset type {}, UUID {}, ready {}, default {}, persistent ID {}",
					static_cast<int>(asset->getType()), asset->getUUID().m_UUID, asset->isReady(), asset->isDefault(), asset->hasPersistentAssetId());
				return {};
			}

			std::lock_guard<std::mutex> managerLock(m_Mutex);
			if (m_IsStopping || m_IsCleanedUp) return {};

			const KLS_UUID uuid = asset->getUUID();
			const bool uuidReserved = m_PathUuids.find(uuid) != m_PathUuids.end();
			for (const auto& path : m_AssetPaths)
			{
				if (path.second.m_UUID == uuid)
				{
					KLS_ERROR("Runtime asset UUID {} is already owned by a file-backed asset", uuid);
					return {};
				}
			}
			{
				std::shared_lock<std::shared_mutex> assetsLock(m_AssetsMutex);
				for (const auto& bucket : m_Assets)
				{
					if (bucket.second.find(uuid) != bucket.second.end())
					{
						KLS_ERROR("Runtime asset UUID {} is already registered", uuid);
						return {};
					}
				}
			}

			KLS_AssetId id = asset->getAssetId();
			const bool hasCallerSuppliedId = id.isValid();
			const auto isAssetIdInUse = [this](KLS_AssetId candidate)
			{
				if (m_AssetIdPaths.find(candidate) != m_AssetIdPaths.end() ||
					m_RuntimeAssetIds.find(candidate) != m_RuntimeAssetIds.end()) return true;
				return std::any_of(m_AssetPaths.begin(), m_AssetPaths.end(), [candidate](const auto& entry)
				{
					return entry.second.m_AssetId == candidate;
				});
			};
			if (!hasCallerSuppliedId)
			{
				// A generated ID can collide with an indexed file identity. Retry while
				// holding the manager lock so this ID is reserved atomically on insertion.
				do { id = KLS_AssetId::generate(); } while (isAssetIdInUse(id));
			}
			else if (isAssetIdInUse(id))
			{
				KLS_ERROR("Runtime asset AssetId {} is already registered", id.toString());
				return {};
			}

			asset->assignAssetId(id, false);
			{
				std::unique_lock<std::shared_mutex> assetsLock(m_AssetsMutex);
				const auto inserted = m_Assets[asset->getType()].emplace(uuid, asset);
				if (!inserted.second)
				{
					KLS_ERROR("Runtime asset UUID {} became registered before insertion", uuid);
					return {};
				}
			}
			if (uuidReserved) m_PathUuids.erase(uuid);
			m_RuntimeAssetIds.emplace(id, RuntimeAssetLocation{ asset->getType(), uuid });
			KLS_AssetEvent& publishedEvent = m_PublishedAssets[uuid];
			publishedEvent.m_Type = asset->getType();
			publishedEvent.m_UUID = uuid;
			publishedEvent.m_Revision = asset->getRevision();
			// Preserve a removal observed since the last drain, even if this UUID has
			// already been registered again. Consumers must still invalidate old data.
			m_IsDirty = true;
			KLS_INFO("Registered runtime asset '{}' (type {}, AssetId {})", asset->getName(), static_cast<int>(asset->getType()), id.toString());
			return id;
		}

		bool KLS_AssetManager::unregisterRuntimeAsset(KLS_AssetId id)
		{
			if (!id.isValid()) return false;
			std::lock_guard<std::mutex> managerLock(m_Mutex);
			const auto runtime = m_RuntimeAssetIds.find(id);
			if (runtime == m_RuntimeAssetIds.end()) return false;

			const RuntimeAssetLocation location = runtime->second;
			{
				std::unique_lock<std::shared_mutex> assetsLock(m_AssetsMutex);
				const auto bucket = m_Assets.find(location.m_Type);
				if (bucket != m_Assets.end()) bucket->second.erase(location.m_UUID);
			}
			m_RuntimeAssetIds.erase(runtime);
			m_PublishedAssets[location.m_UUID] = KLS_AssetEvent{ location.m_Type, location.m_UUID, 0, true };
			m_IsDirty = true;
			return true;
		}

		std::shared_ptr<KLS_Script_CPU> KLS_AssetManager::getScript(const KLS_UUID& uuid) const
		{
			return GetTypedAssetOrDefault<KLS_Script_CPU>(*this, KLS_ASSET_TYPE::KLSAT_SCRIPT_CPU, uuid);
		}

		std::shared_ptr<KLS_Script_CPU> KLS_AssetManager::getScript(KLS_AssetId id)
		{
			return GetTypedAssetById<KLS_Script_CPU>(*this, KLS_ASSET_TYPE::KLSAT_SCRIPT_CPU, id);
		}

		std::shared_ptr<KLS_Texture_CPU> KLS_AssetManager::getTexture(const KLS_UUID& uuid) const
		{
			return GetTypedAssetOrDefault<KLS_Texture_CPU>(*this, KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, uuid);
		}

		std::shared_ptr<KLS_Texture_CPU> KLS_AssetManager::getTexture(KLS_AssetId id)
		{
			return GetTypedAssetById<KLS_Texture_CPU>(*this, KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, id);
		}

		std::shared_ptr<KLS_Mesh_CPU> KLS_AssetManager::getMesh(const KLS_UUID& uuid) const
		{
			return GetTypedAssetOrDefault<KLS_Mesh_CPU>(*this, KLS_ASSET_TYPE::KLSAT_MESH_CPU, uuid);
		}

		std::shared_ptr<KLS_Mesh_CPU> KLS_AssetManager::getMesh(KLS_AssetId id)
		{
			return GetTypedAssetById<KLS_Mesh_CPU>(*this, KLS_ASSET_TYPE::KLSAT_MESH_CPU, id);
		}

		std::shared_ptr<KLS_Shader_CPU> KLS_AssetManager::getShader(const KLS_UUID& uuid) const
		{
			return GetTypedAssetOrDefault<KLS_Shader_CPU>(*this, KLS_ASSET_TYPE::KLSAT_SHADER, uuid);
		}

		std::shared_ptr<KLS_Shader_CPU> KLS_AssetManager::getShader(KLS_AssetId id)
		{
			return GetTypedAssetById<KLS_Shader_CPU>(*this, KLS_ASSET_TYPE::KLSAT_SHADER, id);
		}

		std::shared_ptr<KLS_Material_CPU> KLS_AssetManager::getMaterial(const KLS_UUID& uuid) const
		{
			return GetTypedAssetOrDefault<KLS_Material_CPU>(*this, KLS_ASSET_TYPE::KLSAT_MATERIAL, uuid);
		}

		std::shared_ptr<KLS_Material_CPU> KLS_AssetManager::getMaterial(KLS_AssetId id)
		{
			return GetTypedAssetById<KLS_Material_CPU>(*this, KLS_ASSET_TYPE::KLSAT_MATERIAL, id);
		}

		std::shared_ptr<KLS_AssetLoader> KLS_AssetManager::findLoader(
			KLS_ASSET_TYPE type, const std::filesystem::path& path) const
		{
			std::vector<std::shared_ptr<KLS_AssetLoader>> m_Candidates;
			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				const auto m_TypeLoaders = m_Loaders.find(type);
				if (m_TypeLoaders == m_Loaders.end())
				{
					return nullptr;
				}
				m_Candidates = m_TypeLoaders->second;
			}

			// Loaders run outside the lock so a slow or re-entrant supports() cannot stall or deadlock the manager.
			const auto m_Loader = std::find_if(m_Candidates.begin(), m_Candidates.end(),
				[&path](const auto& m_Candidate) { return m_Candidate->supports(path); });
			return m_Loader != m_Candidates.end() ? *m_Loader : nullptr;
		}

		KLS_AssetManager::AssetHandle KLS_AssetManager::findAssetLocked(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const
		{
			const auto m_Bucket = m_Assets.find(type);
			if (m_Bucket == m_Assets.end())
			{
				return nullptr;
			}
			const auto m_Asset = m_Bucket->second.find(uuid);
			return (m_Asset != m_Bucket->second.end()) ? m_Asset->second : nullptr;
		}

		bool KLS_AssetManager::isUuidInUseLocked(const KLS_UUID& uuid) const
		{
			// 0 is reserved as the 'no asset' handle.
			if (uuid.m_UUID == 0 || m_PathUuids.find(uuid) != m_PathUuids.end())
			{
				return true;
			}
			for (const auto& m_Bucket : m_Assets)
			{
				if (m_Bucket.second.find(uuid) != m_Bucket.second.end())
				{
					return true;
				}
			}
			return false;
		}

		bool KLS_AssetManager::indexAssetPath(KLS_ASSET_TYPE type, const std::filesystem::path& path)
		{
			std::error_code pathError;
			const auto normalizedPath = std::filesystem::absolute(path, pathError).lexically_normal();
			if (pathError) { KLS_ERROR("Failed to normalize catalog asset path '{}': {}", path.string(), pathError.message()); return KLS_FAILURE; }
			const std::wstring key = makePathKey(normalizedPath);
			if (findLoader(type, normalizedPath) == nullptr) { KLS_ERROR("No registered loader supports catalog asset path '{}'", normalizedPath.string()); return KLS_FAILURE; }
			std::error_code fileError;
			if (!std::filesystem::is_regular_file(normalizedPath, fileError) || fileError)
				{ KLS_ERROR("Catalog asset file is unavailable '{}': {}", normalizedPath.string(), fileError ? fileError.message() : "not a regular file"); return KLS_FAILURE; }
			const AssetIdentity identity = loadOrCreateAssetIdentity(normalizedPath);

			std::lock_guard<std::mutex> lock(m_Mutex);
			if (m_IsStopping) { KLS_ERROR("Cannot index assets with a stopped asset manager"); return KLS_FAILURE; }
			const auto existingPath = m_AssetPaths.find(key);
			if (existingPath != m_AssetPaths.end())
			{
				if (existingPath->second.m_Type != type || existingPath->second.m_AssetId != identity.m_Id ||
					existingPath->second.m_IsPersistent != identity.m_IsPersistent)
					{ KLS_ERROR("Catalog path identity changed while it was registered: '{}'", path.string()); return KLS_FAILURE; }
				existingPath->second.m_IsPresent = true;
				return KLS_SUCCESS;
			}
			if (m_RuntimeAssetIds.find(identity.m_Id) != m_RuntimeAssetIds.end() ||
				std::any_of(m_AssetPaths.begin(), m_AssetPaths.end(), [&identity, &key](const auto& entry)
				{
					return entry.first != key && entry.second.m_IsPresent && entry.second.m_AssetId == identity.m_Id;
				}))
				{ KLS_ERROR("Asset ID {} is already assigned to another registered asset", identity.m_Id.toString()); return KLS_FAILURE; }
			if (identity.m_IsPersistent)
			{
				const auto existingId = m_AssetIdPaths.find(identity.m_Id);
				if (existingId != m_AssetIdPaths.end() && existingId->second != key)
				{
					std::error_code oldPathError;
					const std::filesystem::path oldPath(existingId->second);
					if (std::filesystem::exists(oldPath, oldPathError) || oldPathError)
						{ KLS_ERROR("Persistent asset ID {} is already used by another source path: {}", identity.m_Id.toString(), oldPath.string()); return KLS_FAILURE; }
					existingId->second = key;
				}
			}
			KLS_UUID uuid;
			while (isUuidInUseLocked(uuid)) { uuid = KLS_UUID(); }
			m_AssetPaths.emplace(key, KLS_AssetPath{ type, uuid, identity.m_Id, identity.m_IsPersistent, true, PathToUtf8(normalizedPath.stem()) });
			m_PathUuids.insert(uuid);
			if (identity.m_IsPersistent) { m_AssetIdPaths[identity.m_Id] = key; }
			return KLS_SUCCESS;
		}
		KLS_UUID KLS_AssetManager::loadAssetAsync(KLS_ASSET_TYPE type, const std::filesystem::path& path)
		{
			std::error_code m_Error;
			const auto m_NormalizedPath = std::filesystem::absolute(path, m_Error).lexically_normal();
			if (m_Error) { KLS_ERROR("Failed to normalize asset path '{}': {}", path.string(), m_Error.message()); return KLS_UUID(0); }
			const std::wstring m_Key = makePathKey(m_NormalizedPath);

			const auto m_Loader = findLoader(type, m_NormalizedPath);
			if (m_Loader == nullptr) { KLS_ERROR("No registered loader supports asset type {} and path '{}'", static_cast<int>(type), m_NormalizedPath.string()); return KLS_UUID(0); }
			const AssetIdentity m_Identity = loadOrCreateAssetIdentity(m_NormalizedPath);

			std::shared_ptr<KLS_LoadRequest> m_Request;
			AssetHandle m_AssetToLoad;
			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				if (m_IsStopping) { KLS_ERROR("Cannot load an asset with a stopped asset manager"); return KLS_UUID(0); }

				const auto m_ExistingRequest = m_InFlight.find(m_Key);
				if (m_ExistingRequest != m_InFlight.end()) { return m_ExistingRequest->second->m_AssetUUID;	}

				KLS_UUID m_AssetUUID;
				const auto m_ExistingAssetPath = m_AssetPaths.find(m_Key);
				if (m_ExistingAssetPath != m_AssetPaths.end())
				{
				    if (m_ExistingAssetPath->second.m_Type != type) { KLS_ERROR("Asset path is already registered with a different type: '{}'", m_NormalizedPath.string()); return KLS_UUID(0); }
				    m_ExistingAssetPath->second.m_IsPresent = true;
				    m_AssetUUID = m_ExistingAssetPath->second.m_UUID;
				}
				else
				{
				    while (isUuidInUseLocked(m_AssetUUID)) { m_AssetUUID = KLS_UUID(); }
				}
				if (m_ExistingAssetPath != m_AssetPaths.end() &&
					(m_ExistingAssetPath->second.m_AssetId != m_Identity.m_Id ||
					m_ExistingAssetPath->second.m_IsPersistent != m_Identity.m_IsPersistent))
				{
					KLS_ERROR("Asset identity sidecar changed while path was registered: '{}'", m_NormalizedPath.string());
					return KLS_UUID(0);
				}
				if (m_ExistingAssetPath == m_AssetPaths.end() &&
					(m_RuntimeAssetIds.find(m_Identity.m_Id) != m_RuntimeAssetIds.end() ||
					std::any_of(m_AssetPaths.begin(), m_AssetPaths.end(), [&m_Identity, &m_Key](const auto& entry)
					{
						return entry.first != m_Key && entry.second.m_IsPresent && entry.second.m_AssetId == m_Identity.m_Id;
					})))
				{
					KLS_ERROR("Asset ID {} is already assigned to another registered asset", m_Identity.m_Id.toString());
					return KLS_UUID(0);
				}
				if (m_Identity.m_IsPersistent)
				{
				    const auto existingId = m_AssetIdPaths.find(m_Identity.m_Id);
				    if (existingId != m_AssetIdPaths.end() && existingId->second != m_Key)
				    {
				        std::error_code oldPathError;
				        const std::filesystem::path oldPath(existingId->second);
				        if (std::filesystem::exists(oldPath, oldPathError) || oldPathError)
			                {
			                    KLS_ERROR("Persistent asset ID {} is already used by another source path: {}", m_Identity.m_Id.toString(), oldPath.string());
			                    return KLS_UUID(0);
			                }
				        // The former source path is gone, so this is a moved asset or its metadata sidecar.
				        existingId->second = m_Key;
				    }
				}
				std::unique_lock<std::shared_mutex> m_AssetsLock(m_AssetsMutex);
				auto& m_AssetsForType = m_Assets[type];
				m_Request = std::make_shared<KLS_LoadRequest>();
				m_Request->m_AssetUUID = m_AssetUUID;
				m_Request->m_Type = type;
				m_Request->m_Loader = m_Loader;
				const auto m_ExistingAsset = m_AssetsForType.find(m_AssetUUID);
				if (m_ExistingAsset == m_AssetsForType.end())
				{
					AssetHandle m_Asset = m_Loader->createAsset(m_AssetUUID);
					if (m_Asset == nullptr || m_Asset->getUUID() != m_AssetUUID || m_Asset->getType() != type)
					{
						KLS_ERROR("Asset loader created an asset with an invalid type or UUID");
						return KLS_UUID(0);
					}
					m_Asset->setName(PathToUtf8(m_NormalizedPath.stem()));
					m_Asset->assignAssetId(m_Identity.m_Id, m_Identity.m_IsPersistent);
					m_Asset->setStatus(KLS_ASSET_STATUS::KLSAS_LOADING);
					m_AssetToLoad = m_Asset;
					m_AssetsForType.emplace(m_AssetUUID, std::move(m_Asset));
					KLS_INFO("Started asynchronous asset load '{}' with UUID {} and type {}", m_NormalizedPath.string(), m_AssetUUID, static_cast<int>(type));
				}
				else
				{
					m_AssetToLoad = m_ExistingAsset->second;
					m_Request->m_HadLoadedAsset = m_AssetToLoad->getStatus() == KLS_ASSET_STATUS::KLSAS_LOADED;
					m_AssetToLoad->setStatus(KLS_ASSET_STATUS::KLSAS_LOADING);
				}

				if (m_ExistingAssetPath == m_AssetPaths.end())
				{
				    m_AssetPaths.emplace(m_Key, KLS_AssetPath{ type, m_AssetUUID, m_Identity.m_Id, m_Identity.m_IsPersistent, true, PathToUtf8(m_NormalizedPath.stem()) });
				    m_PathUuids.insert(m_AssetUUID);
				    if (m_Identity.m_IsPersistent) { m_AssetIdPaths[m_Identity.m_Id] = m_Key; }
				}
				m_Request->m_Future = m_Request->m_Promise.get_future().share();
				m_InFlight.emplace(m_Key, m_Request);
			}

			const bool m_Submitted = m_JobSystem.SubmitDetached([this, m_Key, m_NormalizedPath, m_Request, m_AssetToLoad]()
						{
						struct RequestCompletionGuard
						{
							std::promise<void>& m_Promise;
							~RequestCompletionGuard() { m_Promise.set_value(); }
						} m_CompletionGuard{ m_Request->m_Promise };
						const bool m_Succeeded = m_Request->m_Loader->load(m_NormalizedPath, *m_AssetToLoad);
						completeLoad(m_Key, m_NormalizedPath, m_Request, m_Succeeded);
						});
			if (!m_Submitted)
			{
				{
					std::lock_guard<std::mutex> m_Lock(m_Mutex);
					m_InFlight.erase(m_Key);
					if (m_AssetToLoad != nullptr)
					{
						m_AssetToLoad->setStatus(m_Request->m_HadLoadedAsset
							? KLS_ASSET_STATUS::KLSAS_LOADED
							: KLS_ASSET_STATUS::KLSAS_FAILED);
					}
				}
				m_Request->m_Promise.set_value();
			}

			return m_Request->m_AssetUUID;
		}

		void KLS_AssetManager::completeLoad(const std::wstring& key, const std::filesystem::path& path, const std::shared_ptr<KLS_LoadRequest>& request, bool succeeded)
		{
			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				const auto m_CurrentRequest = m_InFlight.find(key);
				if (m_CurrentRequest != m_InFlight.end() && m_CurrentRequest->second == request)
				{
					const AssetHandle m_Asset = findAssetLocked(request->m_Type, request->m_AssetUUID);
					if (m_Asset != nullptr)
					{
						m_Asset->setStatus(succeeded || request->m_HadLoadedAsset ? KLS_ASSET_STATUS::KLSAS_LOADED : KLS_ASSET_STATUS::KLSAS_FAILED);
						if (succeeded)
						{
							const auto previousDependencies = m_AssetReloadDependencies.find(key);
							if (previousDependencies != m_AssetReloadDependencies.end())
							{
								for (const std::wstring& dependency : previousDependencies->second)
								{
									auto reverse = m_ReloadDependents.find(dependency);
									if (reverse != m_ReloadDependents.end()) { reverse->second.erase(key); if (reverse->second.empty()) { m_ReloadDependents.erase(reverse); } }
								}
								m_AssetReloadDependencies.erase(previousDependencies);
							}
							for (const auto& dependencyPath : m_Asset->getReloadDependencies())
							{
								const std::wstring dependency = makePathKey(dependencyPath);
								if (dependency != key) { m_AssetReloadDependencies[key].insert(dependency); m_ReloadDependents[dependency].insert(key); }
							}
							// A pending removal stays flagged: the old content is gone even though new content arrived.
							KLS_AssetEvent& m_Event = m_PublishedAssets[request->m_AssetUUID];
							m_Event = KLS_AssetEvent{ request->m_Type, request->m_AssetUUID, m_Asset->getRevision(), m_Event.m_Removed };
						}
					}
					else
					{
						succeeded = false;
					}
					m_InFlight.erase(m_CurrentRequest);
				}
			}

			if (succeeded)
			{
				KLS_INFO("Asset ready '{}' UUID {} (type {})", path.string(), request->m_AssetUUID, static_cast<int>(request->m_Type));
			}
			else
			{
				KLS_WARN("Asset load failed '{}' UUID {} (type {})", path.string(), request->m_AssetUUID, static_cast<int>(request->m_Type));
			}
			m_IsDirty = true;
		}

		void KLS_AssetManager::drainPublishedAssets(std::vector<KLS_AssetEvent>& events)
		{
			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			events.reserve(events.size() + m_PublishedAssets.size());
			for (const auto& m_Entry : m_PublishedAssets)
			{
				events.push_back(m_Entry.second);
			}
			m_PublishedAssets.clear();
					{ std::lock_guard<std::mutex> identityLock(m_IdentityFileMutex); m_IdentityCache.clear(); }
		}

		KLS_AssetManager::AssetHandle KLS_AssetManager::findAsset(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const
		{
			std::shared_lock<std::shared_mutex> m_Lock(m_AssetsMutex);
			return findAssetLocked(type, uuid);
		}

		KLS_UUID KLS_AssetManager::allocateUuid()
		{
			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			KLS_UUID m_Uuid;
			while (isUuidInUseLocked(m_Uuid)) { m_Uuid = KLS_UUID(); }
			m_PathUuids.insert(m_Uuid);
			return m_Uuid;
		}

		KLS_AssetManager::AssetHandle KLS_AssetManager::getAsset(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const
		{
			std::shared_lock<std::shared_mutex> m_Lock(m_AssetsMutex);
			AssetHandle m_Asset = findAssetLocked(type, uuid);
			if (m_Asset != nullptr && m_Asset->isReady())
			{
				return m_Asset;
			}
			const auto m_Default = m_DefaultAssets.find(type);
			return m_Default != m_DefaultAssets.end() ? m_Default->second : nullptr;
		}

		std::vector<std::string> KLS_AssetManager::getAssetNames(KLS_ASSET_TYPE type) const
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			std::vector<std::string> names;
			for (const auto& entry : m_AssetPaths)
			{
				if (entry.second.m_Type == type && entry.second.m_IsPresent)
					names.push_back(entry.second.m_DisplayName);
			}
			std::sort(names.begin(), names.end());
			return names;
		}
        KLS_UUID KLS_AssetManager::getAssetById(KLS_AssetId id)
        {
            if (!id.isValid()) return KLS_UUID(0);
            KLS_ASSET_TYPE type = KLS_ASSET_TYPE::KLSAT_UNKNOWN;
            std::filesystem::path path;
            {
                std::lock_guard<std::mutex> managerLock(m_Mutex);
                const auto runtime = m_RuntimeAssetIds.find(id);
                if (runtime != m_RuntimeAssetIds.end()) return runtime->second.m_UUID;
                const auto indexedPath = m_AssetIdPaths.find(id);
                if (indexedPath == m_AssetIdPaths.end()) return KLS_UUID(0);
                const auto pathRecord = m_AssetPaths.find(indexedPath->second);
                if (pathRecord == m_AssetPaths.end() || !pathRecord->second.m_IsPersistent ||
                    pathRecord->second.m_AssetId != id) return KLS_UUID(0);
                type = pathRecord->second.m_Type;
                path = std::filesystem::path(indexedPath->second);
            }
            std::error_code fileError;
            if (!std::filesystem::is_regular_file(path, fileError) || fileError) return KLS_UUID(0);
			return getAsset(type, path);
        }
KLS_AssetManager::AssetHandle KLS_AssetManager::findAssetById(KLS_AssetId id) const
        {
            if (!id.isValid()) { return nullptr; }
            std::lock_guard<std::mutex> managerLock(m_Mutex);
            const auto runtime = m_RuntimeAssetIds.find(id);
            if (runtime != m_RuntimeAssetIds.end())
            {
                std::shared_lock<std::shared_mutex> assetsLock(m_AssetsMutex);
                return findAssetLocked(runtime->second.m_Type, runtime->second.m_UUID);
            }
            const auto indexedPath = m_AssetIdPaths.find(id);
            if (indexedPath == m_AssetIdPaths.end()) { return nullptr; }
            const auto pathRecord = m_AssetPaths.find(indexedPath->second);
            if (pathRecord == m_AssetPaths.end() || !pathRecord->second.m_IsPersistent ||
                pathRecord->second.m_AssetId != id) { return nullptr; }
            std::shared_lock<std::shared_mutex> assetsLock(m_AssetsMutex);
            return findAssetLocked(pathRecord->second.m_Type, pathRecord->second.m_UUID);
        }

		KLS_AssetDiagnostic KLS_AssetManager::getAssetDiagnostic(KLS_AssetId id) const
		{
			KLS_AssetDiagnostic result;
			result.m_AssetId = id;
			if (!id.isValid()) return result;

			std::lock_guard<std::mutex> managerLock(m_Mutex);
			const auto runtime = m_RuntimeAssetIds.find(id);
			if (runtime != m_RuntimeAssetIds.end())
			{
				result.m_Known = true;
				result.m_Present = true;
				result.m_Type = runtime->second.m_Type;
				std::shared_lock<std::shared_mutex> assetsLock(m_AssetsMutex);
				const auto asset = findAssetLocked(result.m_Type, runtime->second.m_UUID);
				if (asset)
				{
					result.m_Status = asset->getStatus();
					result.m_DisplayName = asset->getName();
					result.m_Revision = asset->getRevision();
				}
				return result;
			}

			const auto indexedPath = m_AssetIdPaths.find(id);
			if (indexedPath == m_AssetIdPaths.end()) return result;
			const auto pathRecord = m_AssetPaths.find(indexedPath->second);
			if (pathRecord == m_AssetPaths.end() || !pathRecord->second.m_IsPersistent ||
				pathRecord->second.m_AssetId != id) return result;

			result.m_Known = true;
			result.m_Present = pathRecord->second.m_IsPresent;
			result.m_Persistent = true;
			result.m_Type = pathRecord->second.m_Type;
			result.m_DisplayName = pathRecord->second.m_DisplayName;
			std::shared_lock<std::shared_mutex> assetsLock(m_AssetsMutex);
			const auto asset = findAssetLocked(result.m_Type, pathRecord->second.m_UUID);
			if (asset)
			{
				result.m_Status = asset->getStatus();
				result.m_Revision = asset->getRevision();
				if (result.m_DisplayName.empty()) result.m_DisplayName = asset->getName();
			}
			return result;
		}

		std::vector<KLS_AssetDiagnostic> KLS_AssetManager::getAssetCatalog(KLS_ASSET_TYPE type) const
		{
			std::vector<KLS_AssetDiagnostic> result;
			std::lock_guard<std::mutex> managerLock(m_Mutex);
			std::shared_lock<std::shared_mutex> assetsLock(m_AssetsMutex);
			for (const auto& entry : m_AssetPaths)
			{
				const auto& record = entry.second;
				if (record.m_Type != type || !record.m_IsPersistent || !record.m_AssetId.isValid()) continue;
				KLS_AssetDiagnostic diagnostic;
				diagnostic.m_AssetId = record.m_AssetId;
				diagnostic.m_Type = record.m_Type;
				diagnostic.m_DisplayName = record.m_DisplayName;
				diagnostic.m_Known = true;
				diagnostic.m_Present = record.m_IsPresent;
				diagnostic.m_Persistent = true;
				const auto asset = findAssetLocked(type, record.m_UUID);
				if (asset)
				{
					diagnostic.m_Status = asset->getStatus();
					diagnostic.m_Revision = asset->getRevision();
					if (diagnostic.m_DisplayName.empty()) diagnostic.m_DisplayName = asset->getName();
				}
				result.push_back(std::move(diagnostic));
			}
			for (const auto& entry : m_RuntimeAssetIds)
			{
				const KLS_AssetId& id = entry.first;
				const RuntimeAssetLocation& runtime = entry.second;
				if (runtime.m_Type != type) continue;
				KLS_AssetDiagnostic diagnostic;
				diagnostic.m_AssetId = id;
				diagnostic.m_Type = type;
				diagnostic.m_Known = true;
				diagnostic.m_Present = true;
				const auto asset = findAssetLocked(type, runtime.m_UUID);
				if (asset)
				{
					diagnostic.m_Status = asset->getStatus();
					diagnostic.m_DisplayName = asset->getName();
					diagnostic.m_Revision = asset->getRevision();
				}
				result.push_back(std::move(diagnostic));
			}
			std::sort(result.begin(), result.end(), [](const KLS_AssetDiagnostic& left, const KLS_AssetDiagnostic& right)
			{
				if (left.m_DisplayName != right.m_DisplayName) return left.m_DisplayName < right.m_DisplayName;
				return left.m_AssetId.toString() < right.m_AssetId.toString();
			});
			return result;
		}

        KLS_AssetId KLS_AssetManager::getPersistentAssetId(KLS_ASSET_TYPE type,
            const std::filesystem::path& path)
        {
			if (detectAssetType(path) != type) { KLS_ERROR("Requested asset type does not match detected file format: '{}'", path.string()); return {}; }
			if (!indexAssetPath(type, path)) { return {}; }
            const std::wstring key = makePathKey(path);
            std::lock_guard<std::mutex> managerLock(m_Mutex);
            const auto pathRecord = m_AssetPaths.find(key);
            if (pathRecord == m_AssetPaths.end() || pathRecord->second.m_Type != type ||
                !pathRecord->second.m_IsPersistent) { return {}; }
            return pathRecord->second.m_AssetId;
        }
		KLS_UUID KLS_AssetManager::getAsset(KLS_ASSET_TYPE type, const std::filesystem::path& path)
		{
			const KLS_ASSET_TYPE m_DetectedType = detectAssetType(path);
			if (m_DetectedType != type) { KLS_ERROR("Requested asset type does not match detected file format: '{}'", path.string()); return KLS_UUID(0); }

			const std::wstring m_Key = makePathKey(path);
			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				const auto m_AssetPath = m_AssetPaths.find(m_Key);
				if (m_AssetPath != m_AssetPaths.end())
				{
					if (m_AssetPath->second.m_Type != type) { KLS_ERROR("Asset path is already registered with a different type: '{}'", path.string()); return KLS_UUID(0); }
					// A failed asset is not retried on every request; a file change reloads it.
					if (findAssetLocked(type, m_AssetPath->second.m_UUID) != nullptr)
					{
						return m_AssetPath->second.m_UUID;
					}
				}
			}

			return loadAssetAsync(type, path);
		}

		bool KLS_AssetManager::unloadAsset(const std::filesystem::path& path)
		{
			const std::wstring m_Key = makePathKey(path);
			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			if (m_InFlight.find(m_Key) != m_InFlight.end()) { return false; }

			m_PendingChanges.erase(m_Key);
			const auto dependencies = m_AssetReloadDependencies.find(m_Key);
			if (dependencies != m_AssetReloadDependencies.end())
			{
				for (const std::wstring& dependency : dependencies->second)
				{
					auto reverse = m_ReloadDependents.find(dependency);
					if (reverse != m_ReloadDependents.end()) { reverse->second.erase(m_Key); if (reverse->second.empty()) { m_ReloadDependents.erase(reverse); } }
				}
				m_AssetReloadDependencies.erase(dependencies);
			}
			const auto m_AssetPath = m_AssetPaths.find(m_Key);
			if (m_AssetPath == m_AssetPaths.end()) { return false; }

			// The path keeps its UUID, so a file that comes back is the same asset and what is derived from it recovers.
			m_AssetPath->second.m_IsPresent = false;
			const KLS_AssetPath& m_AssetLocation = m_AssetPath->second;
			std::unique_lock<std::shared_mutex> m_AssetsLock(m_AssetsMutex);
			const auto m_Bucket = m_Assets.find(m_AssetLocation.m_Type);
			if (m_Bucket == m_Assets.end() || m_Bucket->second.erase(m_AssetLocation.m_UUID) == 0) { return true; }

			m_PublishedAssets[m_AssetLocation.m_UUID] = KLS_AssetEvent{ m_AssetLocation.m_Type, m_AssetLocation.m_UUID, 0, true };
			m_IsDirty = true;
			return true;
		}

		bool KLS_AssetManager::unloadAllAssets(KLS_ASSET_TYPE type)
		{
			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			for (const auto& m_AssetPath : m_AssetPaths)
			{
				if (m_AssetPath.second.m_Type == type && m_InFlight.find(m_AssetPath.first) != m_InFlight.end())
				{
					return false;
				}
			}

			for (auto m_AssetPath = m_AssetPaths.begin(); m_AssetPath != m_AssetPaths.end();)
			{
				if (m_AssetPath->second.m_Type == type)
				{
					m_PendingChanges.erase(m_AssetPath->first);
					const auto dependencies = m_AssetReloadDependencies.find(m_AssetPath->first);
					if (dependencies != m_AssetReloadDependencies.end())
					{
						for (const std::wstring& dependency : dependencies->second)
						{
							auto reverse = m_ReloadDependents.find(dependency);
							if (reverse != m_ReloadDependents.end()) { reverse->second.erase(m_AssetPath->first); if (reverse->second.empty()) { m_ReloadDependents.erase(reverse); } }
						}
						m_AssetReloadDependencies.erase(dependencies);
					}
				}
				++m_AssetPath;
			}

			// Paths keep their UUIDs; derived assets are told these sources are gone.
			std::unique_lock<std::shared_mutex> m_AssetsLock(m_AssetsMutex);
			const auto m_Bucket = m_Assets.find(type);
			if (m_Bucket != m_Assets.end())
			{
				for (const auto& m_Asset : m_Bucket->second)
				{
					m_PublishedAssets[m_Asset.first] = KLS_AssetEvent{ type, m_Asset.first, 0, true };
				}
				m_Bucket->second.clear();
			}
			for (auto runtime = m_RuntimeAssetIds.begin(); runtime != m_RuntimeAssetIds.end();)
			{
				if (runtime->second.m_Type == type) runtime = m_RuntimeAssetIds.erase(runtime);
				else ++runtime;
			}
			m_IsDirty = true;
			return true;
		}

		bool KLS_AssetManager::cleanup()
		{
			stopWatching();

			std::vector<std::shared_future<void>> m_Futures;
			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				if (m_IsCleanedUp) { return KLS_FAILURE; }
				if (m_IsStopping) { return KLS_FAILURE; }
				m_IsStopping = true;
				m_PendingChanges.clear();
				m_AssetReloadDependencies.clear();
				m_ReloadDependents.clear();
				m_Futures.reserve(m_InFlight.size());
				for (const auto& m_Request : m_InFlight)
				{
					m_Futures.emplace_back(m_Request.second->m_Future);
				}
			}

			for (auto& m_Future : m_Futures) { m_Future.wait();	}

			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				std::unique_lock<std::shared_mutex> m_AssetsLock(m_AssetsMutex);
				m_InFlight.clear();
				m_Assets.clear();
				m_DefaultAssets.clear();
				m_AssetPaths.clear();
				m_PathUuids.clear();
				 m_AssetIdPaths.clear();
				m_RuntimeAssetIds.clear();
				m_PublishedAssets.clear();
				m_IsCleanedUp = true;
			}
			return KLS_FAILURE;
		}

		void KLS_AssetManager::queueFileChange(const std::filesystem::path& path, bool deleted)
		{
			const std::wstring m_Key = makePathKey(path);
			std::lock_guard<std::mutex> m_Lock(m_Mutex);
			if (!m_IsWatching || m_IsStopping) { return; }
			m_PendingChanges[m_Key] = KLS_PendingChange{ path, std::chrono::steady_clock::now(), deleted };
		}

		void KLS_AssetManager::handleFileEvent(std::int64_t watchId, const std::string& directory, const std::string& filename, bool deleted, const std::string& movedFrom)
		{
			{
				std::lock_guard<std::mutex> m_Lock(m_Mutex);
				if (m_WatchPaths.find(watchId) == m_WatchPaths.end()) { return; }
			}

			const auto m_Directory = PathFromUtf8(directory);
			if (!movedFrom.empty())
				{
					const auto oldAssetPath = m_Directory / PathFromUtf8(movedFrom);
					const auto newAssetPath = m_Directory / PathFromUtf8(filename);
					if (detectAssetType(newAssetPath) != KLS_ASSET_TYPE::KLSAT_UNKNOWN)
					{
						migrateAssetIdentitySidecar(oldAssetPath, newAssetPath);
					}
					queueFileChange(oldAssetPath, true);
				}

			queueFileChange(m_Directory / PathFromUtf8(filename), deleted);
		}
	}
}
