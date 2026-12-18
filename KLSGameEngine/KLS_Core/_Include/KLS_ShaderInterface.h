#pragma once
#include <KLS_Core/_Include/KLS_PipelineTypes.h>
#include <KLS_Core/_Include/KLS_ShaderTypes.h>
#include <cstdint>
#include <span>
#include <string>
#include <vector>
namespace KLS::core
{
    struct KLS_ShaderVertexInput
    {
        std::uint32_t m_Location = 0;
        KLS_VERTEX_ELEMENT_FORMAT m_Format = KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT3;
        std::string m_Name;
        friend bool operator==(const KLS_ShaderVertexInput&, const KLS_ShaderVertexInput&) = default;
    };
    struct KLS_ShaderStageInterface
    {
        KLS_SHADER_STAGE m_Stage = KLS_SHADER_STAGE::KLS_VERTEX;
        std::string m_EntryPoint;
        std::vector<KLS_ShaderVertexInput> m_VertexInputs;
        std::vector<KLS_ResourceBindingLayout> m_Resources;
        std::uint32_t m_PushConstantSize = 0;
        std::uint32_t m_PushConstantStageMask = 0;
    };

    bool KLS_ValidatePipelineInterface(const KLS_PipelineVariantDescription& pipeline,
        std::span<const KLS_ShaderStageInterface> stages, std::string& error);
}
