#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Vulkan_MeshShaders.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <cstddef>
#include <iterator>

namespace KLS::core
{
    bool KLS_Driver_Vulkan::createMeshPipeline(SwapchainResources& resources, VkFormat)
    {
        const auto makeShader = [this](const std::uint32_t* code, std::size_t words, VkShaderModule& module)
        {
            VkShaderModuleCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            info.codeSize = words * sizeof(std::uint32_t);
            info.pCode = code;
            return vkCreateShaderModule(m_Device, &info, nullptr, &module) == VK_SUCCESS;
        };
        VkShaderModule vs = VK_NULL_HANDLE, fs = VK_NULL_HANDLE;
        if (!makeShader(meshshaders::g_MeshVertexSpirv, std::size(meshshaders::g_MeshVertexSpirv), vs) ||
            !makeShader(meshshaders::g_MeshFragmentSpirv, std::size(meshshaders::g_MeshFragmentSpirv), fs))
        {
            if (vs != VK_NULL_HANDLE) vkDestroyShaderModule(m_Device, vs, nullptr);
            if (fs != VK_NULL_HANDLE) vkDestroyShaderModule(m_Device, fs, nullptr);
            KLS_ERROR("Failed to create built-in mesh shader modules");
            return false;
        }
        VkPushConstantRange push{};
        push.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        push.size = sizeof(float) * 16;
        VkPipelineLayoutCreateInfo layout{};
        layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layout.pushConstantRangeCount = 1;
        layout.pPushConstantRanges = &push;
        VkResult result = vkCreatePipelineLayout(m_Device, &layout, nullptr, &resources.m_MeshPipelineLayout);
        if (result != VK_SUCCESS)
        {
            vkDestroyShaderModule(m_Device, vs, nullptr); vkDestroyShaderModule(m_Device, fs, nullptr);
            KLS_ERROR("Failed creating mesh pipeline layout: {}", static_cast<int>(result)); return false;
        }
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = vs; stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fs; stages[1].pName = "main";
        VkVertexInputBindingDescription binding{ 0, sizeof(KLS_Vertex), VK_VERTEX_INPUT_RATE_VERTEX };
        VkVertexInputAttributeDescription attrs[2]{};
        attrs[0] = { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_Position)) };
        attrs[1] = { 1, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(KLS_Vertex, m_Normal)) };
        VkPipelineVertexInputStateCreateInfo vertex{};
        vertex.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO; vertex.vertexBindingDescriptionCount = 1; vertex.pVertexBindingDescriptions = &binding; vertex.vertexAttributeDescriptionCount = 2; vertex.pVertexAttributeDescriptions = attrs;
        VkPipelineInputAssemblyStateCreateInfo assembly{}; assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO; assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{}; viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO; viewport.viewportCount = 1; viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{}; raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO; raster.polygonMode = VK_POLYGON_MODE_FILL; raster.cullMode = VK_CULL_MODE_NONE; raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; raster.lineWidth = 1.0f;
        VkPipelineMultisampleStateCreateInfo samples{}; samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO; samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{}; depth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO; depth.depthTestEnable = VK_TRUE; depth.depthWriteEnable = VK_TRUE; depth.depthCompareOp = VK_COMPARE_OP_LESS;
        VkPipelineColorBlendAttachmentState blendAttachment{}; blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo blend{}; blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO; blend.attachmentCount = 1; blend.pAttachments = &blendAttachment;
        const VkDynamicState states[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
        VkPipelineDynamicStateCreateInfo dynamic{}; dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO; dynamic.dynamicStateCount = 2; dynamic.pDynamicStates = states;
        VkGraphicsPipelineCreateInfo info{}; info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO; info.stageCount = 2; info.pStages = stages; info.pVertexInputState = &vertex; info.pInputAssemblyState = &assembly; info.pViewportState = &viewport; info.pRasterizationState = &raster; info.pMultisampleState = &samples; info.pDepthStencilState = &depth; info.pColorBlendState = &blend; info.pDynamicState = &dynamic; info.layout = resources.m_MeshPipelineLayout; info.renderPass = resources.m_RenderPass; info.subpass = 0;
        result = vkCreateGraphicsPipelines(m_Device, VK_NULL_HANDLE, 1, &info, nullptr, &resources.m_MeshPipeline);
        vkDestroyShaderModule(m_Device, vs, nullptr); vkDestroyShaderModule(m_Device, fs, nullptr);
        if (result != VK_SUCCESS)
        {
            vkDestroyPipelineLayout(m_Device, resources.m_MeshPipelineLayout, nullptr); resources.m_MeshPipelineLayout = VK_NULL_HANDLE;
            KLS_ERROR("Failed creating depth-tested mesh pipeline: {}", static_cast<int>(result)); return false;
        }
        return true;
    }
}