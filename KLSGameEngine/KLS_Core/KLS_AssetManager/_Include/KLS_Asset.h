// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <vector>
#include <mutex>
#include <string>
#include <utility>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_Asset class
		*
		*/
		class KLS_Asset
		{
		private:
			const KLS_UUID m_UUID;
			KLS_AssetId m_AssetId;
			bool m_HasPersistentAssetId = false;
			const KLS_ASSET_TYPE m_Type;
			mutable std::mutex m_NameMutex;
			std::string m_Name;
			std::atomic<KLS_ASSET_STATUS> m_Status{ KLS_ASSET_STATUS::KLSAS_UNLOADED };
			std::atomic<std::uint64_t> m_Revision{ 0 };
			std::atomic<bool> m_IsDefault{ false };

			friend class KLS_AssetManager;
			void assignAssetId(KLS_AssetId id, bool persistent) noexcept
			{ m_AssetId = id; m_HasPersistentAssetId = persistent && id.isValid(); }

		public:
			KLS_Asset() : m_Type(KLS_ASSET_TYPE::KLSAT_UNKNOWN) {}
			KLS_Asset(const KLS_UUID& uuid, KLS_ASSET_TYPE type) : m_UUID(uuid), m_Type(type) {}
			virtual ~KLS_Asset() = default;

			// Source files that should trigger this asset to reload when a watched path changes.
			virtual std::vector<std::filesystem::path> getReloadDependencies() const { return {}; }

			const KLS_UUID& getUUID() const noexcept { return m_UUID; }
			KLS_AssetId getAssetId() const noexcept { return m_AssetId; }
			bool hasPersistentAssetId() const noexcept { return m_HasPersistentAssetId; }
			KLS_ASSET_TYPE getType() const noexcept { return m_Type; }

			std::string getName() const
			{
				std::lock_guard<std::mutex> m_Lock(m_NameMutex);
				return m_Name;
			}

			void setName(std::string name)
			{
				std::lock_guard<std::mutex> m_Lock(m_NameMutex);
				m_Name = std::move(name);
			}

			KLS_ASSET_STATUS getStatus() const noexcept
			{
				return m_Status.load(std::memory_order_acquire);
			}

			// True when the asset has complete content a caller may use. An asset being reloaded stays usable
			// because a reload only swaps in new content once it is complete.
			bool isReady() const noexcept
			{
				const KLS_ASSET_STATUS m_CurrentStatus = getStatus();
				return m_CurrentStatus == KLS_ASSET_STATUS::KLSAS_LOADED ||
					(m_CurrentStatus == KLS_ASSET_STATUS::KLSAS_LOADING && getRevision() > 0);
			}

			// True for the placeholder an asset manager hands out while the requested asset is not ready.
			bool isDefault() const noexcept { return m_IsDefault.load(std::memory_order_acquire); }
			void markAsDefault() noexcept { m_IsDefault.store(true, std::memory_order_release); }

			void setStatus(KLS_ASSET_STATUS status) noexcept
			{
				m_Status.store(status, std::memory_order_release);
			}

			// Increases each time new content is published; 0 means nothing has been published yet.
			std::uint64_t getRevision() const noexcept
			{
				return m_Revision.load(std::memory_order_acquire);
			}

			// Call after the new content is fully visible to readers. Returns the new revision.
			std::uint64_t publishRevision() noexcept
			{
				return m_Revision.fetch_add(1, std::memory_order_acq_rel) + 1;
			}

			// Publishes an immutable replacement with a revision newer than its predecessor.
			std::uint64_t publishRevisionAfter(std::uint64_t previousRevision) noexcept
			{
				std::uint64_t current = m_Revision.load(std::memory_order_acquire);
				for (;;)
				{
					const std::uint64_t next = (current > previousRevision ? current : previousRevision) + 1;
					if (m_Revision.compare_exchange_weak(current, next, std::memory_order_acq_rel, std::memory_order_acquire)) return next;
				}
			}
			// Dumps the asset info to the log for debugging. Safe from any thread.
			virtual void dump(const std::string& prestring) const
			{
				KLS_INFO("{} {} '{}'", getUUID(), prestring, getName());
			}
		};


	} // end core
} // end KLS