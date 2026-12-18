#include <KLS_Core/KLS_AssetManager/_Include/KLS_Script_CPU.h>

#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS::core
{
    KLS_Script_CPU::KLS_Script_CPU(const KLS_UUID& uuid)
        : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_SCRIPT_CPU), m_Snapshot(nullptr) {}

    bool KLS_Script_CPU::createData(KLS_ScriptCPUInfo info)
    {
        if (info.m_ManifestVersion != 1) return false;
        info.m_Revision = getRevision() + 1;
        m_Snapshot.store(std::make_shared<const KLS_ScriptCPUInfo>(std::move(info)), std::memory_order_release);
        publishRevision();
        setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        return true;
    }

    bool KLS_Script_CPU::createDefaultData()
    {
        return createData(KLS_ScriptCPUInfo{});
    }

    KLS_Script_CPU::Snapshot KLS_Script_CPU::getSnapshot() const noexcept
    {
        return m_Snapshot.load(std::memory_order_acquire);
    }

    std::vector<std::filesystem::path> KLS_Script_CPU::getReloadDependencies() const
    {
        return {};
    }
}
