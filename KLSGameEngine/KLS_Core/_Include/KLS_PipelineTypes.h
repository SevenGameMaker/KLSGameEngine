#pragma once

#include <KLS_Core/_Include/KLS_AssetId.h>

#include <cstdint>
#include <vector>

namespace KLS::core
{
    enum class KLS_PIPELINE_TOPOLOGY : std::uint8_t { KLS_TRIANGLE_LIST, KLS_TRIANGLE_STRIP, KLS_LINE_LIST, KLS_POINT_LIST };
    enum class KLS_PIPELINE_CULL_MODE : std::uint8_t { KLS_NONE, KLS_FRONT, KLS_BACK, KLS_FRONT_AND_BACK };
    enum class KLS_PIPELINE_FRONT_FACE : std::uint8_t { KLS_COUNTER_CLOCKWISE, KLS_CLOCKWISE };
    enum class KLS_PIPELINE_DEPTH_MODE : std::uint8_t { KLS_DISABLED, KLS_READ_ONLY, KLS_READ_WRITE };
    enum class KLS_PIPELINE_BLEND_MODE : std::uint8_t { KLS_OPAQUE, KLS_ALPHA };
    enum class KLS_VERTEX_ELEMENT_FORMAT : std::uint8_t { KLS_FLOAT1, KLS_FLOAT2, KLS_FLOAT3, KLS_FLOAT4, KLS_SINT1, KLS_SINT2, KLS_SINT3, KLS_SINT4, KLS_UINT1, KLS_UINT2, KLS_UINT3, KLS_UINT4 };
    enum class KLS_RENDER_TARGET_FORMAT : std::uint8_t { KLS_RGBA8_UNORM, KLS_RGBA8_SRGB, KLS_BGRA8_UNORM, KLS_BGRA8_SRGB, KLS_RGBA16_FLOAT, KLS_D32_FLOAT, KLS_D24_UNORM_S8 };
    enum class KLS_VERTEX_RATE : std::uint8_t { KLS_PER_VERTEX, KLS_PER_INSTANCE };
    // Submission-mode permutation of a shader program: KLS_INSTANCED reads per-instance model matrices from vertex binding 1.
    enum class KLS_DRAW_MODE : std::uint8_t { KLS_DIRECT, KLS_INSTANCED };
    enum class KLS_RESOURCE_BINDING_TYPE : std::uint8_t { KLS_UNIFORM_BUFFER, KLS_STORAGE_BUFFER, KLS_SAMPLED_IMAGE, KLS_STORAGE_IMAGE, KLS_SAMPLER, KLS_COMBINED_IMAGE_SAMPLER, KLS_UNIFORM_TEXEL_BUFFER, KLS_STORAGE_TEXEL_BUFFER, KLS_INPUT_ATTACHMENT };

    struct KLS_VertexBindingLayout
    {
        std::uint32_t m_Binding = 0;
        std::uint32_t m_Stride = 0;
        KLS_VERTEX_RATE m_Rate = KLS_VERTEX_RATE::KLS_PER_VERTEX;
        friend bool operator==(const KLS_VertexBindingLayout&, const KLS_VertexBindingLayout&) = default;
    };

    struct KLS_VertexAttributeLayout
    {
        std::uint32_t m_Location = 0;
        std::uint32_t m_Binding = 0;
        KLS_VERTEX_ELEMENT_FORMAT m_Format = KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT3;
        std::uint32_t m_Offset = 0;
        friend bool operator==(const KLS_VertexAttributeLayout&, const KLS_VertexAttributeLayout&) = default;
    };

    struct KLS_ResourceBindingLayout
    {
        std::uint32_t m_Set = 0;
        std::uint32_t m_Binding = 0;
        KLS_RESOURCE_BINDING_TYPE m_Type = KLS_RESOURCE_BINDING_TYPE::KLS_UNIFORM_BUFFER;
        std::uint32_t m_Count = 1;
        std::uint32_t m_StageMask = 0;
        friend bool operator==(const KLS_ResourceBindingLayout&, const KLS_ResourceBindingLayout&) = default;
    };

    // All state that can change a graphics pipeline's compatibility or behavior belongs in this key.
    // m_ShaderAsset is the persistent CPU shader AssetId; the revision is the compiled KLS_Shader_GPU revision.
    struct KLS_PipelineVariantDescription
    {
        KLS_AssetId m_ShaderAsset{};
        std::uint64_t m_ShaderRevision = 0;
        std::vector<KLS_ResourceBindingLayout> m_ResourceBindings;
        std::uint32_t m_PushConstantSize = 0;
        std::uint32_t m_PushConstantStageMask = 0;
        std::vector<KLS_VertexBindingLayout> m_VertexBindings;
        std::vector<KLS_VertexAttributeLayout> m_VertexAttributes;
        std::vector<KLS_RENDER_TARGET_FORMAT> m_ColorFormats;
        KLS_RENDER_TARGET_FORMAT m_DepthFormat = KLS_RENDER_TARGET_FORMAT::KLS_D32_FLOAT;
        std::uint32_t m_SampleCount = 1;
        KLS_PIPELINE_TOPOLOGY m_Topology = KLS_PIPELINE_TOPOLOGY::KLS_TRIANGLE_LIST;
        KLS_PIPELINE_CULL_MODE m_CullMode = KLS_PIPELINE_CULL_MODE::KLS_BACK;
        KLS_PIPELINE_FRONT_FACE m_FrontFace = KLS_PIPELINE_FRONT_FACE::KLS_COUNTER_CLOCKWISE;
        KLS_PIPELINE_DEPTH_MODE m_DepthMode = KLS_PIPELINE_DEPTH_MODE::KLS_READ_WRITE;
        KLS_PIPELINE_BLEND_MODE m_BlendMode = KLS_PIPELINE_BLEND_MODE::KLS_OPAQUE;
        KLS_DRAW_MODE m_DrawMode = KLS_DRAW_MODE::KLS_DIRECT;
		friend bool operator==(const KLS_PipelineVariantDescription&, const KLS_PipelineVariantDescription&) = default;
    };
}
