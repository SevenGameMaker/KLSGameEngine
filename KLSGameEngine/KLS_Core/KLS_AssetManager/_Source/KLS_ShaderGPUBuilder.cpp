#include <KLS_Core/KLS_AssetManager/_Include/KLS_ShaderGPUBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_ShaderCompiler_DXC.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <chrono>

namespace KLS::core
{
    std::unique_ptr<KLS_Asset> KLS_ShaderGPUBuilder::createDefault(const KLS_UUID& uuid)
    {
        auto shader = std::make_unique<KLS_Shader_GPU>(uuid);
        shader->setName("Default GPU Shader");
        shader->setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        return shader;
    }

    bool KLS_ShaderGPUBuilder::build(const KLS_UUID&, std::span<const KLS_Asset* const>, std::shared_ptr<KLS_Asset>&)
    {
        return false;
    }

    KLS_ASSET_BUILD_RESULT KLS_ShaderGPUBuilder::buildResult(const KLS_UUID& uuid,
        std::span<const KLS_Asset* const> sources, std::shared_ptr<KLS_Asset>& derived)
    {
        if (sources.size() != 1 || sources.front() == nullptr || sources.front()->getType() != KLS_ASSET_TYPE::KLSAT_SHADER)
        {
            KLS_ERROR("A GPU shader is built from exactly one CPU shader program");
            return KLS_ASSET_BUILD_RESULT::FAILED;
        }
        const auto* cpuShader = dynamic_cast<const KLS_Shader_CPU*>(sources.front());
        const auto snapshot = cpuShader == nullptr ? nullptr : cpuShader->getSnapshot();
        if (snapshot == nullptr || snapshot->m_Stages.empty())
        {
            KLS_WARN("CPU shader program '{}' has no compilable stages", sources.front()->getName());
            return KLS_ASSET_BUILD_RESULT::FAILED;
        }

        auto pending = m_Pending.find(uuid);
        if (pending == m_Pending.end())
        {
            const auto sourceCopy = *snapshot;
            PendingCompile request;
            request.m_SourceRevision = snapshot->m_Revision;
            if (!m_Jobs.TrySubmit(request.m_Future, [sourceCopy]() mutable
            {
                CompileResult result;
                result.m_SourceRevision = sourceCopy.m_Revision;
                result.m_Succeeded = KLS_ShaderCompiler_DXC::compileVulkan(sourceCopy, result.m_Info, result.m_Diagnostics);
                return result;
            }))
            {
                KLS_ERROR("Job system rejected Vulkan shader compilation for '{}'", sources.front()->getName());
                return KLS_ASSET_BUILD_RESULT::FAILED;
            }
            m_Pending.emplace(uuid, std::move(request));
            KLS_INFO("Started asynchronous Vulkan shader compilation for '{}' revision {}", sources.front()->getName(), snapshot->m_Revision);
            return KLS_ASSET_BUILD_RESULT::PENDING;
        }
        if (pending->second.m_SourceRevision != snapshot->m_Revision)
        {
            if (pending->second.m_Future.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                return KLS_ASSET_BUILD_RESULT::PENDING;
            }
            (void)pending->second.m_Future.get();
            m_Pending.erase(pending);
            return buildResult(uuid, sources, derived);
        }
        if (pending->second.m_Future.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            return KLS_ASSET_BUILD_RESULT::PENDING;
        }
        CompileResult result;
        result = pending->second.m_Future.get();
        m_Pending.erase(pending);
        if (!result.m_Succeeded)
        {
            KLS_ERROR("Vulkan shader compilation failed for '{}': {}", sources.front()->getName(), result.m_Diagnostics);
            return KLS_ASSET_BUILD_RESULT::FAILED;
        }
        for (auto& stage : result.m_Info.m_Stages)
        {
            KLS_INFO("Reflected shader stage {} '{}': {} vertex inputs, {} resources, {} push-constant bytes",
                static_cast<unsigned>(stage.m_Stage), stage.m_EntryPoint, stage.m_Interface.m_VertexInputs.size(),
                stage.m_Interface.m_Resources.size(), stage.m_Interface.m_PushConstantSize);
            auto module = m_Driver.createShaderModuleResource(result.m_Info.m_Format, stage.m_Bytecode);
            if (module == nullptr)
            {
                KLS_ERROR("Vulkan shader-module creation failed for '{}'", sources.front()->getName());
                return KLS_ASSET_BUILD_RESULT::FAILED;
            }
            stage.m_Module = std::shared_ptr<KLS_ShaderModuleResource>(std::move(module));
        }
        for (auto& stage : result.m_Info.m_InstancedStages)
        {
            auto module = m_Driver.createShaderModuleResource(result.m_Info.m_Format, stage.m_Bytecode);
            if (module == nullptr)
            {
                KLS_ERROR("Vulkan instanced shader-module creation failed for '{}'", sources.front()->getName());
                return KLS_ASSET_BUILD_RESULT::FAILED;
            }
            stage.m_Module = std::shared_ptr<KLS_ShaderModuleResource>(std::move(module));
        }
        auto shader = std::make_shared<KLS_Shader_GPU>(uuid);
        shader->setName(sources.front()->getName());
        if (!shader->createData(std::move(result.m_Info)))
        {
            KLS_ERROR("DXC returned invalid SPIR-V for '{}'", sources.front()->getName());
            return KLS_ASSET_BUILD_RESULT::FAILED;
        }
        derived = std::move(shader);
        KLS_INFO("Compiled Vulkan SPIR-V shader program '{}' from CPU revision {}", sources.front()->getName(), snapshot->m_Revision);
        return KLS_ASSET_BUILD_RESULT::COMPLETE;
    }
}
