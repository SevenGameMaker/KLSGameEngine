#pragma once

#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace KLS::core
{
    using KLS_MaterialParameterValue = std::variant<bool, std::int32_t, std::uint32_t, float,
        std::array<float, 2>, std::array<float, 3>, std::array<float, 4>>;

    struct KLS_MaterialParameter final
    {
        std::string m_Name;
        KLS_MaterialParameterValue m_Value;
    };

    struct KLS_MaterialTexture final
    {
        std::string m_Slot;
        std::uint32_t m_Set = 0;
        std::uint32_t m_Binding = 0;
        KLS_AssetId m_TextureAsset;
    };

    struct KLS_MaterialCPUInfo final
    {
        std::uint32_t m_FormatVersion = 1;
        KLS_AssetId m_ShaderProgram;
        std::vector<KLS_MaterialParameter> m_Parameters;
        std::vector<KLS_MaterialTexture> m_Textures;
        std::uint64_t m_Revision = 0;
    };

    // Authored, backend-neutral material source. GPU descriptors and pipeline state are derived later.
    class KLS_Material_CPU final : public KLS_Asset
    {
    public:
        using Snapshot = std::shared_ptr<const KLS_MaterialCPUInfo>;

        explicit KLS_Material_CPU(const KLS_UUID& uuid);
        bool createData(KLS_MaterialCPUInfo info);
        bool createDefaultData();
        Snapshot getSnapshot() const noexcept;

    private:
        std::atomic<Snapshot> m_Snapshot;
    };
}
