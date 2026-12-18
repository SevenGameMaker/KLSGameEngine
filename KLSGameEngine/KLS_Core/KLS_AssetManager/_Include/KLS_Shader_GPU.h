#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_CPU.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/_Include/KLS_ShaderInterface.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace KLS::core
{
    struct KLS_ShaderGPUStage
    {
        KLS_SHADER_STAGE m_Stage = KLS_SHADER_STAGE::KLS_VERTEX;
        std::string m_EntryPoint;
        std::vector<std::uint32_t> m_Bytecode;
        KLS_ShaderStageInterface m_Interface;
        std::shared_ptr<KLS_ShaderModuleResource> m_Module;
    };

    struct KLS_ShaderGPUInfo
    {
        std::uint64_t m_SourceRevision = 0;
        KLS_SHADER_BINARY_FORMAT m_Format = KLS_SHADER_BINARY_FORMAT::KLS_SPIRV;
        std::vector<KLS_ShaderGPUStage> m_Stages;
        // Same program compiled with KLS_INSTANCED=1; empty when the source has no instanced permutation.
        std::vector<KLS_ShaderGPUStage> m_InstancedStages;
    };

    // Backend-target compiled shader program data. Native module objects remain owned by the backend.
    class KLS_Shader_GPU final : public KLS_Asset
    {
    public:
        using Snapshot = std::shared_ptr<const KLS_ShaderGPUInfo>;
        explicit KLS_Shader_GPU(const KLS_UUID& uuid);
        bool createData(KLS_ShaderGPUInfo info);
        Snapshot getSnapshot() const noexcept;
    private:
        std::atomic<Snapshot> m_Snapshot;
    };
}
