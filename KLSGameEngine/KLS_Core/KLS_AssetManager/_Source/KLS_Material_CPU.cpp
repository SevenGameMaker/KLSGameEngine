#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_CPU.h>

#include <cmath>
#include <unordered_set>
#include <type_traits>
#include <utility>

namespace KLS::core
{
    KLS_Material_CPU::KLS_Material_CPU(const KLS_UUID& uuid)
        : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_MATERIAL) {}

    bool KLS_Material_CPU::createData(KLS_MaterialCPUInfo info)
    {
        if ((info.m_FormatVersion != 1 && info.m_FormatVersion != 2) || !info.m_ShaderProgram.isValid()) return false;
        std::unordered_set<std::string> parameterNames;
        for (const auto& parameter : info.m_Parameters)
        {
            if (parameter.m_Name.empty() || !parameterNames.insert(parameter.m_Name).second) return false;
            const bool finite = std::visit([](const auto& value)
            {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, float>) return std::isfinite(value);
                else if constexpr (std::is_same_v<T, std::array<float, 2>> ||
                    std::is_same_v<T, std::array<float, 3>> || std::is_same_v<T, std::array<float, 4>>)
                {
                    for (float component : value) if (!std::isfinite(component)) return false;
                    return true;
                }
                else return true;
            }, parameter.m_Value);
            if (!finite) return false;
        }
        std::unordered_set<std::string> textureSlots;
        std::unordered_set<std::uint64_t> textureBindings;
        for (const auto& texture : info.m_Textures)
        {
            const std::uint64_t bindingKey = (static_cast<std::uint64_t>(texture.m_Set) << 32) | texture.m_Binding;
            if (texture.m_Slot.empty() || !texture.m_TextureAsset.isValid() ||
                !textureSlots.insert(texture.m_Slot).second || !textureBindings.insert(bindingKey).second) return false;
        }
        info.m_Revision = getRevision() + 1;
        m_Snapshot.store(std::make_shared<const KLS_MaterialCPUInfo>(std::move(info)), std::memory_order_release);
        publishRevision();
        return true;
    }

    bool KLS_Material_CPU::createDefaultData()
    {
        KLS_MaterialCPUInfo info;
        info.m_Revision = getRevision() + 1;
        m_Snapshot.store(std::make_shared<const KLS_MaterialCPUInfo>(std::move(info)), std::memory_order_release);
        publishRevision();
        setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        return true;
    }

    KLS_Material_CPU::Snapshot KLS_Material_CPU::getSnapshot() const noexcept
    {
        return m_Snapshot.load(std::memory_order_acquire);
    }
}
