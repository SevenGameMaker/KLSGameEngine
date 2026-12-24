#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <typeindex>
#include <typeinfo>
#include <glm/vec3.hpp>

namespace KLS::core
{
    // Base for all game definitions. Allows the registry to hold heterogeneous types.
    class KLSI_Definition
    {
    public:
        virtual ~KLSI_Definition() = default;
        uint32_t m_Id = 0;
        std::string m_Name;

        // Discrete gameplay footprint in occupancy-grid cells. This is separate from
        // model dimensions and render scale, and applies to every definition type.
        int32_t m_FootprintCellsX = 1;
        int32_t m_FootprintCellsZ = 1;

        // Primary mesh shared by all definition types. Resource definitions may also
        // provide alternate variants in their derived m_MeshPaths list.
        std::string m_MeshPath;

        // Shared model render settings for unit, building, and resource definitions.
        // Definition objects are registry data, not trivially-copyable ECS components.
        glm::vec3 m_ModelScale{ 1.0f };
        glm::vec3 m_ModelPositionOffset{ 0.0f };
        glm::vec3 m_ModelRotationOffset{ 0.0f };
        glm::vec3 m_ModelScaleOffset{ 0.0f };
    };

    class KLS_Registry
    {
    public:
        KLS_Registry() = default;
        ~KLS_Registry() = default;

        static uint32_t HashName(const std::string& name)
        {
            uint32_t hash = 2166136261u;
            for (char c : name)
            {
                hash ^= static_cast<uint8_t>(c);
                hash *= 16777619u;
            }
            return hash;
        }

        // Register a definition by name. The name is hashed into an ID.
        // Returns the ID (0 on failure if the name is empty).
        // If a definition of the same name already exists, it is replaced.
        template<typename T>
        uint32_t Register(const std::string& name, const T& definition)
        {
            static_assert(std::is_base_of_v<KLSI_Definition, T>, "T must derive from KLSI_Definition");

            if (name.empty()) return 0;

            uint32_t id = HashName(name);

            T* clone = new T(definition);
            clone->m_Name = name;
            clone->m_Id = id;

            m_ByHash[id] = std::unique_ptr<KLSI_Definition>(clone);
            return id;
        }

        template<typename T>
        const T* Find(uint32_t id) const
        {
            auto it = m_ByHash.find(id);
            if (it == m_ByHash.end()) return nullptr;
            return dynamic_cast<const T*>(it->second.get());
        }

        template<typename T>
        const T* FindByName(const std::string& name) const
        {
            return Find<T>(HashName(name));
        }

        // Enumerate all definitions of a specific type.
        template<typename T>
        void ForEachOfType(const std::function<void(const T&)>& callback) const
        {
            for (const auto& pair : m_ByHash)
            {
                if (const T* def = dynamic_cast<const T*>(pair.second.get()))
                {
                    callback(*def);
                }
            }
        }

        template<typename T>
        void ForEachOfTypeMutable(const std::function<void(T&)>& callback)
        {
            for (auto& pair : m_ByHash)
            {
                if (T* def = dynamic_cast<T*>(pair.second.get()))
                {
                    callback(*def);
                }
            }
        }

        size_t Count() const { return m_ByHash.size(); }
        void Clear() { m_ByHash.clear(); }

    private:
        std::unordered_map<uint32_t, std::unique_ptr<KLSI_Definition>> m_ByHash;
    };
}


