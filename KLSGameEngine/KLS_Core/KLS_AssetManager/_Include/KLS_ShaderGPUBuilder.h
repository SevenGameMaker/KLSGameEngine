#pragma once

#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>

#include <cstdint>
#include <string>

#include <future>
#include <mutex>
#include <unordered_map>

namespace KLS::core
{
    class KLS_ShaderGPUBuilder final : public KLS_AssetBuilder
    {
    public:
        explicit KLS_ShaderGPUBuilder(KLS_JobSystem& jobs, KLS_Driver& driver) noexcept : m_Jobs(jobs), m_Driver(driver) {}
        bool canBuild() override { return m_Driver.isDeviceReady(); }
        KLS_ASSET_TYPE getDerivedType() const noexcept override { return KLS_ASSET_TYPE::KLSAT_SHADER_GPU; }
        std::unique_ptr<KLS_Asset> createDefault(const KLS_UUID& uuid) override;
        bool build(const KLS_UUID& uuid, std::span<const KLS_Asset* const> sources, std::shared_ptr<KLS_Asset>& derived) override;
        KLS_ASSET_BUILD_RESULT buildResult(const KLS_UUID& uuid, std::span<const KLS_Asset* const> sources,
            std::shared_ptr<KLS_Asset>& derived) override;
    private:
        struct CompileResult
        {
            bool m_Succeeded = false;
            std::uint64_t m_SourceRevision = 0;
            KLS_ShaderGPUInfo m_Info;
            std::string m_Diagnostics;
        };
        struct PendingCompile
        {
            std::uint64_t m_SourceRevision = 0;
            std::future<CompileResult> m_Future;
        };
        KLS_JobSystem& m_Jobs;
        KLS_Driver& m_Driver;
        std::unordered_map<KLS_UUID, PendingCompile> m_Pending;
    };
}
