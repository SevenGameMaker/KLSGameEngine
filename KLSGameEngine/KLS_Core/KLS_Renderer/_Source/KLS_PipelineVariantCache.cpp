#include <KLS_Core/KLS_Renderer/_Include/KLS_PipelineVariantCache.h>
#include <KLS_Core/_Include/KLS_ShaderInterface.h>

#include <algorithm>
#include <functional>
#include <type_traits>
#include <unordered_set>
#include <map>
#include <string>

namespace KLS::core
{
    namespace
    {
        void combine(std::size_t& seed, std::size_t value) noexcept
        {
            seed ^= value + static_cast<std::size_t>(0x9e3779b9u) + (seed << 6) + (seed >> 2);
        }
        std::size_t vertexFormatSize(KLS_VERTEX_ELEMENT_FORMAT format) noexcept
        {
            switch (format)
            {
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT1:
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT1:
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT1: return 4;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT2:
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT2:
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT2: return 8;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT3:
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT3:
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT3: return 12;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT4:
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT4:
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT4: return 16;
            default: return 0;
            }
        }

        bool isColorFormat(KLS_RENDER_TARGET_FORMAT format) noexcept
        {
            return format == KLS_RENDER_TARGET_FORMAT::KLS_RGBA8_UNORM || format == KLS_RENDER_TARGET_FORMAT::KLS_RGBA8_SRGB ||
                format == KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_UNORM || format == KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_SRGB ||
                format == KLS_RENDER_TARGET_FORMAT::KLS_RGBA16_FLOAT;
        }

        bool isDepthFormat(KLS_RENDER_TARGET_FORMAT format) noexcept
        {
            return format == KLS_RENDER_TARGET_FORMAT::KLS_D32_FLOAT || format == KLS_RENDER_TARGET_FORMAT::KLS_D24_UNORM_S8;
        }

        bool isValid(const KLS_PipelineVariantDescription& key)
        {
            if (!key.m_ShaderAsset.isValid() || key.m_ShaderRevision == 0 || key.m_ColorFormats.empty()) { return false; }
            switch (key.m_SampleCount) { case 1: case 2: case 4: case 8: case 16: case 32: case 64: break; default: return false; }
            for (auto format : key.m_ColorFormats) { if (!isColorFormat(format)) { return false; } }
            if (key.m_DepthMode != KLS_PIPELINE_DEPTH_MODE::KLS_DISABLED && !isDepthFormat(key.m_DepthFormat)) { return false; }
            if ((key.m_PushConstantSize == 0) != (key.m_PushConstantStageMask == 0) || (key.m_PushConstantSize % 4) != 0) { return false; }
            std::unordered_set<std::uint32_t> bindings;
            for (const auto& binding : key.m_VertexBindings)
            {
                if (binding.m_Stride == 0 || !bindings.insert(binding.m_Binding).second) { return false; }
            }
            std::unordered_set<std::uint32_t> locations;
            for (const auto& attribute : key.m_VertexAttributes)
            {
                const auto binding = std::find_if(key.m_VertexBindings.begin(), key.m_VertexBindings.end(), [&attribute](const auto& item) { return item.m_Binding == attribute.m_Binding; });
                const auto size = vertexFormatSize(attribute.m_Format);
                if (binding == key.m_VertexBindings.end() || size == 0 || !locations.insert(attribute.m_Location).second ||
                    attribute.m_Offset > binding->m_Stride || size > binding->m_Stride - attribute.m_Offset) { return false; }
            }
            std::unordered_set<std::uint64_t> resourceKeys;
            for (const auto& resource : key.m_ResourceBindings)
            {
                const std::uint64_t resourceKey = (static_cast<std::uint64_t>(resource.m_Set) << 32) | resource.m_Binding;
                if (resource.m_Count == 0 || resource.m_StageMask == 0 || !resourceKeys.insert(resourceKey).second) { return false; }
            }
            return true;
        }

        template<class T> void combineRange(std::size_t& seed, const std::vector<T>& values) noexcept
        {
            combine(seed, values.size());
            for (const auto& value : values)
            {
                if constexpr (std::is_same_v<T, KLS_VertexBindingLayout>)
                {
                    combine(seed, value.m_Binding); combine(seed, value.m_Stride); combine(seed, static_cast<std::size_t>(value.m_Rate));
                }
                else if constexpr (std::is_same_v<T, KLS_VertexAttributeLayout>)
                {
                    combine(seed, value.m_Location); combine(seed, value.m_Binding); combine(seed, static_cast<std::size_t>(value.m_Format)); combine(seed, value.m_Offset);
                }
                else if constexpr (std::is_same_v<T, KLS_ResourceBindingLayout>)
                {
                    combine(seed, value.m_Set); combine(seed, value.m_Binding); combine(seed, static_cast<std::size_t>(value.m_Type)); combine(seed, value.m_Count); combine(seed, value.m_StageMask);
                }
                else { combine(seed, static_cast<std::size_t>(value)); }
            }
        }
    }

    bool KLS_ValidatePipelineInterface(const KLS_PipelineVariantDescription& pipeline,
        std::span<const KLS_ShaderStageInterface> stages, std::string& error)
    {
        error.clear();
        std::vector<KLS_ShaderVertexInput> vertexInputs;
        std::map<std::pair<std::uint32_t, std::uint32_t>, KLS_ResourceBindingLayout> resources;
        std::uint32_t pushSize = 0, pushStages = 0;
        for (const auto& stage : stages)
        {
            if (stage.m_Stage == KLS_SHADER_STAGE::KLS_VERTEX)
                vertexInputs.insert(vertexInputs.end(), stage.m_VertexInputs.begin(), stage.m_VertexInputs.end());
            for (const auto& resource : stage.m_Resources)
            {
                const auto key = std::make_pair(resource.m_Set, resource.m_Binding);
                const auto found = resources.find(key);
                if (found == resources.end()) resources.emplace(key, resource);
                else if (found->second.m_Type != resource.m_Type || found->second.m_Count != resource.m_Count)
                { error = "Shader stages disagree about a descriptor binding's type or array count"; return false; }
                else found->second.m_StageMask |= resource.m_StageMask;
            }
            if (stage.m_PushConstantSize > 0)
            {
                pushSize = std::max(pushSize, stage.m_PushConstantSize);
                pushStages |= stage.m_PushConstantStageMask;
            }
        }
        if (vertexInputs.size() != pipeline.m_VertexAttributes.size())
        { error = "Pipeline vertex attributes do not match the reflected vertex input count"; return false; }
        for (const auto& input : vertexInputs)
        {
            const auto attribute = std::find_if(pipeline.m_VertexAttributes.begin(), pipeline.m_VertexAttributes.end(), [&input](const auto& item)
                { return item.m_Location == input.m_Location && item.m_Format == input.m_Format; });
            if (attribute == pipeline.m_VertexAttributes.end())
            { error = "Pipeline is missing a reflected vertex input or uses a different format"; return false; }
        }
        if (resources.size() != pipeline.m_ResourceBindings.size())
        { error = "Pipeline resource bindings do not match the reflected shader resources"; return false; }
        for (const auto& [key, reflected] : resources)
        {
            const auto declared = std::find_if(pipeline.m_ResourceBindings.begin(), pipeline.m_ResourceBindings.end(), [&key](const auto& item)
                { return item.m_Set == key.first && item.m_Binding == key.second; });
            if (declared == pipeline.m_ResourceBindings.end() || declared->m_Type != reflected.m_Type ||
                declared->m_Count != reflected.m_Count || declared->m_StageMask != reflected.m_StageMask)
            { error = "Pipeline descriptor layout is incompatible with reflected shader resources"; return false; }
        }
        if (pipeline.m_PushConstantSize < pushSize || (pipeline.m_PushConstantStageMask & pushStages) != pushStages)
        { error = "Pipeline push-constant range does not cover reflected shader push constants"; return false; }
        return true;
    }

    std::size_t KLS_PipelineVariantHash::operator()(const KLS_PipelineVariantDescription& key) const noexcept
    {
        std::size_t seed = std::hash<KLS_AssetId>{}(key.m_ShaderAsset);
        combine(seed, std::hash<std::uint64_t>{}(key.m_ShaderRevision));
        combineRange(seed, key.m_ResourceBindings);
        combine(seed, key.m_PushConstantSize);
        combine(seed, key.m_PushConstantStageMask);
        combineRange(seed, key.m_VertexBindings);
        combineRange(seed, key.m_VertexAttributes);
        combineRange(seed, key.m_ColorFormats);
        combine(seed, static_cast<std::size_t>(key.m_DepthFormat));
        combine(seed, key.m_SampleCount);
        combine(seed, static_cast<std::size_t>(key.m_Topology));
        combine(seed, static_cast<std::size_t>(key.m_CullMode));
        combine(seed, static_cast<std::size_t>(key.m_FrontFace));
        combine(seed, static_cast<std::size_t>(key.m_DepthMode));
        combine(seed, static_cast<std::size_t>(key.m_BlendMode));
        combine(seed, static_cast<std::size_t>(key.m_DrawMode));
        return seed;
    }

    KLS_AssetId KLS_PipelineVariantCache::find(const KLS_PipelineVariantDescription& key) const
    {
        const auto entry = m_Entries.find(key);
        return entry == m_Entries.end() ? KLS_AssetId{} : entry->second;
    }

    bool KLS_PipelineVariantCache::publish(KLS_PipelineVariantDescription key, KLS_AssetId resource)
    {
        if (!isValid(key) || !resource.isValid()) { return false; }
        m_Entries.insert_or_assign(std::move(key), resource);
        return true;
    }

    std::vector<KLS_AssetId> KLS_PipelineVariantCache::invalidateShader(KLS_AssetId shader, std::uint64_t keepRevision)
    {
        std::vector<KLS_AssetId> removed;
        for (auto entry = m_Entries.begin(); entry != m_Entries.end();)
        {
            if (entry->first.m_ShaderAsset == shader && entry->first.m_ShaderRevision != keepRevision)
            {
                removed.push_back(entry->second);
                entry = m_Entries.erase(entry);
            }
            else { ++entry; }
        }
        return removed;
    }

    void KLS_PipelineVariantCache::clear() noexcept { m_Entries.clear(); }
}
