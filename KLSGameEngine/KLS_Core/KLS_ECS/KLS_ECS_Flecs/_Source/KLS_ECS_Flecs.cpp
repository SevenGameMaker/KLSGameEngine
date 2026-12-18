#include <KLS_Core/KLS_ECS/KLS_ECS_Flecs/_Include/KLS_ECS_Flecs.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <string>

namespace KLS::core
{
    bool KLS_ECS_Flecs::initialize()
    {
        if (m_World != nullptr) { return true; }
        m_World = ecs_init();
        if (m_World == nullptr)
        {
            KLS_ERROR("Flecs failed to create its ECS world");
            return false;
        }
        ECS_IMPORT(m_World, FlecsMeta);

        KLS_TRACE("Initialized private Flecs ECS provider");
        return true;
    }

    bool KLS_ECS_Flecs::cleanup()
    {
        if (m_World == nullptr) { return KLS_ECSProvider::cleanup(); }
        for (auto& [signature, query] : m_Queries)
        {
            if (query != nullptr) { ecs_query_fini(query); }
        }
        m_Queries.clear();
        const int result = ecs_fini(m_World);
        m_World = nullptr;
        m_ComponentIds.clear();
        m_ComponentInfo.clear();
        m_ComponentFields.clear();
        m_NextComponentId = 1;
        if (result != 0)
        {
            KLS_ERROR("Flecs ECS world cleanup returned {}", result);
            return false;
        }
        KLS_TRACE("Cleaned up private Flecs ECS provider");
        return true;
    }

    bool KLS_ECS_Flecs::update(double deltaSeconds)
    {
        if (m_World == nullptr) { return false; }
        return ecs_progress(m_World, static_cast<ecs_ftime_t>(deltaSeconds));
    }

    bool KLS_ECS_Flecs::createEntity(std::string_view name, std::uint64_t& backendId)
    {
        backendId = 0;
        if (m_World == nullptr) { return false; }
        const ecs_entity_t entity = ecs_new(m_World);
        if (entity == 0) { return false; }
        if (!name.empty())
        {
            const std::string ownedName(name);
            if (ecs_set_name(m_World, entity, ownedName.c_str()) == 0)
            {
                ecs_delete(m_World, entity);
                return false;
            }
        }
        backendId = static_cast<std::uint64_t>(entity);
        return true;
    }

    bool KLS_ECS_Flecs::destroyEntity(std::uint64_t backendId)
    {
        if (m_World == nullptr || backendId == 0 || !ecs_is_alive(m_World, static_cast<ecs_entity_t>(backendId))) { return false; }
        ecs_delete(m_World, static_cast<ecs_entity_t>(backendId));
        return true;
    }

    bool KLS_ECS_Flecs::isAlive(std::uint64_t backendId) const
    {
        return m_World != nullptr && backendId != 0 && ecs_is_alive(m_World, static_cast<ecs_entity_t>(backendId));
    }

    bool KLS_ECS_Flecs::getEntityName(std::uint64_t backendId, std::string& name) const
    {
        name.clear();
        if (!isAlive(backendId)) { return false; }
        const char* backendName = ecs_get_name(m_World, static_cast<ecs_entity_t>(backendId));
        if (backendName == nullptr || backendName[0] == '\0') { return false; }
        name.assign(backendName);
        return true;
    }

    bool KLS_ECS_Flecs::getEntityComponents(std::uint64_t backendId,
        std::vector<KLS_ECSComponentInfo>& components) const
    {
        components.clear();
        if (!isAlive(backendId)) { return false; }
        const ecs_type_t* type = ecs_get_type(m_World, static_cast<ecs_entity_t>(backendId));
        if (type == nullptr) { return true; }
        components.reserve(static_cast<std::size_t>(type->count));
        for (int32_t i = 0; i < type->count; ++i)
        {
            const ecs_entity_t componentId = static_cast<ecs_entity_t>(type->array[i]);
            const auto found = m_ComponentInfo.find(componentId);
            if (found != m_ComponentInfo.end())
            {
                KLS_ECSComponentInfo info = found->second;
                info.m_HasReflection = ecs_has_id(m_World, componentId, ecs_id(EcsType));
                const auto* value = ecs_get_id(m_World, static_cast<ecs_entity_t>(backendId), componentId);
                const auto schema = m_ComponentFields.find(componentId);
                if (info.m_HasReflection && value != nullptr && schema != m_ComponentFields.end())
                {
                    for (const auto& field : schema->second)
                    {
                        if (!field.m_EditorVisible) { continue; }
                        const std::size_t elementSize = field.m_Kind == KLS_ECSFieldKind::Float32 ? sizeof(float) :
                            field.m_Kind == KLS_ECSFieldKind::UInt32 ? sizeof(std::uint32_t) : sizeof(std::uint64_t);
                        KLS_ECSFieldInfo fieldInfo;
                        fieldInfo.m_Name.assign(field.m_Name);
                        fieldInfo.m_Kind = field.m_Kind;
                        fieldInfo.m_Values.reserve(field.m_Count);
                        for (std::uint32_t element = 0; element < field.m_Count; ++element)
                        {
                            const std::byte* address = static_cast<const std::byte*>(value) + field.m_Offset + element * elementSize;
                            std::string fieldValue;
                            if (field.m_Kind == KLS_ECSFieldKind::Float32)
                            {
                                float number = 0.0f;
                                std::memcpy(&number, address, sizeof(number));
                                fieldValue = std::format("{:.5g}", number);
                            }
                            else if (field.m_Kind == KLS_ECSFieldKind::UInt32)
                            {
                                std::uint32_t number = 0;
                                std::memcpy(&number, address, sizeof(number));
                                fieldValue = std::to_string(number);
                            }
                            else
                            {
                                std::uint64_t number = 0;
                                std::memcpy(&number, address, sizeof(number));
                                fieldValue = std::to_string(number);
                            }
                            fieldInfo.m_Values.push_back(std::move(fieldValue));
                        }
                        info.m_Fields.push_back(std::move(fieldInfo));
                    }
                }
                components.push_back(std::move(info));
            }
        }
        return true;
    }

    bool KLS_ECS_Flecs::setComponentField(std::uint64_t backendId, std::string_view componentName,
        std::string_view fieldName, std::uint32_t elementIndex, double value)
    {
        if (!isAlive(backendId) || !std::isfinite(value)) return false;

        ecs_entity_t componentId = 0;
        for (const auto& [id, info] : m_ComponentInfo)
        {
            if (info.m_Name != componentName) continue;
            if (componentId != 0) return false; // Do not guess when friendly names collide.
            componentId = id;
        }
        if (componentId == 0) return false;

        const auto schema = m_ComponentFields.find(componentId);
        if (schema == m_ComponentFields.end()) return false;
        const auto fieldIt = std::find_if(schema->second.begin(), schema->second.end(),
            [fieldName](const KLS_ECSFieldDescriptor& field) { return field.m_Name == fieldName; });
        if (fieldIt == schema->second.end() || !fieldIt->m_EditorVisible || elementIndex >= fieldIt->m_Count ||
            fieldIt->m_Kind == KLS_ECSFieldKind::UInt64) return false;

        const void* current = ecs_get_id(m_World, static_cast<ecs_entity_t>(backendId), componentId);
        const ecs_type_info_t* typeInfo = ecs_get_type_info(m_World, componentId);
        if (current == nullptr || typeInfo == nullptr || typeInfo->size <= 0) return false;
        std::vector<std::byte> updated(static_cast<std::size_t>(typeInfo->size));
        std::memcpy(updated.data(), current, updated.size());

        std::byte* address = updated.data() + fieldIt->m_Offset;
        if (fieldIt->m_Kind == KLS_ECSFieldKind::Float32)
        {
            if (std::fabs(value) > static_cast<double>((std::numeric_limits<float>::max)())) return false;
            const float converted = static_cast<float>(value);
            std::memcpy(address + elementIndex * sizeof(converted), &converted, sizeof(converted));
            if (fieldIt->m_Normalize)
            {
                float lengthSquared = 0.0f;
                for (std::uint32_t i = 0; i < fieldIt->m_Count; ++i)
                {
                    float component = 0.0f;
                    std::memcpy(&component, address + i * sizeof(component), sizeof(component));
                    lengthSquared += component * component;
                }
                if (!(lengthSquared > 1.0e-12f) || !std::isfinite(lengthSquared)) return false;
                const float inverseLength = 1.0f / std::sqrt(lengthSquared);
                for (std::uint32_t i = 0; i < fieldIt->m_Count; ++i)
                {
                    float component = 0.0f;
                    std::memcpy(&component, address + i * sizeof(component), sizeof(component));
                    component *= inverseLength;
                    std::memcpy(address + i * sizeof(component), &component, sizeof(component));
                }
            }
        }
        else
        {
            if (value < 0.0 || value > static_cast<double>((std::numeric_limits<std::uint32_t>::max)()) ||
                std::floor(value) != value) return false;
            const auto converted = static_cast<std::uint32_t>(value);
            std::memcpy(address + elementIndex * sizeof(converted), &converted, sizeof(converted));
        }

        ecs_set_id(m_World, static_cast<ecs_entity_t>(backendId), componentId, updated.size(), updated.data());
        return ecs_has_id(m_World, static_cast<ecs_entity_t>(backendId), componentId);
    }

    std::unique_ptr<KLS_ECSProvider> KLS_createECSProvider()
    {
        return std::make_unique<KLS_ECS_Flecs>();
    }
}


namespace KLS::core
{
    ecs_entity_t KLS_ECS_Flecs::getOrRegisterComponent(const KLS_ECSComponentDescriptor& descriptor) const
    {
        if (m_World == nullptr || descriptor.m_Size == 0 || descriptor.m_Alignment == 0) { return 0; }
        if (descriptor.m_Fields.size() > ECS_MEMBER_DESC_CACHE_SIZE) { return 0; }
        for (const auto& field : descriptor.m_Fields)
        {
            const std::size_t elementSize = field.m_Kind == KLS_ECSFieldKind::Float32 ? sizeof(float) :
                field.m_Kind == KLS_ECSFieldKind::UInt32 ? sizeof(std::uint32_t) : sizeof(std::uint64_t);
            if (field.m_Name.empty() || field.m_Count == 0 || field.m_Offset > descriptor.m_Size ||
                field.m_Count > (descriptor.m_Size - field.m_Offset) / elementSize ||
                (field.m_Normalize && (field.m_Kind != KLS_ECSFieldKind::Float32 || field.m_Count < 2)))
            {
                KLS_ERROR("ECS component '{}' has an invalid reflected field layout", descriptor.m_Name);
                return 0;
            }
        }
        const auto found = m_ComponentIds.find(descriptor.m_Type);
        if (found != m_ComponentIds.end())
        {
            const ecs_type_info_t* info = ecs_get_type_info(m_World, found->second);
            if (info == nullptr || static_cast<std::size_t>(info->size) != descriptor.m_Size ||
                static_cast<std::size_t>(info->alignment) != descriptor.m_Alignment)
            {
                KLS_ERROR("ECS component type '{}' was reused with incompatible size or alignment", descriptor.m_Name);
                return 0;
            }
            return found->second;
        }

        std::string displayName(descriptor.m_Name);
        const std::size_t namespaceSeparator = displayName.rfind("::");
        if (namespaceSeparator != std::string::npos) displayName.erase(0, namespaceSeparator + 2);
        for (const std::string_view prefix : { "struct ", "class ", "enum " })
        {
            if (displayName.starts_with(prefix))
            {
                displayName.erase(0, prefix.size());
                break;
            }
        }
        if (displayName.empty()) displayName = "Component";
        const std::string componentName = "KLSComponent_" + std::to_string(m_NextComponentId++);
        ecs_entity_desc_t entityDesc{};
        entityDesc.name = componentName.c_str();
        const ecs_entity_t componentEntity = ecs_entity_init(m_World, &entityDesc);
        if (componentEntity == 0) { return 0; }

        ecs_component_desc_t componentDesc{};
        componentDesc.entity = componentEntity;
        componentDesc.type.size = static_cast<ecs_size_t>(descriptor.m_Size);
        componentDesc.type.alignment = static_cast<ecs_size_t>(descriptor.m_Alignment);
        componentDesc.type.name = componentName.c_str();
        const ecs_entity_t componentId = ecs_component_init(m_World, &componentDesc);
        if (componentId == 0)
        {
            ecs_delete(m_World, componentEntity);
            return 0;
        }
        if (!descriptor.m_Fields.empty())
        {
            ecs_struct_desc_t structDesc{};
            structDesc.entity = componentId;
            std::vector<std::string> fieldNames;
            fieldNames.reserve(descriptor.m_Fields.size());
            for (std::size_t i = 0; i < descriptor.m_Fields.size(); ++i)
            {
                const auto& field = descriptor.m_Fields[i];
                auto& member = structDesc.members[i];
                fieldNames.emplace_back(field.m_Name);
                member.name = fieldNames.back().c_str();
                member.type = field.m_Kind == KLS_ECSFieldKind::Float32 ? ecs_id(ecs_f32_t) :
                    field.m_Kind == KLS_ECSFieldKind::UInt32 ? ecs_id(ecs_u32_t) : ecs_id(ecs_u64_t);
                member.offset = static_cast<int32_t>(field.m_Offset);
                member.count = field.m_Count > 1 ? static_cast<int32_t>(field.m_Count) : 0;
                member.use_offset = true;
            }
            if (ecs_struct_init(m_World, &structDesc) == 0)
            {
                KLS_ERROR("Failed to register reflected fields for ECS component '{}'", displayName);
                ecs_delete(m_World, componentEntity);
                return 0;
            }
        }
        m_ComponentIds.emplace(descriptor.m_Type, componentId);
        KLS_ECSComponentInfo componentInfo;
        componentInfo.m_Name = displayName;
        componentInfo.m_HasReflection = ecs_has_id(m_World, componentId, ecs_id(EcsType));
        componentInfo.m_ReflectionName.assign(descriptor.m_ReflectionName);
        componentInfo.m_ReflectionVersion = descriptor.m_ReflectionVersion;
        m_ComponentInfo.emplace(componentId, std::move(componentInfo));
        m_ComponentFields.emplace(componentId,
            std::vector<KLS_ECSFieldDescriptor>(descriptor.m_Fields.begin(), descriptor.m_Fields.end()));
        return componentId;
    }

    bool KLS_ECS_Flecs::setComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor, const void* value)
    {
        if (value == nullptr || !isAlive(backendId)) { return false; }
        const ecs_entity_t componentId = getOrRegisterComponent(descriptor);
        if (componentId == 0) { return false; }
        ecs_set_id(m_World, static_cast<ecs_entity_t>(backendId), componentId, descriptor.m_Size, value);
        return ecs_has_id(m_World, static_cast<ecs_entity_t>(backendId), componentId);
    }

    bool KLS_ECS_Flecs::getComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor, void* value) const
    {
        if (value == nullptr || !isAlive(backendId)) { return false; }
        const ecs_entity_t componentId = getOrRegisterComponent(descriptor);
        if (componentId == 0) { return false; }
        const void* component = ecs_get_id(m_World, static_cast<ecs_entity_t>(backendId), componentId);
        if (component == nullptr) { return false; }
        std::memcpy(value, component, descriptor.m_Size);
        return true;
    }

    bool KLS_ECS_Flecs::hasComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor) const
    {
        if (!isAlive(backendId)) { return false; }
        const ecs_entity_t componentId = getOrRegisterComponent(descriptor);
        return componentId != 0 && ecs_has_id(m_World, static_cast<ecs_entity_t>(backendId), componentId);
    }

    bool KLS_ECS_Flecs::removeComponent(std::uint64_t backendId, const KLS_ECSComponentDescriptor& descriptor)
    {
        if (!isAlive(backendId)) { return false; }
        const ecs_entity_t componentId = getOrRegisterComponent(descriptor);
        if (componentId == 0 || !ecs_has_id(m_World, static_cast<ecs_entity_t>(backendId), componentId)) { return false; }
        ecs_remove_id(m_World, static_cast<ecs_entity_t>(backendId), componentId);
        return true;
    }
}

namespace KLS::core
{
    bool KLS_ECS_Flecs::forEachComponents(std::span<const KLS_ECSComponentDescriptor> components,
        KLS_ECSProviderVisitor visitor, void* context)
    {
        if (m_World == nullptr || components.empty() || visitor == nullptr ||
            components.size() > FLECS_TERM_COUNT_MAX) { return false; }

        for (const auto& component : components)
        {
            if (component.m_Size == 0 || component.m_Alignment == 0 ||
                getOrRegisterComponent(component) == 0)
            {
                return false;
            }
        }

        const KLS_ECSComponentDescriptor* const cacheKey = components.data();
        ecs_query_t* query = nullptr;
        const auto cached = m_Queries.find(cacheKey);
        if (cached != m_Queries.end())
        {
            query = cached->second;
        }
        else
        {
            ecs_query_desc_t descriptor{};
            for (std::size_t i = 0; i < components.size(); ++i)
            {
                descriptor.terms[i].id = m_ComponentIds.at(components[i].m_Type);
                descriptor.terms[i].inout = EcsInOut;
            }
            query = ecs_query_init(m_World, &descriptor);
            if (query == nullptr) { return false; }
            m_Queries.emplace(cacheKey, query);
        }

        ecs_iter_t iterator = ecs_query_iter(m_World, query);
        std::array<void*, FLECS_TERM_COUNT_MAX> fieldBases{};
        std::array<void*, FLECS_TERM_COUNT_MAX> fields{};
        while (ecs_query_next(&iterator))
        {
            // Flecs iterator field indices are zero-based. Resolve each field once per batch.
            for (std::size_t field = 0; field < components.size(); ++field)
            {
                fieldBases[field] = ecs_field_w_size(&iterator, components[field].m_Size,
                    static_cast<int8_t>(field));
            }

            for (int32_t row = 0; row < iterator.count; ++row)
            {
                for (std::size_t field = 0; field < components.size(); ++field)
                {
                    fields[field] = fieldBases[field] == nullptr ? nullptr : static_cast<std::byte*>(fieldBases[field]) +
                        static_cast<std::size_t>(row) * components[field].m_Size;
                }
                visitor(static_cast<std::uint64_t>(iterator.entities[row]), fields.data(), components.size(), context);
            }
        }
        return true;
    }
}
