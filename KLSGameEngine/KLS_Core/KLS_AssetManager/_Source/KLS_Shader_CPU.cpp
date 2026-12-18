#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_CPU.h>

#include <unordered_set>
#include <utility>

namespace KLS::core
{
    KLS_Shader_CPU::KLS_Shader_CPU(const KLS_UUID& uuid)
        : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_SHADER)
    {
    }

    bool KLS_Shader_CPU::createData(KLS_ShaderCPUInfo info)
    {
        if (info.m_ManifestVersion != 1 || info.m_Stages.empty()) { return false; }
        std::unordered_set<unsigned> stages;
        for (const auto& stage : info.m_Stages)
        {
            if (stage.m_Path.empty() || stage.m_EntryPoint.empty() || stage.m_Text.empty() ||
                !stages.insert(static_cast<unsigned>(stage.m_Stage)).second) { return false; }
        }
        info.m_Revision = getRevision() + 1;
        m_Snapshot.store(std::make_shared<const KLS_ShaderCPUInfo>(std::move(info)), std::memory_order_release);
        publishRevision();
        return true;
    }

    bool KLS_Shader_CPU::createDefaultData()
    {
        KLS_ShaderCPUInfo info;
        info.m_Revision = getRevision() + 1;
        m_Snapshot.store(std::make_shared<const KLS_ShaderCPUInfo>(std::move(info)), std::memory_order_release);
        publishRevision();
        setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        return true;
    }
    KLS_Shader_CPU::Snapshot KLS_Shader_CPU::getSnapshot() const noexcept
    {
        return m_Snapshot.load(std::memory_order_acquire);
    }

    std::vector<std::filesystem::path> KLS_Shader_CPU::getReloadDependencies() const
    {
        const auto snapshot = getSnapshot();
        return snapshot == nullptr ? std::vector<std::filesystem::path>{} : snapshot->m_ReloadDependencies;
    }
}