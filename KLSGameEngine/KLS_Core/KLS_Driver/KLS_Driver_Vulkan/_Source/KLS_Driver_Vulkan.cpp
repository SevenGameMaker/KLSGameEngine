#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Vulkan_QuadShaders.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Texture_Vulkan_GPU.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Mesh_Vulkan_GPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <memory>

namespace KLS
{
	namespace core
	{
		KLS_Driver_Vulkan::~KLS_Driver_Vulkan()
		{
			cleanup();
		}


		bool KLS_Driver_Vulkan::executeFrameGraph(KLS_Window& window, const KLS_FrameGraph& graph, std::uint64_t frameIndex)
{
    if (!graph.isCompiled() || graph.getBackbufferWindowId() != window.getId() || graph.getPassCount() < 2)
    {
        KLS_ERROR("Cannot execute an uncompiled framegraph or one targeting another window");
        return false;
    }
    bool hasPresentTransition = false;
    for (const KLS_FrameGraph::Transition& transition : graph.getTransitions())
    {
        if (transition.m_Resource == graph.getBackbuffer() && transition.m_After == KLS_FrameGraph::ResourceState::PRESENT)
        {
            hasPresentTransition = true;
            break;
        }
    }
    if (!hasPresentTransition)
    {
        KLS_ERROR("Framegraph backbuffer is missing its present transition");
        return false;
    }
    const KLS_FrameGraph::Pass* presentPass = graph.getPass(graph.getPassCount() - 1);
    if (presentPass == nullptr || presentPass->m_Type != KLS_FrameGraph::PassType::PRESENT)
    {
        KLS_ERROR("Compiled framegraph does not end with a present pass");
        return false;
    }
    return renderWindow(window, KLS_ClearColor{}, {}, &graph, frameIndex);
}
bool KLS_Driver_Vulkan::drawTexturedQuad(KLS_Window& window, const KLS_Texture_GPU& texture, const KLS_ClearColor& color)
		{
			const KLS_TexturedQuad quad{ &texture, 0.0f, 0.0f, 1.0f, 1.0f };
			return renderWindow(window, color, std::span<const KLS_TexturedQuad>(&quad, 1));
		}

		bool KLS_Driver_Vulkan::drawTexturedQuads(KLS_Window& window, std::span<const KLS_TexturedQuad> quads, const KLS_ClearColor& color)
		{
			return renderWindow(window, color, quads);
		}

		bool KLS_Driver_Vulkan::ensureQuadResources()
		{
			if (m_QuadPipelineLayout != VK_NULL_HANDLE)
			{
				return true;
			}

			const auto createShader = [this](const std::uint32_t* code, std::size_t bytes, VkShaderModule& module)
				{
					VkShaderModuleCreateInfo info{};
					info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
					info.codeSize = bytes;
					info.pCode = code;
					return vkCreateShaderModule(m_Device, &info, nullptr, &module);
				};

			VkResult result = createShader(quadshaders::g_QuadVertexSpirv, sizeof(quadshaders::g_QuadVertexSpirv), m_QuadVertexShader);
			if (result == VK_SUCCESS)
			{
				result = createShader(quadshaders::g_QuadFragmentSpirv, sizeof(quadshaders::g_QuadFragmentSpirv), m_QuadFragmentShader);
			}

			if (result == VK_SUCCESS)
			{
				VkSamplerCreateInfo samplerInfo{};
				samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
				samplerInfo.magFilter = VK_FILTER_LINEAR;
				samplerInfo.minFilter = VK_FILTER_LINEAR;
				samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
				samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				samplerInfo.maxLod = VK_LOD_CLAMP_NONE;
				result = vkCreateSampler(m_Device, &samplerInfo, nullptr, &m_QuadSampler);
			}

			if (result == VK_SUCCESS)
			{
				VkDescriptorSetLayoutBinding binding{};
				binding.binding = 0;
				binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				binding.descriptorCount = 1;
				binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
				VkDescriptorSetLayoutCreateInfo layoutInfo{};
				layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
				layoutInfo.bindingCount = 1;
				layoutInfo.pBindings = &binding;
				result = vkCreateDescriptorSetLayout(m_Device, &layoutInfo, nullptr, &m_QuadDescriptorSetLayout);
			}

			if (result == VK_SUCCESS)
			{
				VkDescriptorPoolSize poolSize{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 256 };
				VkDescriptorPoolCreateInfo poolInfo{};
				poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
				poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
				poolInfo.maxSets = 256;
				poolInfo.poolSizeCount = 1;
				poolInfo.pPoolSizes = &poolSize;
				result = vkCreateDescriptorPool(m_Device, &poolInfo, nullptr, &m_QuadDescriptorPool);
			}

			if (result == VK_SUCCESS)
			{
				VkPushConstantRange pushRange{ VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(float) * 2 };
				VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
				pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
				pipelineLayoutInfo.setLayoutCount = 1;
				pipelineLayoutInfo.pSetLayouts = &m_QuadDescriptorSetLayout;
				pipelineLayoutInfo.pushConstantRangeCount = 1;
				pipelineLayoutInfo.pPushConstantRanges = &pushRange;
				result = vkCreatePipelineLayout(m_Device, &pipelineLayoutInfo, nullptr, &m_QuadPipelineLayout);
			}

			if (result != VK_SUCCESS)
			{
				KLS_ERROR("Failed to create Vulkan textured-quad resources (VkResult {})", static_cast<int>(result));
				destroyQuadResources();
				return false;
			}
			return true;
		}

		void KLS_Driver_Vulkan::destroyQuadResources()
		{
			if (m_Device == VK_NULL_HANDLE)
			{
				return;
			}
			if (m_QuadPipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(m_Device, m_QuadPipelineLayout, nullptr); m_QuadPipelineLayout = VK_NULL_HANDLE; }
			if (m_QuadDescriptorPool != VK_NULL_HANDLE) { vkDestroyDescriptorPool(m_Device, m_QuadDescriptorPool, nullptr); m_QuadDescriptorPool = VK_NULL_HANDLE; }
			if (m_QuadDescriptorSetLayout != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(m_Device, m_QuadDescriptorSetLayout, nullptr); m_QuadDescriptorSetLayout = VK_NULL_HANDLE; }
			if (m_QuadSampler != VK_NULL_HANDLE) { vkDestroySampler(m_Device, m_QuadSampler, nullptr); m_QuadSampler = VK_NULL_HANDLE; }
			if (m_QuadFragmentShader != VK_NULL_HANDLE) { vkDestroyShaderModule(m_Device, m_QuadFragmentShader, nullptr); m_QuadFragmentShader = VK_NULL_HANDLE; }
			if (m_QuadVertexShader != VK_NULL_HANDLE) { vkDestroyShaderModule(m_Device, m_QuadVertexShader, nullptr); m_QuadVertexShader = VK_NULL_HANDLE; }
		}

		bool KLS_Driver_Vulkan::createQuadPipeline(SwapchainResources& resources)
		{
			if (!ensureQuadResources())
			{
				return false;
			}

			VkPipelineShaderStageCreateInfo stages[2]{};
			stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
			stages[0].module = m_QuadVertexShader;
			stages[0].pName = "main";
			stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
			stages[1].module = m_QuadFragmentShader;
			stages[1].pName = "main";

			VkPipelineVertexInputStateCreateInfo vertexInput{};
			vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
			VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
			inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
			inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
			VkPipelineViewportStateCreateInfo viewportState{};
			viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
			viewportState.viewportCount = 1;
			viewportState.scissorCount = 1;
			VkPipelineRasterizationStateCreateInfo rasterization{};
			rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
			rasterization.polygonMode = VK_POLYGON_MODE_FILL;
			rasterization.cullMode = VK_CULL_MODE_NONE;
			rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			rasterization.lineWidth = 1.0f;
			VkPipelineMultisampleStateCreateInfo multisample{};
			multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
			multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
			VkPipelineDepthStencilStateCreateInfo depthStencil{};
			depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
			// Textured UI quads do not participate in the scene depth test.
			depthStencil.depthTestEnable = VK_FALSE;
			depthStencil.depthWriteEnable = VK_FALSE;
			VkPipelineColorBlendAttachmentState blendAttachment{};
			blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
				VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
			VkPipelineColorBlendStateCreateInfo blend{};
			blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
			blend.attachmentCount = 1;
			blend.pAttachments = &blendAttachment;
			const VkDynamicState dynamicStates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
			VkPipelineDynamicStateCreateInfo dynamic{};
			dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
			dynamic.dynamicStateCount = 2;
			dynamic.pDynamicStates = dynamicStates;

			VkGraphicsPipelineCreateInfo pipelineInfo{};
			pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
			pipelineInfo.stageCount = 2;
			pipelineInfo.pStages = stages;
			pipelineInfo.pVertexInputState = &vertexInput;
			pipelineInfo.pInputAssemblyState = &inputAssembly;
			pipelineInfo.pViewportState = &viewportState;
			pipelineInfo.pRasterizationState = &rasterization;
			pipelineInfo.pMultisampleState = &multisample;
			pipelineInfo.pDepthStencilState = &depthStencil;
			pipelineInfo.pColorBlendState = &blend;
			pipelineInfo.pDynamicState = &dynamic;
			pipelineInfo.layout = m_QuadPipelineLayout;
			pipelineInfo.renderPass = resources.m_RenderPass;
			pipelineInfo.subpass = 0;
			const VkResult result = vkCreateGraphicsPipelines(m_Device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &resources.m_QuadPipeline);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateGraphicsPipelines for the textured quad failed with VkResult {}", static_cast<int>(result));
				resources.m_QuadPipeline = VK_NULL_HANDLE;
				return false;
			}
			return true;
		}

		bool KLS_Driver_Vulkan::ensureTextureDescriptor(KLS_Texture_Vulkan_GPU& texture)
		{
			if (texture.m_DescriptorSet != VK_NULL_HANDLE)
			{
				return true;
			}
			VkDescriptorSetAllocateInfo allocateInfo{};
			allocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
			allocateInfo.descriptorPool = m_QuadDescriptorPool;
			allocateInfo.descriptorSetCount = 1;
			allocateInfo.pSetLayouts = &m_QuadDescriptorSetLayout;
			const VkResult result = vkAllocateDescriptorSets(m_Device, &allocateInfo, &texture.m_DescriptorSet);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkAllocateDescriptorSets for texture failed with VkResult {}", static_cast<int>(result));
				texture.m_DescriptorSet = VK_NULL_HANDLE;
				return false;
			}

			VkDescriptorImageInfo imageInfo{ m_QuadSampler, texture.m_View, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
			VkWriteDescriptorSet write{};
			write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			write.dstSet = texture.m_DescriptorSet;
			write.dstBinding = 0;
			write.descriptorCount = 1;
			write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			write.pImageInfo = &imageInfo;
			vkUpdateDescriptorSets(m_Device, 1, &write, 0, nullptr);
			return true;
		}


		void KLS_Driver_Vulkan::releasePendingUpload(PendingUpload& upload)
		{
			if (upload.m_Fence != VK_NULL_HANDLE) { vkDestroyFence(m_Device, upload.m_Fence, nullptr); }
			if (upload.m_CommandBuffer != VK_NULL_HANDLE) { vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &upload.m_CommandBuffer); }
			if (upload.m_StagingBuffer != VK_NULL_HANDLE) { vkDestroyBuffer(m_Device, upload.m_StagingBuffer, nullptr); }
			if (upload.m_StagingMemory != VK_NULL_HANDLE) { vkFreeMemory(m_Device, upload.m_StagingMemory, nullptr); }
			upload = {};
		}

		// Caller must hold m_Mutex.
		void KLS_Driver_Vulkan::retirePendingUploads(bool waitForAll)
		{
			std::size_t kept = 0;
			for (auto& upload : m_PendingUploads)
			{
				const VkResult status = waitForAll
					? vkWaitForFences(m_Device, 1, &upload.m_Fence, VK_TRUE, UINT64_MAX)
					: vkGetFenceStatus(m_Device, upload.m_Fence);
				if (status == VK_NOT_READY)
				{
					m_PendingUploads[kept++] = upload;
				}
				else
				{
					releasePendingUpload(upload);
				}
			}
			m_PendingUploads.resize(kept);
		}

		void KLS_Driver_Vulkan::releaseRetiredTexture(RetiredTexture& retired)
		{
			if (retired.m_Fence != VK_NULL_HANDLE) { vkDestroyFence(m_Device, retired.m_Fence, nullptr); }
			if (retired.m_View != VK_NULL_HANDLE) { vkDestroyImageView(m_Device, retired.m_View, nullptr); }
			if (retired.m_DescriptorSet != VK_NULL_HANDLE && m_QuadDescriptorPool != VK_NULL_HANDLE)
			{
				vkFreeDescriptorSets(m_Device, m_QuadDescriptorPool, 1, &retired.m_DescriptorSet);
			}
			if (retired.m_Image != VK_NULL_HANDLE) { vkDestroyImage(m_Device, retired.m_Image, nullptr); }
			if (retired.m_Memory != VK_NULL_HANDLE) { vkFreeMemory(m_Device, retired.m_Memory, nullptr); }
			retired = {};
		}

		// Caller must hold m_Mutex.
		void KLS_Driver_Vulkan::collectRetiredTextures(bool waitForAll)
		{
			std::size_t kept = 0;
			for (auto& retired : m_RetiredTextures)
			{
				const VkResult status = waitForAll
					? vkWaitForFences(m_Device, 1, &retired.m_Fence, VK_TRUE, UINT64_MAX)
					: vkGetFenceStatus(m_Device, retired.m_Fence);
				if (status == VK_NOT_READY)
				{
					m_RetiredTextures[kept++] = retired;
				}
				else
				{
					releaseRetiredTexture(retired);
				}
			}
			m_RetiredTextures.resize(kept);
		}

	} // namespace core
} // namespace KLS


