#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>

namespace KLS
{
namespace core
{
	KLS_DerivedAssetManager::KLS_DerivedAssetManager(KLS_AssetManager& assetManager)
		: m_AssetManager(assetManager)
	{
	}

	KLS_DerivedAssetManager::~KLS_DerivedAssetManager()
	{
		cleanup();
	}

	bool KLS_DerivedAssetManager::registerBuilder(std::shared_ptr<KLS_AssetBuilder> builder)
	{
		if (builder == nullptr || builder->getDerivedType() == KLS_ASSET_TYPE::KLSAT_UNKNOWN)
		{
			KLS_ERROR("KLS_DerivedAssetManager cannot register a builder without a derived asset type");
			return false;
		}
		const KLS_ASSET_TYPE type = builder->getDerivedType();
		if (m_Builders.find(type) != m_Builders.end())
		{
			KLS_ERROR("KLS_DerivedAssetManager already has a builder for asset type {}", static_cast<int>(type));
			return false;
		}
		m_Builders.emplace(type, std::move(builder));
		// The default must be ready before any caller can use this type. If the builder cannot make it yet
		// (no GPU device before the first window), it is created as soon as it can, before any build runs.
		if (m_Builders.at(type)->canCreateDefault())
		{
			const std::shared_ptr<KLS_Asset> defaultAsset = getDefault(type);
			if (defaultAsset == nullptr || !defaultAsset->isReady())
			{
				KLS_ERROR("KLS_DerivedAssetManager could not create a ready default for asset type {}", static_cast<int>(type));
				m_Defaults.erase(type);
				m_Builders.erase(type);
				return false;
			}
		}
		return true;
	}

    bool KLS_DerivedAssetManager::updateSources(KLS_ASSET_TYPE type, const KLS_UUID& uuid, std::vector<SourceRef> sources)
    {
        auto found = m_Records.find(uuid);
        if (found == m_Records.end() || found->second.m_Type != type || sources.empty()) return false;
        Record& record = found->second;
        const auto sameSources = [&record, &sources]()
        {
            return record.m_Sources.size() == sources.size() &&
                std::equal(record.m_Sources.begin(), record.m_Sources.end(), sources.begin(),
                    [](const SourceRef& a, const SourceRef& b) { return a.m_Type == b.m_Type && a.m_UUID == b.m_UUID; });
        };
        if (sameSources()) return true;

        for (const SourceRef& source : sources)
        {
            const auto derivedSource = m_Records.find(source.m_UUID);
            const bool exists = derivedSource != m_Records.end()
                ? derivedSource->second.m_Type == source.m_Type
                : m_AssetManager.findAsset(source.m_Type, source.m_UUID) != nullptr;
            if (!exists || source.m_UUID == uuid) return false;

            std::vector<KLS_UUID> pending{ uuid };
            std::unordered_map<KLS_UUID, bool> visited;
            while (!pending.empty())
            {
                const KLS_UUID current = pending.back();
                pending.pop_back();
                if (current == source.m_UUID) return false;
                if (!visited.emplace(current, true).second) continue;
                const auto children = m_Dependents.find(current);
                if (children != m_Dependents.end())
                    pending.insert(pending.end(), children->second.begin(), children->second.end());
            }
        }

        for (const SourceRef& oldSource : record.m_Sources)
        {
            const auto reverse = m_Dependents.find(oldSource.m_UUID);
            if (reverse == m_Dependents.end()) continue;
            auto& entries = reverse->second;
            entries.erase(std::remove(entries.begin(), entries.end(), uuid), entries.end());
            if (entries.empty()) m_Dependents.erase(reverse);
        }
        record.m_Sources = std::move(sources);
        record.m_BuiltRevisions.assign(record.m_Sources.size(), 0);
        record.m_PendingAsset.reset();
        for (const SourceRef& source : record.m_Sources) m_Dependents[source.m_UUID].push_back(uuid);
        record.m_Status = KLS_ASSET_STATUS::KLSAS_LOADING;
        markDirty(uuid);
        return true;
    }

	bool KLS_DerivedAssetManager::requestRebuild(KLS_ASSET_TYPE type, const KLS_UUID& uuid)
	{
		const auto found = m_Records.find(uuid);
		if (found == m_Records.end() || found->second.m_Type != type || found->second.m_Sources.empty()) return false;
		found->second.m_BuiltRevisions.assign(found->second.m_Sources.size(), 0);
		found->second.m_Status = KLS_ASSET_STATUS::KLSAS_LOADING;
		markDirty(uuid);
		return true;
	}

    bool KLS_DerivedAssetManager::release(KLS_ASSET_TYPE type, const KLS_UUID& uuid)
    {
        const auto found = m_Records.find(uuid);
        if (found == m_Records.end() || found->second.m_Type != type) return false;
        const auto dependents = m_Dependents.find(uuid);
        if (dependents != m_Dependents.end() && !dependents->second.empty()) return false;
        for (const SourceRef& source : found->second.m_Sources)
        {
            const auto reverse = m_Dependents.find(source.m_UUID);
            if (reverse == m_Dependents.end()) continue;
            auto& entries = reverse->second;
            entries.erase(std::remove(entries.begin(), entries.end(), uuid), entries.end());
            if (entries.empty()) m_Dependents.erase(reverse);
        }
        m_Dependents.erase(uuid);
        for (auto dirty = m_Dirty.begin(); dirty != m_Dirty.end();)
            if (dirty->second == uuid) dirty = m_Dirty.erase(dirty); else ++dirty;
        found->second.m_Asset.reset();
		m_AssetIds.erase(found->second.m_AssetId);
        m_Records.erase(found);
        return true;
    }

	KLS_AssetId KLS_DerivedAssetManager::getAssetId(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const noexcept
	{
		const auto found = m_Records.find(uuid);
		return found != m_Records.end() && found->second.m_Type == type ? found->second.m_AssetId : KLS_AssetId{};
	}

	std::shared_ptr<KLS_Asset> KLS_DerivedAssetManager::findById(KLS_ASSET_TYPE type, KLS_AssetId id) const
	{
		const auto found = m_AssetIds.find(id);
		if (found == m_AssetIds.end()) return nullptr;
		return find(type, found->second);
	}
	const KLS_Asset* KLS_DerivedAssetManager::resolveSource(const SourceRef& source, std::shared_ptr<KLS_Asset>& keepAlive) const
	{
		const auto derived = m_Records.find(source.m_UUID);
		if (derived != m_Records.end())
		{
			return derived->second.m_Type == source.m_Type ? derived->second.m_Asset.get() : nullptr;
		}
		keepAlive = m_AssetManager.findAsset(source.m_Type, source.m_UUID);
		return keepAlive.get();
	}

	KLS_UUID KLS_DerivedAssetManager::request(KLS_ASSET_TYPE derivedType, std::vector<SourceRef> sources)
	{
		const auto builder = m_Builders.find(derivedType);
		if (builder == m_Builders.end())
		{
			KLS_ERROR("No asset builder is registered for derived asset type {}", static_cast<int>(derivedType));
			return KLS_UUID(0);
		}
		if (sources.empty())
		{
			KLS_ERROR("A derived asset needs at least one source");
			return KLS_UUID(0);
		}
		for (const SourceRef& source : sources)
		{
			const auto derivedSource = m_Records.find(source.m_UUID);
			const bool exists = derivedSource != m_Records.end()
				? derivedSource->second.m_Type == source.m_Type
				: m_AssetManager.findAsset(source.m_Type, source.m_UUID) != nullptr;
			if (!exists)
			{
				KLS_ERROR("Derived asset source {} (type {}) does not exist", source.m_UUID, static_cast<int>(source.m_Type));
				return KLS_UUID(0);
			}
		}

		const auto sameSources = [&sources](const Record& record)
		{
			return record.m_Sources.size() == sources.size() &&
				std::equal(record.m_Sources.begin(), record.m_Sources.end(), sources.begin(),
					[](const SourceRef& a, const SourceRef& b) { return a.m_Type == b.m_Type && a.m_UUID == b.m_UUID; });
		};
		const auto existingDependents = m_Dependents.find(sources.front().m_UUID);
		if (existingDependents != m_Dependents.end())
		{
			for (const KLS_UUID& candidate : existingDependents->second)
			{
				const Record& record = m_Records.at(candidate);
				if (record.m_Type == derivedType && sameSources(record))
				{
					return candidate;
				}
			}
		}

		const KLS_UUID uuid = m_AssetManager.allocateUuid();

		Record record;
		record.m_Type = derivedType;
		record.m_AssetId = KLS_AssetId::generate();
		record.m_Builder = builder->second;
		record.m_Sources = std::move(sources);
		record.m_BuiltRevisions.assign(record.m_Sources.size(), 0);
		record.m_Order = m_NextOrder++;
		record.m_Status = KLS_ASSET_STATUS::KLSAS_LOADING;
		for (const SourceRef& source : record.m_Sources)
		{
			m_Dependents[source.m_UUID].push_back(uuid);
		}
		const KLS_AssetId assetId = record.m_AssetId;
		m_Records.emplace(uuid, std::move(record));
		m_AssetIds.emplace(assetId, uuid);
		markDirty(uuid);
		return uuid;
	}

	std::shared_ptr<KLS_Asset> KLS_DerivedAssetManager::find(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const
	{
		const auto record = m_Records.find(uuid);
		if (record == m_Records.end() || record->second.m_Type != type)
		{
			KLS_WARN("KLS_DerivedAssetManager::find() called for non-existent derived asset {} (type {})", uuid, static_cast<int>(type));
			return nullptr;
		}
		return record->second.m_Asset;
	}

	std::vector<std::string> KLS_DerivedAssetManager::getAssetNames(KLS_ASSET_TYPE type) const
	{
		std::vector<std::string> names;
		for (const auto& entry : m_Records)
		{
			const Record& record = entry.second;
			if (record.m_Type == type && record.m_Asset != nullptr && record.m_Asset->isReady())
			{
				const std::string name = record.m_Asset->getName();
				if (!name.empty()) { names.push_back(name); }
			}
		}
		std::sort(names.begin(), names.end());
		return names;
	}
	KLS_ASSET_STATUS KLS_DerivedAssetManager::getStatus(KLS_ASSET_TYPE type, const KLS_UUID& uuid) const
	{
		const auto record = m_Records.find(uuid);
		if (record == m_Records.end() || record->second.m_Type != type)
		{
			return KLS_ASSET_STATUS::KLSAS_UNLOADED;
		}
		return record->second.m_Status;
	}

	std::shared_ptr<KLS_Asset> KLS_DerivedAssetManager::get(KLS_ASSET_TYPE type, const KLS_UUID& uuid)
	{
		std::shared_ptr<KLS_Asset> asset = find(type, uuid);
		if (asset != nullptr && asset->isReady())
		{
			return asset;
		}
		return getDefault(type);
	}

	std::shared_ptr<KLS_Asset> KLS_DerivedAssetManager::getDefault(KLS_ASSET_TYPE type)
	{
		const auto existing = m_Defaults.find(type);
		if (existing != m_Defaults.end())
		{
			return existing->second;
		}
		const auto builder = m_Builders.find(type);
		if (builder == m_Builders.end() || !builder->second->canCreateDefault())
		{
			return nullptr;
		}

		std::shared_ptr<KLS_Asset> asset = builder->second->createDefault(m_AssetManager.allocateUuid());
		if (asset != nullptr)
		{
			asset->markAsDefault();
		}
		// A failed attempt is remembered (as null) so it is not retried every frame.
		return m_Defaults.emplace(type, std::move(asset)).first->second;
	}

	void KLS_DerivedAssetManager::markDirty(const KLS_UUID& derivedUuid)
	{
		const auto record = m_Records.find(derivedUuid);
		if (record != m_Records.end())
		{
			m_Dirty.emplace(record->second.m_Order, derivedUuid);
		}
	}

	void KLS_DerivedAssetManager::markDependentsDirty(const KLS_UUID& sourceUuid)
	{
		const auto dependents = m_Dependents.find(sourceUuid);
		if (dependents == m_Dependents.end())
		{
			return;
		}
		for (const KLS_UUID& dependent : dependents->second)
		{
			markDirty(dependent);
		}
	}

	bool KLS_DerivedAssetManager::rebuild(const KLS_UUID& derivedUuid, Record& record)
	{
		record.m_BuildPending = false;
		// A removed source means the old result is stale; drop it so get() falls back to the default.
		bool invalidated = false;
		const auto invalidate = [&record, &invalidated]()
		{
            record.m_PendingAsset.reset();
			if (record.m_Asset != nullptr)
			{
				record.m_Asset.reset();
				invalidated = true;
			}
			record.m_BuiltRevisions.assign(record.m_Sources.size(), 0);
			record.m_Status = KLS_ASSET_STATUS::KLSAS_LOADING;
		};
		if (record.m_Invalidate)
		{
			record.m_Invalidate = false;
			invalidate();
		}

		std::vector<const KLS_Asset*> sources;
		std::vector<std::shared_ptr<KLS_Asset>> keepAlive;
		std::vector<std::uint64_t> revisions;
		sources.reserve(record.m_Sources.size());
		keepAlive.reserve(record.m_Sources.size());
		revisions.reserve(record.m_Sources.size());
		for (const SourceRef& ref : record.m_Sources)
		{
			std::shared_ptr<KLS_Asset>& held = keepAlive.emplace_back();
			const KLS_Asset* source = resolveSource(ref, held);
			if (source == nullptr)
			{
				invalidate();
				return invalidated;
			}
			// An unfinished source reports again when it is published, which marks this record dirty then.
			if (source->getStatus() != KLS_ASSET_STATUS::KLSAS_LOADED || source->getRevision() == 0)
			{
				// A source that failed before it ever produced content cannot be built from.
				if (source->getStatus() == KLS_ASSET_STATUS::KLSAS_FAILED && source->getRevision() == 0)
				{
					record.m_Status = KLS_ASSET_STATUS::KLSAS_FAILED;
				}
				return invalidated;
			}
			sources.push_back(source);
			revisions.push_back(source->getRevision());
		}
		if (revisions == record.m_BuiltRevisions)
		{
			return invalidated;
		}

        const std::uint64_t previousDerivedRevision = record.m_Asset != nullptr ? record.m_Asset->getRevision() : 0;
        std::shared_ptr<KLS_Asset> candidate = std::move(record.m_PendingAsset);
		const KLS_ASSET_BUILD_RESULT buildResult = record.m_Builder->buildResult(derivedUuid,
            std::span<const KLS_Asset* const>(sources), candidate);
		if (buildResult == KLS_ASSET_BUILD_RESULT::PENDING)
		{
            record.m_PendingAsset = std::move(candidate);
			record.m_BuildPending = true;
			record.m_Status = KLS_ASSET_STATUS::KLSAS_LOADING;
			return invalidated;
		}
		if (buildResult == KLS_ASSET_BUILD_RESULT::FAILED)
		{
            candidate.reset();
			KLS_ERROR("Building derived asset {} (type {}) failed", derivedUuid, static_cast<int>(record.m_Type));
			record.m_Status = KLS_ASSET_STATUS::KLSAS_FAILED;
			return invalidated;
		}
		if (candidate == nullptr || candidate == record.m_Asset || candidate->getUUID() != derivedUuid ||
			candidate->getType() != record.m_Type || !candidate->isReady())
		{
			candidate.reset();
			KLS_ERROR("Builder for derived asset {} (type {}) reported success without a ready matching asset", derivedUuid, static_cast<int>(record.m_Type));
			record.m_Status = KLS_ASSET_STATUS::KLSAS_FAILED;
			return invalidated;
		}
		record.m_Status = KLS_ASSET_STATUS::KLSAS_LOADED;
		record.m_BuiltRevisions = std::move(revisions);
        if (candidate->getName().empty() && !sources.empty())
		{
            candidate->setName(sources.front()->getName());
		}
		candidate->publishRevisionAfter(previousDerivedRevision);
		record.m_Asset = std::move(candidate);
		return true;
	}

	void KLS_DerivedAssetManager::update()
	{
		// Defaults that could not be created at registration appear here as soon as their builder can make them.
		for (const auto& builder : m_Builders)
		{
			getDefault(builder.first);
		}

		m_Events.clear();
		m_AssetManager.drainPublishedAssets(m_Events);
		for (const KLS_AssetEvent& event : m_Events)
		{
			if (event.m_Removed)
			{
				const auto dependents = m_Dependents.find(event.m_UUID);
				if (dependents != m_Dependents.end())
				{
					for (const KLS_UUID& dependent : dependents->second)
					{
						const auto record = m_Records.find(dependent);
						if (record != m_Records.end()) { record->second.m_Invalidate = true; }
					}
				}
			}
			markDependentsDirty(event.m_UUID);
		}

		std::vector<KLS_UUID> pendingBuilds;
		while (!m_Dirty.empty())
		{
			const auto first = std::find_if(m_Dirty.begin(), m_Dirty.end(), [this](const auto& pending)
			{
				const auto record = m_Records.find(pending.second);
				return record == m_Records.end() || record->second.m_Builder->canBuild();
			});
			// Keep GPU work queued until its backend has a device. CPU loading can finish before
			// the first render window selects the device, so unavailable builds must not be consumed.
			if (first == m_Dirty.end()) { break; }

			const KLS_UUID uuid = first->second;
			m_Dirty.erase(first);

			const auto record = m_Records.find(uuid);
			if (record != m_Records.end())
			{
				if (rebuild(uuid, record->second))
				{
					// Anything built from this asset sees new content, and was created after it, so it runs later in this loop.
					markDependentsDirty(uuid);
				}
				else if (record->second.m_BuildPending)
				{
					pendingBuilds.emplace_back(uuid);
				}
			}
		}
		for (const KLS_UUID& pending : pendingBuilds)
		{
			const auto record = m_Records.find(pending);
			if (record != m_Records.end()) { m_Dirty[record->second.m_Order] = pending; }
		}
	}

	bool KLS_DerivedAssetManager::cleanup()
	{
		m_Dirty.clear();
		// Newest first, so an asset is destroyed before the assets it was built from.
		std::vector<std::pair<std::uint64_t, KLS_UUID>> order;
		order.reserve(m_Records.size());
		for (const auto& entry : m_Records)
		{
			order.emplace_back(entry.second.m_Order, entry.first);
		}
		std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
		for (const auto& entry : order)
		{
			m_Records.at(entry.second).m_Asset.reset();
		}
		m_Records.clear();
		m_AssetIds.clear();
		// Defaults hold driver resources too, so they go before the driver does.
		m_Defaults.clear();
		m_Dependents.clear();
		m_Events.clear();
		return KLS_FAILURE;
	}
}
}






