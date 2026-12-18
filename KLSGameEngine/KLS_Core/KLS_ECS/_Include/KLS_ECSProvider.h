#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>

#include <cstddef>
#include <span>
#include <cstdint>
#include <memory>
#include <string_view>
#include <string>
#include <typeindex>

namespace KLS::core
{
    using KLS_ECSProviderVisitor = void(*)(std::uint64_t backendEntity,
        void* const* components, std::size_t componentCount, void* context);
    // Internal provider contract. This header must not be included by application code.
    class KLS_ECSProvider
    {
    public:
        virtual ~KLS_ECSProvider() = default;
        virtual bool initialize() = 0;
        virtual bool cleanup() { return KLS_SUCCESS; }
        virtual bool update(double deltaSeconds) = 0;
        virtual bool createEntity(std::string_view name, std::uint64_t& backendId) = 0;
        virtual bool destroyEntity(std::uint64_t backendId) = 0;
        virtual bool isAlive(std::uint64_t backendId) const = 0;
        virtual bool getEntityName(std::uint64_t backendId, std::string& name) const = 0;
        virtual bool getEntityComponents(std::uint64_t backendId, std::vector<KLS_ECSComponentInfo>& components) const = 0;
        virtual bool setComponentField(std::uint64_t backendId, std::string_view componentName,
            std::string_view fieldName, std::uint32_t elementIndex, double value) = 0;
        virtual bool setComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor,
            const void* value) = 0;
        virtual bool getComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor,
            void* value) const = 0;
        virtual bool hasComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor) const = 0;
        virtual bool removeComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor) = 0;
        virtual bool forEachComponents(std::span<const KLS_ECSComponentDescriptor> components,
            KLS_ECSProviderVisitor visitor, void* context) = 0;

    };

    std::unique_ptr<KLS_ECSProvider> KLS_createECSProvider();
}
