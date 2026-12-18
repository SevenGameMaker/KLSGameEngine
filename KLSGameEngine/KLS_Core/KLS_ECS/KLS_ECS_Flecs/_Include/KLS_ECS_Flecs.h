#pragma once

#include <KLS_Core/KLS_ECS/_Include/KLS_ECSProvider.h>

#include <flecs.h>

#include <typeindex>
#include <unordered_map>

namespace KLS::core
{
    class KLS_ECS_Flecs final : public KLS_ECSProvider
    {
    public:

    public:
        bool initialize() override;
        bool cleanup() override;
        bool update(double deltaSeconds) override;
        bool createEntity(std::string_view name, std::uint64_t& backendId) override;
        bool destroyEntity(std::uint64_t backendId) override;
        bool isAlive(std::uint64_t backendId) const override;
        bool getEntityName(std::uint64_t backendId, std::string& name) const override;
        bool getEntityComponents(std::uint64_t backendId, std::vector<KLS_ECSComponentInfo>& components) const override;
        bool setComponentField(std::uint64_t backendId, std::string_view componentName,
            std::string_view fieldName, std::uint32_t elementIndex, double value) override;
        bool setComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor, const void* value) override;
        bool getComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor, void* value) const override;
        bool hasComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor) const override;
        bool removeComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor) override;
        bool forEachComponents(std::span<const KLS_ECSComponentDescriptor> components, KLS_ECSProviderVisitor visitor, void* context) override;

    private:
        ecs_entity_t getOrRegisterComponent(const KLS_ECSComponentDescriptor& descriptor) const;

        ecs_world_t* m_World = nullptr;
        mutable std::unordered_map<std::type_index, ecs_entity_t> m_ComponentIds;
        mutable std::unordered_map<ecs_entity_t, KLS_ECSComponentInfo> m_ComponentInfo;
        mutable std::unordered_map<ecs_entity_t, std::vector<KLS_ECSFieldDescriptor>> m_ComponentFields;
        std::unordered_map<const KLS_ECSComponentDescriptor*, ecs_query_t*> m_Queries;
        mutable std::uint64_t m_NextComponentId = 1;
    };
}
