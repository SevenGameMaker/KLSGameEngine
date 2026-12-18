#pragma once
#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <vulkan/vulkan.h>
#include <functional>
#include <utility>

namespace KLS::core
{
    class KLS_ShaderModuleResource_Vulkan final : public KLS_ShaderModuleResource
    {
    public:
        KLS_ShaderModuleResource_Vulkan(VkDevice device, VkShaderModule module) noexcept : m_Device(device), m_Module(module) {}
        ~KLS_ShaderModuleResource_Vulkan() override { if (m_Module && m_Device) vkDestroyShaderModule(m_Device, m_Module, nullptr); }
        VkShaderModule getModule() const noexcept { return m_Module; }
    private:
        VkDevice m_Device = VK_NULL_HANDLE;
        VkShaderModule m_Module = VK_NULL_HANDLE;
    };
    class KLS_GraphicsPipelineResource_Vulkan final : public KLS_GraphicsPipelineResource
    {
    public:
        KLS_GraphicsPipelineResource_Vulkan(VkPipelineLayout layout, VkPipeline pipeline,
            std::vector<VkDescriptorSetLayout> setLayouts, KLS_PipelineVariantDescription description,
            std::function<void(VkPipeline, VkPipelineLayout, std::vector<VkDescriptorSetLayout>)> retire) noexcept
            : m_Layout(layout), m_Pipeline(pipeline), m_SetLayouts(std::move(setLayouts)),
              m_Description(std::move(description)), m_Retire(std::move(retire)) {}
        ~KLS_GraphicsPipelineResource_Vulkan() override
        {
            if (m_Retire && (m_Pipeline || m_Layout || !m_SetLayouts.empty()))
                m_Retire(m_Pipeline, m_Layout, std::move(m_SetLayouts));
        }
        VkPipeline getPipeline() const noexcept { return m_Pipeline; }
        VkPipelineLayout getLayout() const noexcept { return m_Layout; }
        const std::vector<VkDescriptorSetLayout>& getSetLayouts() const noexcept { return m_SetLayouts; }
        const KLS_PipelineVariantDescription& getDescription() const noexcept { return m_Description; }
    private:
        VkPipelineLayout m_Layout = VK_NULL_HANDLE;
        VkPipeline m_Pipeline = VK_NULL_HANDLE;
        std::vector<VkDescriptorSetLayout> m_SetLayouts;
        KLS_PipelineVariantDescription m_Description;
        std::function<void(VkPipeline, VkPipelineLayout, std::vector<VkDescriptorSetLayout>)> m_Retire;
    };

    class KLS_ResourceSetResource_Vulkan final : public KLS_ResourceSetResource
    {
    public:
        using Retire = std::function<void(VkDescriptorPool, std::vector<std::uint64_t>)>;

        KLS_ResourceSetResource_Vulkan(VkDescriptorPool pool, std::vector<VkDescriptorSet> sets,
            std::shared_ptr<const KLS_GraphicsPipelineResource> pipeline,
            std::vector<std::shared_ptr<const KLS_Texture_GPU>> textures,
            std::vector<std::uint64_t> bufferIds, Retire retire)
            : m_Pool(pool), m_Sets(std::move(sets)), m_Pipeline(std::move(pipeline)),
              m_Textures(std::move(textures)), m_BufferIds(std::move(bufferIds)), m_Retire(std::move(retire)) {}
        ~KLS_ResourceSetResource_Vulkan() override
        {
            if (m_Retire && m_Pool != VK_NULL_HANDLE)
                m_Retire(m_Pool, std::move(m_BufferIds));
        }
        const std::vector<VkDescriptorSet>& getSets() const noexcept { return m_Sets; }
        // Descriptor sets are interchangeable between pipelines whose descriptor layouts are identical,
        // which is how a direct and an instanced permutation of one shader share resource sets.
        bool matchesPipeline(const KLS_GraphicsPipelineResource* pipeline) const noexcept
        {
            if (m_Pipeline.get() == pipeline) return true;
            const auto* own = dynamic_cast<const KLS_GraphicsPipelineResource_Vulkan*>(m_Pipeline.get());
            const auto* other = dynamic_cast<const KLS_GraphicsPipelineResource_Vulkan*>(pipeline);
            return own != nullptr && other != nullptr && own->getDescription().m_ResourceBindings == other->getDescription().m_ResourceBindings;
        }
    private:
        VkDescriptorPool m_Pool = VK_NULL_HANDLE;
        std::vector<VkDescriptorSet> m_Sets;
        std::shared_ptr<const KLS_GraphicsPipelineResource> m_Pipeline;
        std::vector<std::shared_ptr<const KLS_Texture_GPU>> m_Textures;
        std::vector<std::uint64_t> m_BufferIds;
        Retire m_Retire;
    };
}
