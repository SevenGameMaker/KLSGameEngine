#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>

#include <utility>

namespace KLS::core
{
    KLS_Shader_GPU::KLS_Shader_GPU(const KLS_UUID& uuid)
        : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_SHADER_GPU)
    {
    }

    bool KLS_Shader_GPU::createData(KLS_ShaderGPUInfo info)
    {
        if (info.m_Stages.empty()) { return false; }
        for (const auto& stage : info.m_Stages)
        {
            if (stage.m_EntryPoint.empty() || stage.m_Bytecode.empty() || (info.m_Format == KLS_SHADER_BINARY_FORMAT::KLS_SPIRV && stage.m_Bytecode.front() != 0x07230203u) || stage.m_Module == nullptr) { return false; }
        }
        for (const auto& stage : info.m_InstancedStages)
        {
            if (stage.m_EntryPoint.empty() || stage.m_Bytecode.empty() || stage.m_Module == nullptr) { return false; }
        }
        m_Snapshot.store(std::make_shared<const KLS_ShaderGPUInfo>(std::move(info)), std::memory_order_release);
        publishRevision();
        setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        return true;
    }

    KLS_Shader_GPU::Snapshot KLS_Shader_GPU::getSnapshot() const noexcept
    {
        return m_Snapshot.load(std::memory_order_acquire);
    }
}
