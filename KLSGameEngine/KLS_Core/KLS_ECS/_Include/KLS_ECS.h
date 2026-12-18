#pragma once

#include <cstddef>
#include <array>
#include <cstdint>
#include <functional>
#include <mutex>
#include <span>
#include <memory>
#include <cstring>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <string>
#include <vector>

namespace KLS::core
{
    class KLS_ECSWorld;

    // Opaque, world-instance-scoped entity identity. The value is stable until the entity is
    // destroyed or its world is cleaned up; recreated worlds receive a new identity, and a
    // recycled slot receives a new generation so stale handles remain invalid.
    class KLS_Entity final
    {
    public:
        KLS_Entity() = default;
        bool isValid() const noexcept { return m_WorldId != 0 && m_Slot != InvalidSlot && m_Generation != 0; }
        explicit operator bool() const noexcept { return isValid(); }
        friend bool operator==(const KLS_Entity&, const KLS_Entity&) = default;

        std::uint64_t getWorldId() const noexcept { return m_WorldId; }
		std::uint64_t getBackendId() const noexcept { return m_BackendId; }

    private:
        static constexpr std::uint32_t InvalidSlot = UINT32_MAX;
        KLS_Entity(std::uint64_t worldId, std::uint32_t slot, std::uint32_t generation, std::uint64_t backendId) noexcept
            : m_WorldId(worldId), m_Slot(slot), m_Generation(generation), m_BackendId(backendId) {}

        std::uint64_t m_WorldId = 0;
        std::uint64_t m_BackendId = 0;
        std::uint32_t m_Slot = InvalidSlot;
        std::uint32_t m_Generation = 0;
        friend class KLS_ECSWorld;
        friend struct KLS_EntityHash;
    };

    // Hashes opaque entity identity for backend-neutral frame-local lookup tables.
    struct KLS_EntityHash final
    {
        std::size_t operator()(const KLS_Entity& entity) const noexcept
        {
            std::size_t seed = std::hash<std::uint64_t>{}(entity.m_WorldId);
            seed ^= std::hash<std::uint32_t>{}(entity.m_Slot) + 0x9e3779b9u + (seed << 6) + (seed >> 2);
            seed ^= std::hash<std::uint32_t>{}(entity.m_Generation) + 0x9e3779b9u + (seed << 6) + (seed >> 2);
            return seed;
        }
    };

    enum class KLS_ECSFieldKind : std::uint8_t { Float32, UInt32, UInt64 };

    struct KLS_ECSFieldDescriptor final
    {
        std::string_view m_Name;
        KLS_ECSFieldKind m_Kind;
        std::size_t m_Offset;
        std::uint32_t m_Count = 1;
        bool m_Normalize = false;
        bool m_EditorVisible = true;
        bool m_Persisted = true;
    };

    template<typename T>
    struct KLS_ECSComponentReflection
    {
        static constexpr std::span<const KLS_ECSFieldDescriptor> fields() noexcept { return {}; }
        static constexpr std::string_view name() noexcept { return {}; }
        static constexpr std::uint32_t version() noexcept { return 0; }
    };

    // A non-empty stable name and nonzero version opt a trivially copyable component into
    // generic editor reflection and persistence. Persisted field descriptors are the wire schema.

    struct KLS_ECSFieldInfo final
    {
        std::string m_Name;
        KLS_ECSFieldKind m_Kind = KLS_ECSFieldKind::Float32;
        std::vector<std::string> m_Values;
    };

    // Backend-neutral metadata used by the templated ECS bridge and editor inspector.
    struct KLS_ECSComponentDescriptor final
    {
        std::type_index m_Type;
        std::size_t m_Size;
        std::size_t m_Alignment;
        std::string_view m_Name;
        std::span<const KLS_ECSFieldDescriptor> m_Fields;
        std::string_view m_ReflectionName;
        std::uint32_t m_ReflectionVersion = 0;
    };

    // Runtime component inventory for editor/debug tooling. Names are owned snapshots;
    // component types without reflected member metadata are still discoverable.
    struct KLS_ECSComponentInfo final
    {
        std::string m_Name;
        bool m_HasReflection = false;
        std::vector<KLS_ECSFieldInfo> m_Fields;
        std::string m_ReflectionName;
        std::uint32_t m_ReflectionVersion = 0;
    };

    struct KLS_ECSComponentStorage final
    {
        std::string m_Name;
        std::uint32_t m_Version = 0;
        std::vector<KLS_ECSFieldDescriptor> m_Fields;
        std::vector<std::byte> m_Data;
    };

    using KLS_ECSComponentVisitor = void(*)(KLS_Entity entity,
        void* const* components, std::size_t componentCount, void* context);

    // KLS-facing scene world. ECS implementation types stay behind this class boundary.
    class KLS_ECSWorld final
    {
    public:
        KLS_ECSWorld();
        ~KLS_ECSWorld();
        KLS_ECSWorld(const KLS_ECSWorld&) = delete;
        KLS_ECSWorld& operator=(const KLS_ECSWorld&) = delete;
        KLS_ECSWorld(KLS_ECSWorld&&) = delete;
        KLS_ECSWorld& operator=(KLS_ECSWorld&&) = delete;

        void initialize();
        bool create();
        bool cleanup();
        bool update(double deltaSeconds);
        bool isInitialized() const noexcept;

        KLS_Entity createEntity(std::string_view name = {});
        template<typename... TComponents>
        KLS_Entity createEntityWithComponents(const std::string& name, const TComponents&... components)
        {
            KLS_Entity entity = createEntity(name);

            if (!entity.isValid()) return {};

            if (!(setComponent(entity, components) && ...))
            {
                destroyEntity(entity);
                return {};
            }

            return entity;
        }

        bool destroyEntity(KLS_Entity entity);
        bool isAlive(KLS_Entity entity) const;
        std::size_t getEntityCount() const noexcept;
        // Main-thread snapshot in stable slot order; handles can become stale after world mutations.
        std::vector<KLS_Entity> getEntities() const;
        // Returns false for stale or unnamed entities and clears name on failure.
        bool getEntityName(KLS_Entity entity, std::string& name) const;
        // Main-thread snapshot of registered KLS components currently attached to entity.
        std::vector<KLS_ECSComponentInfo> getEntityComponents(KLS_Entity entity) const;
        // Versioned reflection snapshots use stable wire names and reflected numeric fields only.
        bool getReflectedComponentStorage(KLS_Entity entity, std::string_view name,
            KLS_ECSComponentStorage& storage) const;
        bool initializeReflectedComponentStorage(std::string_view name,
            KLS_ECSComponentStorage& storage) const;
        bool setReflectedComponentStorage(KLS_Entity entity, const KLS_ECSComponentStorage& storage);
        // Register a game's stable reflected schema before loading files that may contain it,
        // including when no entity with that component exists yet in the current world.
        template<typename T>
        static bool registerReflectedComponentSchema()
        {
            static_assert(std::is_trivially_copyable_v<T>, "KLS ECS components must be trivially copyable");
            const auto descriptor = getComponentDescriptor<T>();
            if (descriptor.m_ReflectionName.empty() || descriptor.m_ReflectionVersion == 0 ||
                !std::is_nothrow_default_constructible_v<T>) { return false; }
            return registerComponentType<T>();
        }
        // Writes one reflected numeric field element. UInt64 fields are intentionally read-only.
        bool setEntityComponentField(KLS_Entity entity, std::string_view componentName,
            std::string_view fieldName, std::uint32_t elementIndex, double value);

        // Initial component contract: values must be trivially copyable. These operations
        // are main-thread-only; workers will use a deferred command API in a later milestone.
        template<typename T>
        bool setComponent(KLS_Entity entity, const T& value)
        {
            static_assert(std::is_trivially_copyable_v<T>, "KLS ECS components must be trivially copyable");
            if (!registerComponentType<T>()) { return false; }
            return setComponentData(entity, getComponentDescriptor<T>(), &value);
        }

        template<typename T>
        bool getComponent(KLS_Entity entity, T& value) const
        {
            static_assert(std::is_trivially_copyable_v<T>, "KLS ECS components must be trivially copyable");
            if (!registerComponentType<T>()) { return false; }
            return getComponentData(entity, getComponentDescriptor<T>(), &value);
        }

        template<typename T>
        bool hasComponent(KLS_Entity entity) const
        {
            static_assert(std::is_trivially_copyable_v<T>, "KLS ECS components must be trivially copyable");
            if (!registerComponentType<T>()) { return false; }
            return hasComponentData(entity, getComponentDescriptor<T>());
        }

        template<typename T>
        bool removeComponent(KLS_Entity entity)
        {
            static_assert(std::is_trivially_copyable_v<T>, "KLS ECS components must be trivially copyable");
            if (!registerComponentType<T>()) { return false; }
            return removeComponentData(entity, getComponentDescriptor<T>());
        }

        // Visits entities containing every listed component. The visitor runs synchronously
        // on the calling thread; do not structurally mutate the world during iteration.
        template<typename... Components, typename Visitor>
        bool forEach(Visitor&& visitor)
        {
            static_assert(sizeof...(Components) > 0, "An ECS query needs at least one component");
            static_assert((std::is_trivially_copyable_v<Components> && ...), "KLS ECS components must be trivially copyable");
            if (!(registerComponentType<Components>() && ...)) { return false; }
            using VisitorType = std::remove_reference_t<Visitor>;
            const auto& descriptors = getComponentDescriptors<Components...>();
            return forEachData(descriptors, &invokeForEach<VisitorType, Components...>,
                static_cast<void*>(std::addressof(visitor)));
        }

    private:
        struct RegisteredComponentType final
        {
            KLS_ECSComponentDescriptor m_Descriptor;
            void (*m_InitializeDefault)(void*) = nullptr;
        };
        struct ComponentTypeRegistry final
        {
            std::mutex m_Mutex;
            std::unordered_map<std::type_index, RegisteredComponentType> m_ByType;
            std::unordered_map<std::string, std::type_index> m_ByReflectionName;
        };
        static ComponentTypeRegistry& componentTypeRegistry()
        {
            static ComponentTypeRegistry registry;
            return registry;
        }
        template<typename T>
        static bool registerComponentType()
        {
            const auto descriptor = getComponentDescriptor<T>();
            if ((descriptor.m_ReflectionName.empty()) != (descriptor.m_ReflectionVersion == 0)) { return false; }
            auto& registry = componentTypeRegistry();
            std::lock_guard<std::mutex> lock(registry.m_Mutex);
            const auto found = registry.m_ByType.find(descriptor.m_Type);
            if (found != registry.m_ByType.end()) { return true; }
            if (!descriptor.m_ReflectionName.empty())
            {
                const auto named = registry.m_ByReflectionName.find(std::string(descriptor.m_ReflectionName));
                if (named != registry.m_ByReflectionName.end() && named->second != descriptor.m_Type) { return false; }
            }
            void (*initializeDefault)(void*) = nullptr;
            if constexpr (std::is_nothrow_default_constructible_v<T>)
            {
                initializeDefault = +[](void* destination)
                {
                    T value{};
                    std::memcpy(destination, &value, sizeof(T));
                };
            }
            registry.m_ByType.emplace(descriptor.m_Type, RegisteredComponentType{ descriptor, initializeDefault });
            if (!descriptor.m_ReflectionName.empty())
                registry.m_ByReflectionName.emplace(std::string(descriptor.m_ReflectionName), descriptor.m_Type);
            return true;
        }
        bool setComponentData(KLS_Entity, const KLS_ECSComponentDescriptor&, const void*);
        bool getComponentData(KLS_Entity, const KLS_ECSComponentDescriptor&, void*) const;
        bool hasComponentData(KLS_Entity, const KLS_ECSComponentDescriptor&) const;
        bool removeComponentData(KLS_Entity, const KLS_ECSComponentDescriptor&);
        bool forEachData(std::span<const KLS_ECSComponentDescriptor>, KLS_ECSComponentVisitor, void*);

        template<typename... Components>
        static const std::array<KLS_ECSComponentDescriptor, sizeof...(Components)>& getComponentDescriptors()
        {
            static const std::array<KLS_ECSComponentDescriptor, sizeof...(Components)> descriptors{
                KLS_ECSComponentDescriptor{ std::type_index(typeid(Components)), sizeof(Components),
                    alignof(Components), typeid(Components).name(), KLS_ECSComponentReflection<Components>::fields(),
                    KLS_ECSComponentReflection<Components>::name(), KLS_ECSComponentReflection<Components>::version() }...
            };
            return descriptors;
        }

        template<typename T>
        static KLS_ECSComponentDescriptor getComponentDescriptor()
        {
            return { std::type_index(typeid(T)), sizeof(T), alignof(T), typeid(T).name(),
                KLS_ECSComponentReflection<T>::fields(), KLS_ECSComponentReflection<T>::name(),
                KLS_ECSComponentReflection<T>::version() };
        }

        template<typename Visitor, typename... Components>
        static void invokeForEach(KLS_Entity entity, void* const* components, std::size_t count, void* context)
        {
            if (components == nullptr || count != sizeof...(Components) || context == nullptr) { return; }
            auto& visitor = *static_cast<Visitor*>(context);
            invokeForEachImpl<Visitor, Components...>(visitor, entity, components,
                std::index_sequence_for<Components...>{});
        }

        template<typename Visitor, typename... Components, std::size_t... Indices>
        static void invokeForEachImpl(Visitor& visitor, KLS_Entity entity, void* const* components,
            std::index_sequence<Indices...>)
        {
            if (((components[Indices] == nullptr) || ...)) { return; }
            std::invoke(visitor, entity, *static_cast<Components*>(components[Indices])...);
        }

        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };

}
