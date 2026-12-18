#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSProvider.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_UUID.h>
#include <atomic>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>

namespace KLS::core
{
    namespace
    {
        std::atomic<std::uint64_t> g_NextWorldId{ 1 };

        std::uint64_t allocateWorldId() noexcept
        {
            std::uint64_t worldId = 0;
            while (worldId == 0)
            {
                worldId = g_NextWorldId.fetch_add(1, std::memory_order_relaxed);
            }
            return worldId;
        }
    }

    struct KLS_ECSWorld::Impl
    {
        struct EntitySlot
        {
            std::uint64_t m_BackendId = 0;
            std::uint32_t m_Generation = 1;
            bool m_Alive = false;
        };

        std::unique_ptr<KLS_ECSProvider> m_Provider;
        std::vector<EntitySlot> m_Entities;
        std::vector<std::uint32_t> m_FreeSlots;
        std::unordered_map<std::uint64_t, std::uint32_t> m_BackendToSlot;
        std::size_t m_EntityCount = 0;
        std::uint64_t m_WorldId = 0;
        bool m_Initialized = false;

    };

    KLS_ECSWorld::KLS_ECSWorld() : m_Impl(std::make_unique<Impl>()) {}
    KLS_ECSWorld::~KLS_ECSWorld() { cleanup(); }

    void KLS_ECSWorld::initialize()
    {
    }

    bool KLS_ECSWorld::create()
    {
        if (m_Impl->m_Initialized) { return true; }
        m_Impl->m_Provider = KLS_createECSProvider();
        if (m_Impl->m_Provider == nullptr || !m_Impl->m_Provider->initialize())
        {
            KLS_ERROR("Failed to initialize the configured ECS provider");
            m_Impl->m_Provider.reset();
            return false;
        }
        m_Impl->m_Entities.clear();
        m_Impl->m_FreeSlots.clear();
        m_Impl->m_BackendToSlot.clear();
        m_Impl->m_EntityCount = 0;
        m_Impl->m_WorldId = allocateWorldId();
        m_Impl->m_Initialized = true;
        return KLS_SUCCESS;
    }

    bool KLS_ECSWorld::cleanup()
    {
        if (m_Impl == nullptr) { return KLS_FAILURE; }
        bool cleanupSucceeded = true;
        if (m_Impl->m_Provider != nullptr)
        {
            cleanupSucceeded = m_Impl->m_Provider->cleanup();
            m_Impl->m_Provider.reset();
        }
        m_Impl->m_Entities.clear();
        m_Impl->m_FreeSlots.clear();
        m_Impl->m_BackendToSlot.clear();
        m_Impl->m_EntityCount = 0;
        m_Impl->m_Initialized = false;
        return cleanupSucceeded;
    }

    bool KLS_ECSWorld::update(double deltaSeconds)
    {
        if (!m_Impl->m_Initialized || m_Impl->m_Provider == nullptr || !std::isfinite(deltaSeconds)) { return false; }
        return m_Impl->m_Provider->update(std::max(0.0, deltaSeconds));
    }

    bool KLS_ECSWorld::isInitialized() const noexcept { return m_Impl != nullptr && m_Impl->m_Initialized; }

    KLS_Entity KLS_ECSWorld::createEntity(std::string_view name)
    {
        if (!m_Impl->m_Initialized || m_Impl->m_Provider == nullptr) { return {}; }

        std::uint32_t slotIndex = 0;
        if (!m_Impl->m_FreeSlots.empty())
        {
            slotIndex = m_Impl->m_FreeSlots.back();
            m_Impl->m_FreeSlots.pop_back();
        }
        else
        {
            if (m_Impl->m_Entities.size() >= KLS_Entity::InvalidSlot) { return {}; }
            slotIndex = static_cast<std::uint32_t>(m_Impl->m_Entities.size());
            m_Impl->m_Entities.emplace_back();
        }

        std::uint64_t backendId = 0;
        if (!m_Impl->m_Provider->createEntity(name, backendId) || backendId == 0)
        {
            m_Impl->m_FreeSlots.push_back(slotIndex);
            return {};
        }

        auto& slot = m_Impl->m_Entities[slotIndex];
        slot.m_BackendId = backendId;
        slot.m_Alive = true;
        m_Impl->m_BackendToSlot.emplace(backendId, slotIndex);
        ++m_Impl->m_EntityCount;
        return KLS_Entity(m_Impl->m_WorldId, slotIndex, slot.m_Generation, backendId);
    }

    bool KLS_ECSWorld::destroyEntity(KLS_Entity entity)
    {
        if (!m_Impl->m_Initialized || entity.m_WorldId != m_Impl->m_WorldId || entity.m_Slot >= m_Impl->m_Entities.size()) { return false; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        if (!slot.m_Alive || slot.m_Generation != entity.m_Generation) { return false; }
        auto& mutableSlot = m_Impl->m_Entities[entity.m_Slot];
        if (!m_Impl->m_Provider->destroyEntity(mutableSlot.m_BackendId)) { return false; }
        m_Impl->m_BackendToSlot.erase(mutableSlot.m_BackendId);
        mutableSlot.m_BackendId = 0;
        mutableSlot.m_Alive = false;
        --m_Impl->m_EntityCount;
        if (mutableSlot.m_Generation != std::numeric_limits<std::uint32_t>::max())
        {
            ++mutableSlot.m_Generation;
            m_Impl->m_FreeSlots.push_back(entity.m_Slot);
        }
        return true;
    }

    bool KLS_ECSWorld::isAlive(KLS_Entity entity) const
    {
        if (!m_Impl->m_Initialized || entity.m_WorldId != m_Impl->m_WorldId || entity.m_Slot >= m_Impl->m_Entities.size()) { return false; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        return slot.m_Alive && slot.m_Generation == entity.m_Generation &&
            m_Impl->m_Provider->isAlive(slot.m_BackendId);
    }

    std::size_t KLS_ECSWorld::getEntityCount() const noexcept
    {
        return m_Impl->m_Initialized ? m_Impl->m_EntityCount : 0;
    }

    std::vector<KLS_Entity> KLS_ECSWorld::getEntities() const
    {
        std::vector<KLS_Entity> entities;
        if (!m_Impl->m_Initialized) { return entities; }
        entities.reserve(m_Impl->m_EntityCount);
        for (std::size_t index = 0; index < m_Impl->m_Entities.size(); ++index)
        {
            const auto& slot = m_Impl->m_Entities[index];
            if (slot.m_Alive)
                entities.push_back(KLS_Entity(m_Impl->m_WorldId, static_cast<std::uint32_t>(index), slot.m_Generation, slot.m_BackendId));
        }
        return entities;
    }

    bool KLS_ECSWorld::getEntityName(KLS_Entity entity, std::string& name) const
    {
        name.clear();
        if (!isAlive(entity)) { return false; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        return m_Impl->m_Provider->getEntityName(slot.m_BackendId, name);
    }

    std::vector<KLS_ECSComponentInfo> KLS_ECSWorld::getEntityComponents(KLS_Entity entity) const
    {
        std::vector<KLS_ECSComponentInfo> components;
        if (!isAlive(entity)) { return components; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        if (!m_Impl->m_Provider->getEntityComponents(slot.m_BackendId, components)) components.clear();
        return components;
    }

    bool KLS_ECSWorld::getReflectedComponentStorage(KLS_Entity entity, std::string_view name,
        KLS_ECSComponentStorage& storage) const
    {
        storage = {};
        if (!isAlive(entity) || name.empty()) { return false; }
        std::optional<RegisteredComponentType> registered;
        auto& registry = componentTypeRegistry();
        {
            std::lock_guard<std::mutex> lock(registry.m_Mutex);
            const auto named = registry.m_ByReflectionName.find(std::string(name));
            if (named == registry.m_ByReflectionName.end()) { return false; }
            const auto found = registry.m_ByType.find(named->second);
            if (found == registry.m_ByType.end()) { return false; }
            registered = found->second;
        }
        const auto& descriptor = registered->m_Descriptor;
        if (descriptor.m_ReflectionVersion == 0 || descriptor.m_ReflectionName != name ||
            registered->m_InitializeDefault == nullptr) { return false; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        storage = {};
        storage.m_Name.assign(name);
        storage.m_Version = descriptor.m_ReflectionVersion;
        storage.m_Fields.assign(descriptor.m_Fields.begin(), descriptor.m_Fields.end());
        storage.m_Data.resize(descriptor.m_Size);
        if (!m_Impl->m_Provider->getComponent(slot.m_BackendId, descriptor, storage.m_Data.data()))
        {
            storage = {};
            return false;
        }
        return true;
    }

    bool KLS_ECSWorld::initializeReflectedComponentStorage(std::string_view name,
        KLS_ECSComponentStorage& storage) const
    {
        storage = {};
        if (name.empty()) { return false; }
        std::optional<RegisteredComponentType> registered;
        auto& registry = componentTypeRegistry();
        {
            std::lock_guard<std::mutex> lock(registry.m_Mutex);
            const auto named = registry.m_ByReflectionName.find(std::string(name));
            if (named == registry.m_ByReflectionName.end()) { return false; }
            const auto found = registry.m_ByType.find(named->second);
            if (found == registry.m_ByType.end()) { return false; }
            registered = found->second;
        }
        const auto& descriptor = registered->m_Descriptor;
        if (descriptor.m_ReflectionVersion == 0 || descriptor.m_ReflectionName != name ||
            registered->m_InitializeDefault == nullptr) { return false; }
        storage = {};
        storage.m_Name.assign(name);
        storage.m_Version = descriptor.m_ReflectionVersion;
        storage.m_Fields.assign(descriptor.m_Fields.begin(), descriptor.m_Fields.end());
        storage.m_Data.resize(descriptor.m_Size);
        registered->m_InitializeDefault(storage.m_Data.data());
        return true;
    }

    bool KLS_ECSWorld::setReflectedComponentStorage(KLS_Entity entity, const KLS_ECSComponentStorage& storage)
    {
        if (!isAlive(entity) || storage.m_Name.empty()) { return false; }
        std::optional<RegisteredComponentType> registered;
        auto& registry = componentTypeRegistry();
        {
            std::lock_guard<std::mutex> lock(registry.m_Mutex);
            const auto named = registry.m_ByReflectionName.find(storage.m_Name);
            if (named == registry.m_ByReflectionName.end()) { return false; }
            const auto found = registry.m_ByType.find(named->second);
            if (found == registry.m_ByType.end()) { return false; }
            registered = found->second;
        }
        const auto& descriptor = registered->m_Descriptor;
        if (storage.m_Version != descriptor.m_ReflectionVersion || storage.m_Data.size() != descriptor.m_Size ||
            storage.m_Fields.size() != descriptor.m_Fields.size()) { return false; }
        for (std::size_t index = 0; index < descriptor.m_Fields.size(); ++index)
        {
            const auto& expected = descriptor.m_Fields[index];
            const auto& supplied = storage.m_Fields[index];
            if (supplied.m_Name != expected.m_Name || supplied.m_Kind != expected.m_Kind ||
                supplied.m_Offset != expected.m_Offset || supplied.m_Count != expected.m_Count ||
                supplied.m_Normalize != expected.m_Normalize || supplied.m_EditorVisible != expected.m_EditorVisible ||
                supplied.m_Persisted != expected.m_Persisted) { return false; }
        }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        return m_Impl->m_Provider->setComponent(slot.m_BackendId, descriptor, storage.m_Data.data());
    }

    bool KLS_ECSWorld::setEntityComponentField(KLS_Entity entity, std::string_view componentName,
        std::string_view fieldName, std::uint32_t elementIndex, double value)
    {
        if (!isAlive(entity) || componentName.empty() || fieldName.empty() || !std::isfinite(value)) return false;
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        return m_Impl->m_Provider->setComponentField(slot.m_BackendId, componentName, fieldName, elementIndex, value);
    }

    bool KLS_ECSWorld::setComponentData(KLS_Entity entity, const KLS_ECSComponentDescriptor& descriptor, const void* value)
    {
        if (value == nullptr || !isAlive(entity)) { return false; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        return m_Impl->m_Provider->setComponent(slot.m_BackendId, descriptor, value);
    }

    bool KLS_ECSWorld::getComponentData(KLS_Entity entity, const KLS_ECSComponentDescriptor& descriptor, void* value) const
    {
        if (value == nullptr || !isAlive(entity)) { return false; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        return m_Impl->m_Provider->getComponent(slot.m_BackendId, descriptor, value);
    }

    bool KLS_ECSWorld::hasComponentData(KLS_Entity entity, const KLS_ECSComponentDescriptor& descriptor) const
    {
        if (!isAlive(entity)) { return false; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        return m_Impl->m_Provider->hasComponent(slot.m_BackendId, descriptor);
    }

    bool KLS_ECSWorld::removeComponentData(KLS_Entity entity, const KLS_ECSComponentDescriptor& descriptor)
    {
        if (!isAlive(entity)) { return false; }
        const auto& slot = m_Impl->m_Entities[entity.m_Slot];
        return m_Impl->m_Provider->removeComponent(slot.m_BackendId, descriptor);
    }

    bool KLS_ECSWorld::forEachData(std::span<const KLS_ECSComponentDescriptor> components,
        KLS_ECSComponentVisitor visitor, void* context)
    {
        if (!m_Impl->m_Initialized || m_Impl->m_Provider == nullptr || components.empty() || visitor == nullptr) { return false; }
        struct VisitContext
        {
            Impl* m_Impl;
            KLS_ECSComponentVisitor m_Visitor;
            void* m_Context;
        } visitContext{ m_Impl.get(), visitor, context };

        const auto visit = [](std::uint64_t backendEntity, void* const* values, std::size_t count, void* opaque)
        {
            auto& state = *static_cast<VisitContext*>(opaque);
            const auto found = state.m_Impl->m_BackendToSlot.find(backendEntity);
            if (found == state.m_Impl->m_BackendToSlot.end()) { return; }
            const std::uint32_t slotIndex = found->second;
            if (slotIndex >= state.m_Impl->m_Entities.size()) { return; }
            const auto& slot = state.m_Impl->m_Entities[slotIndex];
            if (!slot.m_Alive || slot.m_BackendId != backendEntity) { return; }
            const KLS_Entity entity(state.m_Impl->m_WorldId, slotIndex, slot.m_Generation, slot.m_BackendId);
            // Route through the stable KLS handle instead of exposing the provider entity id.
            state.m_Visitor(entity, values, count, state.m_Context);
        };
        return m_Impl->m_Provider->forEachComponents(components, visit, &visitContext);
    }
}
