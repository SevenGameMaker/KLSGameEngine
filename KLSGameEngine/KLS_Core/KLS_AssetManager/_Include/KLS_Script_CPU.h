#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_ShaderTypes.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace KLS::core
{
    using ExecuteFunction = std::function<KLS_SCRIPT_RESULT(
        KLS_ECSWorld*,
        KLS_Entity,
        float)>;

    struct KLS_ScriptCPUInfo
    {
        std::uint32_t m_ManifestVersion = 1;
        std::uint64_t m_Revision = 0;
    };


    class KLS_Script_CPU final : public KLS_Asset
    {
    public:
        using Snapshot = std::shared_ptr<const KLS_ScriptCPUInfo>;

        explicit KLS_Script_CPU(const KLS_UUID& uuid);
        bool createData(KLS_ScriptCPUInfo info);
        bool createDefaultData();
        Snapshot getSnapshot() const noexcept;
        std::vector<std::filesystem::path> getReloadDependencies() const override;

        KLS_SCRIPT_RESULT execute(KLS_ECSWorld* world, KLS_Entity entity, float dt) const
        {
            const auto function = m_ExecuteFunction.load(std::memory_order_acquire);
            if (!function) { KLS_WARN("Script has no execute function."); return KLS_SCRIPT_RESULT::KLSR_FAILURE; }
            return (*function)(world, entity, dt);
        }

		void setExecuteFunction(ExecuteFunction func)
		{
			std::shared_ptr<const ExecuteFunction> function;
			if (func) function = std::make_shared<const ExecuteFunction>(std::move(func));
			m_ExecuteFunction.store(std::move(function), std::memory_order_release);
		}

    private:
        std::atomic<std::shared_ptr<const ExecuteFunction>> m_ExecuteFunction;
        std::atomic<Snapshot> m_Snapshot;
    };
}
