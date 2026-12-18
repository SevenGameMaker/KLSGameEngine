#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>
#include <KLS_Core/_Include/KLS_ShaderTypes.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace KLS::core
{
    struct KLS_ShaderSourceSnapshot
    {
        std::filesystem::path m_Path;
        std::string m_Text;
    };

    struct KLS_ShaderStageSource
    {
        KLS_SHADER_STAGE m_Stage = KLS_SHADER_STAGE::KLS_VERTEX;
        std::filesystem::path m_Path;
        std::string m_EntryPoint;
        std::string m_Text;
    };

    struct KLS_ShaderCPUInfo
    {
        std::uint32_t m_ManifestVersion = 1;
        std::vector<KLS_ShaderStageSource> m_Stages;
        std::vector<std::filesystem::path> m_IncludeDirectories;
        std::vector<std::string> m_Defines;
        std::vector<KLS_ShaderSourceSnapshot> m_Includes;
        std::vector<std::filesystem::path> m_ReloadDependencies;
        std::uint64_t m_Revision = 0;
    };

    class KLS_Shader_CPU final : public KLS_Asset
    {
    public:
        using Snapshot = std::shared_ptr<const KLS_ShaderCPUInfo>;

        explicit KLS_Shader_CPU(const KLS_UUID& uuid);
        bool createData(KLS_ShaderCPUInfo info);
        bool createDefaultData();
        Snapshot getSnapshot() const noexcept;
        std::vector<std::filesystem::path> getReloadDependencies() const override;

    private:
        std::atomic<Snapshot> m_Snapshot;
    };
}