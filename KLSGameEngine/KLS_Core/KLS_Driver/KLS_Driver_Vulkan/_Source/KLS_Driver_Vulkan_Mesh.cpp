#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Vulkan_QuadShaders.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Texture_Vulkan_GPU.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Mesh_Vulkan_GPU.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_VulkanPipelineResources.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <cstring>
#include <cstddef>
#include <limits>
#include <memory>
#include <map>

namespace KLS
{
	namespace core
	{

		std::unique_ptr<KLS_ShaderModuleResource> KLS_Driver_Vulkan::createShaderModuleResource(KLS_SHADER_BINARY_FORMAT format, std::span<const std::uint32_t> bytecode)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			if (m_Device == VK_NULL_HANDLE || format != KLS_SHADER_BINARY_FORMAT::KLS_SPIRV || bytecode.empty() || bytecode.front() != 0x07230203u || (bytecode.size_bytes() % 4) != 0)
			{
				KLS_ERROR("Cannot create Vulkan shader module from invalid SPIR-V or before device readiness");
				return nullptr;
			}
			VkShaderModuleCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
			info.codeSize = bytecode.size_bytes();
			info.pCode = bytecode.data();
			VkShaderModule module = VK_NULL_HANDLE;
			const VkResult result = vkCreateShaderModule(m_Device, &info, nullptr, &module);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateShaderModule failed: {}", static_cast<int>(result));
				return nullptr;
			}
			return std::make_unique<KLS_ShaderModuleResource_Vulkan>(m_Device, module);
		}
		std::unique_ptr<KLS_Mesh_GPU> KLS_Driver_Vulkan::createMeshResource(const KLS_UUID& uuid)
		{
			return std::make_unique<KLS_Mesh_Vulkan_GPU>(*this, uuid);
		}

		bool KLS_Driver_Vulkan::createMesh(KLS_Mesh_Vulkan_GPU& mesh, const KLS_MeshDescription& description)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);

			if (m_Device == VK_NULL_HANDLE ||
				mesh.m_VertexBuffer != VK_NULL_HANDLE ||
				mesh.m_IndexBuffer != VK_NULL_HANDLE ||
				description.m_VertexCount == 0 ||
				description.m_IndexCount == 0 ||
				description.m_SubMeshCount == 0 ||
				description.m_VertexStride == 0)
			{
				KLS_ERROR("Vulkan mesh creation received an invalid device, mesh, or description");
				return false;
			}

			if (description.m_VertexCount >
				std::numeric_limits<VkDeviceSize>::max() / description.m_VertexStride ||
				description.m_IndexCount >
				std::numeric_limits<VkDeviceSize>::max() / sizeof(std::uint32_t))
			{
				KLS_ERROR("Vulkan mesh buffer size overflow");
				return false;
			}

			mesh.m_VertexBufferSize =
				static_cast<VkDeviceSize>(description.m_VertexCount) * description.m_VertexStride;

			mesh.m_IndexBufferSize =
				static_cast<VkDeviceSize>(description.m_IndexCount) * sizeof(std::uint32_t);

			const auto createBuffer = [&](VkDeviceSize size,
				VkBufferUsageFlags usage,
				VkBuffer& buffer,
				VkDeviceMemory& memory) -> bool
				{
					VkBufferCreateInfo bufferInfo{};
					bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
					bufferInfo.size = size;
					bufferInfo.usage = usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
					bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

					VkResult result = vkCreateBuffer(
						m_Device, &bufferInfo, nullptr, &buffer);

					if (result != VK_SUCCESS)
					{
						KLS_ERROR("vkCreateBuffer for mesh failed with VkResult {}",
							static_cast<int>(result));
						return false;
					}

					VkMemoryRequirements requirements{};
					vkGetBufferMemoryRequirements(m_Device, buffer, &requirements);

					std::uint32_t memoryTypeIndex = 0;
					VkMemoryPropertyFlags memoryProperties = 0;

					if (!findMemoryType(
						requirements.memoryTypeBits,
						VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
						0,
						memoryTypeIndex,
						memoryProperties))
					{
						KLS_ERROR("No compatible device-local Vulkan memory type is available for a mesh buffer");
						vkDestroyBuffer(m_Device, buffer, nullptr);
						buffer = VK_NULL_HANDLE;
						return false;
					}

					VkMemoryAllocateInfo allocationInfo{};
					allocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
					allocationInfo.allocationSize = requirements.size;
					allocationInfo.memoryTypeIndex = memoryTypeIndex;

					result = vkAllocateMemory(m_Device, &allocationInfo, nullptr, &memory);

					if (result == VK_SUCCESS)
					{
						result = vkBindBufferMemory(m_Device, buffer, memory, 0);
					}

					if (result != VK_SUCCESS)
					{
						KLS_ERROR("Vulkan mesh buffer memory allocation/bind failed with VkResult {}",
							static_cast<int>(result));

						if (memory != VK_NULL_HANDLE)
						{
							vkFreeMemory(m_Device, memory, nullptr);
							memory = VK_NULL_HANDLE;
						}

						vkDestroyBuffer(m_Device, buffer, nullptr);
						buffer = VK_NULL_HANDLE;
						return false;
					}

					return true;
				};

			if (!createBuffer(
				mesh.m_VertexBufferSize,
				VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
				mesh.m_VertexBuffer,
				mesh.m_VertexMemory))
			{
				return false;
			}

			if (!createBuffer(
				mesh.m_IndexBufferSize,
				VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
				mesh.m_IndexBuffer,
				mesh.m_IndexMemory))
			{
				vkDestroyBuffer(m_Device, mesh.m_VertexBuffer, nullptr);
				vkFreeMemory(m_Device, mesh.m_VertexMemory, nullptr);

				mesh.m_VertexBuffer = VK_NULL_HANDLE;
				mesh.m_VertexMemory = VK_NULL_HANDLE;
				mesh.m_VertexBufferSize = 0;
				mesh.m_IndexBufferSize = 0;

				return false;
			}

			return true;
		}

		bool KLS_Driver_Vulkan::writeMesh(KLS_Mesh_Vulkan_GPU& destination,
			const KLS_MeshUploadDescription& description,
			std::span<const KLS_Vertex> vertices,
			std::span<const std::uint32_t> indices,
			std::span<const KLS_SubMesh> subMeshes)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			if (m_Device == VK_NULL_HANDLE || destination.m_VertexBuffer == VK_NULL_HANDLE ||
				destination.m_IndexBuffer == VK_NULL_HANDLE || vertices.empty() || indices.empty() || subMeshes.empty() ||
				description.m_VertexStride != sizeof(KLS_Vertex) ||
				description.m_VertexCount != vertices.size() || description.m_IndexCount != indices.size() ||
				description.m_SubMeshCount != subMeshes.size())
			{
				KLS_ERROR("Vulkan mesh upload received an invalid device, mesh, description, or source data");
				return false;
			}

			const std::size_t vertexBytes = vertices.size_bytes();
			const std::size_t indexBytes = indices.size_bytes();
			if (vertexBytes > destination.m_VertexBufferSize || indexBytes > destination.m_IndexBufferSize ||
				vertexBytes > std::numeric_limits<std::size_t>::max() - indexBytes)
			{
				KLS_ERROR("Vulkan mesh upload data does not fit the allocated buffers");
				return false;
			}
			for (const KLS_SubMesh& subMesh : subMeshes)
			{
				if (subMesh.m_LODs.size() != 3)
				{
					KLS_ERROR("Vulkan mesh upload received a submesh without three LODs");
					return false;
				}
				for (const KLS_MeshLOD& lod : subMesh.m_LODs)
				{
					if (lod.m_IndexCount == 0 || lod.m_IndexCount % 3 != 0 || lod.m_IndexOffset > indices.size() ||
						lod.m_IndexCount > indices.size() - lod.m_IndexOffset)
					{
						KLS_ERROR("Vulkan mesh upload received an invalid LOD index range");
						return false;
					}
				}
			}

			retirePendingUploads(false);
			const VkDeviceSize stagingSize = static_cast<VkDeviceSize>(vertexBytes + indexBytes);
			VkBuffer stagingBuffer = VK_NULL_HANDLE;
			VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
			VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
			VkFence fence = VK_NULL_HANDLE;
			const auto releaseTemporaryResources = [&]()
				{
					if (fence != VK_NULL_HANDLE) { vkDestroyFence(m_Device, fence, nullptr); fence = VK_NULL_HANDLE; }
					if (commandBuffer != VK_NULL_HANDLE) { vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &commandBuffer); commandBuffer = VK_NULL_HANDLE; }
					if (stagingBuffer != VK_NULL_HANDLE) { vkDestroyBuffer(m_Device, stagingBuffer, nullptr); stagingBuffer = VK_NULL_HANDLE; }
					if (stagingMemory != VK_NULL_HANDLE) { vkFreeMemory(m_Device, stagingMemory, nullptr); stagingMemory = VK_NULL_HANDLE; }
				};

			VkBufferCreateInfo stagingInfo{};
			stagingInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
			stagingInfo.size = stagingSize;
			stagingInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
			stagingInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			VkResult result = vkCreateBuffer(m_Device, &stagingInfo, nullptr, &stagingBuffer);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateBuffer for mesh staging failed with VkResult {}", static_cast<int>(result));
				return false;
			}

			VkMemoryRequirements requirements{};
			vkGetBufferMemoryRequirements(m_Device, stagingBuffer, &requirements);
			std::uint32_t memoryType = 0;
			VkMemoryPropertyFlags memoryProperties = 0;
			if (!findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
				VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, memoryType, memoryProperties))
			{
				KLS_ERROR("No host-visible memory type is available for Vulkan mesh upload");
				releaseTemporaryResources();
				return false;
			}
			VkMemoryAllocateInfo allocationInfo{};
			allocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			allocationInfo.allocationSize = requirements.size;
			allocationInfo.memoryTypeIndex = memoryType;
			result = vkAllocateMemory(m_Device, &allocationInfo, nullptr, &stagingMemory);
			if (result == VK_SUCCESS) { result = vkBindBufferMemory(m_Device, stagingBuffer, stagingMemory, 0); }
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("Vulkan mesh staging allocation/bind failed with VkResult {}", static_cast<int>(result));
				releaseTemporaryResources();
				return false;
			}

			void* mapped = nullptr;
			result = vkMapMemory(m_Device, stagingMemory, 0, VK_WHOLE_SIZE, 0, &mapped);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkMapMemory for mesh staging failed with VkResult {}", static_cast<int>(result));
				releaseTemporaryResources();
				return false;
			}
			std::memcpy(mapped, vertices.data(), vertexBytes);
			std::memcpy(static_cast<std::byte*>(mapped) + vertexBytes, indices.data(), indexBytes);
			if ((memoryProperties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0)
			{
				VkMappedMemoryRange range{};
				range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
				range.memory = stagingMemory;
				range.offset = 0;
				range.size = VK_WHOLE_SIZE;
				result = vkFlushMappedMemoryRanges(m_Device, 1, &range);
			}
			vkUnmapMemory(m_Device, stagingMemory);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkFlushMappedMemoryRanges for mesh staging failed with VkResult {}", static_cast<int>(result));
				releaseTemporaryResources();
				return false;
			}

			VkCommandBufferAllocateInfo commandAllocationInfo{};
			commandAllocationInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
			commandAllocationInfo.commandPool = m_CommandPool;
			commandAllocationInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			commandAllocationInfo.commandBufferCount = 1;
			result = vkAllocateCommandBuffers(m_Device, &commandAllocationInfo, &commandBuffer);
			VkCommandBufferBeginInfo beginInfo{};
			beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
			beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
			if (result == VK_SUCCESS) { result = vkBeginCommandBuffer(commandBuffer, &beginInfo); }
			if (result == VK_SUCCESS)
			{
				VkBufferMemoryBarrier beforeCopies[2]{};
				for (auto& barrier : beforeCopies)
				{
					barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
					barrier.srcAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
					barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
					barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
					barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
				}
				beforeCopies[0].buffer = destination.m_VertexBuffer;
				beforeCopies[0].size = VK_WHOLE_SIZE;
				beforeCopies[1].buffer = destination.m_IndexBuffer;
				beforeCopies[1].size = VK_WHOLE_SIZE;
				vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
					0, 0, nullptr, 2, beforeCopies, 0, nullptr);

				VkBufferCopy vertexCopy{};
				vertexCopy.size = static_cast<VkDeviceSize>(vertexBytes);
				vkCmdCopyBuffer(commandBuffer, stagingBuffer, destination.m_VertexBuffer, 1, &vertexCopy);
				VkBufferCopy indexCopy{};
				indexCopy.srcOffset = static_cast<VkDeviceSize>(vertexBytes);
				indexCopy.size = static_cast<VkDeviceSize>(indexBytes);
				vkCmdCopyBuffer(commandBuffer, stagingBuffer, destination.m_IndexBuffer, 1, &indexCopy);

				VkBufferMemoryBarrier afterCopies[2]{};
				for (auto& barrier : afterCopies)
				{
					barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
					barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
					barrier.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
					barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
					barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
				}
				afterCopies[0].buffer = destination.m_VertexBuffer;
				afterCopies[0].size = VK_WHOLE_SIZE;
				afterCopies[1].buffer = destination.m_IndexBuffer;
				afterCopies[1].size = VK_WHOLE_SIZE;
				vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
					0, 0, nullptr, 2, afterCopies, 0, nullptr);
				result = vkEndCommandBuffer(commandBuffer);
			}

			VkFenceCreateInfo fenceInfo{};
			fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
			if (result == VK_SUCCESS) { result = vkCreateFence(m_Device, &fenceInfo, nullptr, &fence); }
			if (result == VK_SUCCESS)
			{
				VkSubmitInfo submitInfo{};
				submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
				submitInfo.commandBufferCount = 1;
				submitInfo.pCommandBuffers = &commandBuffer;
				result = vkQueueSubmit(m_GraphicsQueue, 1, &submitInfo, fence);
			}
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("Vulkan mesh upload failed with VkResult {}", static_cast<int>(result));
				releaseTemporaryResources();
				return false;
			}

			// Retain staging allocations until the GPU has finished reading from them.
			m_PendingUploads.push_back({ fence, commandBuffer, stagingBuffer, stagingMemory });
			return true;
		}
		bool KLS_Driver_Vulkan::destroyMesh(KLS_Mesh_Vulkan_GPU& mesh)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);

			if (m_Device == VK_NULL_HANDLE)
			{
				KLS_ERROR("Vulkan mesh destruction received an invalid device");
				return false;
			}

			if (mesh.m_VertexBuffer == VK_NULL_HANDLE &&
				mesh.m_IndexBuffer == VK_NULL_HANDLE)
			{
				return true;
			}

			retirePendingUploads(false);
			collectRetiredMeshes(false);

			RetiredMesh retired{};
			retired.m_VertexBuffer = mesh.m_VertexBuffer;
			retired.m_VertexMemory = mesh.m_VertexMemory;
			retired.m_IndexBuffer = mesh.m_IndexBuffer;
			retired.m_IndexMemory = mesh.m_IndexMemory;

			VkFenceCreateInfo fenceInfo{};
			fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;

			bool deferred =
				vkCreateFence(m_Device, &fenceInfo, nullptr, &retired.m_Fence) == VK_SUCCESS;

			if (deferred &&
				vkQueueSubmit(m_GraphicsQueue, 0, nullptr, retired.m_Fence) != VK_SUCCESS)
			{
				vkDestroyFence(m_Device, retired.m_Fence, nullptr);
				retired.m_Fence = VK_NULL_HANDLE;
				deferred = false;
			}

			if (deferred)
			{
				m_RetiredMeshes.push_back(retired);
			}
			else
			{
				// Fallback: ensure previously submitted work has finished.
				vkDeviceWaitIdle(m_Device);
				releaseRetiredMesh(retired);
			}

			mesh.m_VertexBuffer = VK_NULL_HANDLE;
			mesh.m_VertexMemory = VK_NULL_HANDLE;
			mesh.m_IndexBuffer = VK_NULL_HANDLE;
			mesh.m_IndexMemory = VK_NULL_HANDLE;

			mesh.m_VertexBufferSize = 0;
			mesh.m_IndexBufferSize = 0;
			mesh.m_VertexCount = 0;
			mesh.m_IndexCount = 0;
			mesh.m_SubMeshCount = 0;
			mesh.m_SubMeshes.clear();

			return true;
		}

		void KLS_Driver_Vulkan::releaseRetiredMesh(RetiredMesh& retired)
		{
			if (m_Device == VK_NULL_HANDLE)
			{
				return;
			}

			if (retired.m_Fence != VK_NULL_HANDLE)
			{
				vkDestroyFence(m_Device, retired.m_Fence, nullptr);
				retired.m_Fence = VK_NULL_HANDLE;
			}

			if (retired.m_VertexBuffer != VK_NULL_HANDLE)
			{
				vkDestroyBuffer(m_Device, retired.m_VertexBuffer, nullptr);
				retired.m_VertexBuffer = VK_NULL_HANDLE;
			}

			if (retired.m_IndexBuffer != VK_NULL_HANDLE)
			{
				vkDestroyBuffer(m_Device, retired.m_IndexBuffer, nullptr);
				retired.m_IndexBuffer = VK_NULL_HANDLE;
			}

			if (retired.m_VertexMemory != VK_NULL_HANDLE)
			{
				vkFreeMemory(m_Device, retired.m_VertexMemory, nullptr);
				retired.m_VertexMemory = VK_NULL_HANDLE;
			}

			if (retired.m_IndexMemory != VK_NULL_HANDLE)
			{
				vkFreeMemory(m_Device, retired.m_IndexMemory, nullptr);
				retired.m_IndexMemory = VK_NULL_HANDLE;
			}
		}

		void KLS_Driver_Vulkan::collectRetiredMeshes(bool waitForAll)
		{
			auto it = m_RetiredMeshes.begin();

			while (it != m_RetiredMeshes.end())
			{
				VkResult result = waitForAll
					? vkWaitForFences(m_Device, 1, &it->m_Fence, VK_TRUE, UINT64_MAX)
					: vkGetFenceStatus(m_Device, it->m_Fence);

				if (result == VK_SUCCESS)
				{
					releaseRetiredMesh(*it);
					it = m_RetiredMeshes.erase(it);
				}
				else if (result == VK_NOT_READY && !waitForAll)
				{
					++it;
				}
				else
				{
					KLS_ERROR("Failed while collecting retired Vulkan meshes; VkResult {}",
						static_cast<int>(result));
					++it;
				}
			}
		}

	}
}




namespace KLS::core
{
    namespace
    {


        VkShaderStageFlagBits toVkStage(KLS_SHADER_STAGE stage)
        {
            switch (stage)
            {
            case KLS_SHADER_STAGE::KLS_VERTEX: return VK_SHADER_STAGE_VERTEX_BIT;
            case KLS_SHADER_STAGE::KLS_FRAGMENT: return VK_SHADER_STAGE_FRAGMENT_BIT;
            default: return static_cast<VkShaderStageFlagBits>(0);
            }
        }
        VkFormat toVkVertexFormat(KLS_VERTEX_ELEMENT_FORMAT format)
        {
            switch (format)
            {
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT1: return VK_FORMAT_R32_SFLOAT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT2: return VK_FORMAT_R32G32_SFLOAT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT3: return VK_FORMAT_R32G32B32_SFLOAT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT4: return VK_FORMAT_R32G32B32A32_SFLOAT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT1: return VK_FORMAT_R32_SINT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT2: return VK_FORMAT_R32G32_SINT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT3: return VK_FORMAT_R32G32B32_SINT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT4: return VK_FORMAT_R32G32B32A32_SINT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT1: return VK_FORMAT_R32_UINT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT2: return VK_FORMAT_R32G32_UINT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT3: return VK_FORMAT_R32G32B32_UINT;
            case KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT4: return VK_FORMAT_R32G32B32A32_UINT;
            default: return VK_FORMAT_UNDEFINED;
            }
        }
        VkPrimitiveTopology toVkTopology(KLS_PIPELINE_TOPOLOGY topology)
        {
            switch (topology)
            {
            case KLS_PIPELINE_TOPOLOGY::KLS_TRIANGLE_LIST: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            case KLS_PIPELINE_TOPOLOGY::KLS_TRIANGLE_STRIP: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
            case KLS_PIPELINE_TOPOLOGY::KLS_LINE_LIST: return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
            case KLS_PIPELINE_TOPOLOGY::KLS_POINT_LIST: return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
            default: return VK_PRIMITIVE_TOPOLOGY_MAX_ENUM;
            }
        }
        VkShaderStageFlags toVkStageFlags(std::uint32_t stages)
        {
            VkShaderStageFlags result = 0;
            if (stages & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_VERTEX)) result |= VK_SHADER_STAGE_VERTEX_BIT;
            if (stages & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_HULL)) result |= VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
            if (stages & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_DOMAIN)) result |= VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
            if (stages & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_GEOMETRY)) result |= VK_SHADER_STAGE_GEOMETRY_BIT;
            if (stages & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_FRAGMENT)) result |= VK_SHADER_STAGE_FRAGMENT_BIT;
            if (stages & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_COMPUTE)) result |= VK_SHADER_STAGE_COMPUTE_BIT;
            return result;
        }
        VkFormat toVkTargetFormat(KLS_RENDER_TARGET_FORMAT format)
        {
            switch (format)
            {
            case KLS_RENDER_TARGET_FORMAT::KLS_RGBA8_UNORM: return VK_FORMAT_R8G8B8A8_UNORM;
            case KLS_RENDER_TARGET_FORMAT::KLS_RGBA8_SRGB: return VK_FORMAT_R8G8B8A8_SRGB;
            case KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_UNORM: return VK_FORMAT_B8G8R8A8_UNORM;
            case KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_SRGB: return VK_FORMAT_B8G8R8A8_SRGB;
            case KLS_RENDER_TARGET_FORMAT::KLS_RGBA16_FLOAT: return VK_FORMAT_R16G16B16A16_SFLOAT;
            case KLS_RENDER_TARGET_FORMAT::KLS_D32_FLOAT: return VK_FORMAT_D32_SFLOAT;
            case KLS_RENDER_TARGET_FORMAT::KLS_D24_UNORM_S8: return VK_FORMAT_D24_UNORM_S8_UINT;
            default: return VK_FORMAT_UNDEFINED;
            }
        }
    }

    void KLS_Driver_Vulkan::retirePipeline(VkPipeline pipeline, VkPipelineLayout layout, std::vector<VkDescriptorSetLayout> setLayouts)
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_RetiredPipelines.push_back({ pipeline, layout, std::move(setLayouts) });
    }

    void KLS_Driver_Vulkan::retireResourceSet(VkDescriptorPool pool, std::vector<std::uint64_t> bufferIds)
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_RetiredResourceSets.push_back({ pool, std::move(bufferIds) });
    }

    void KLS_Driver_Vulkan::collectRetiredPipelines(bool waitForAll)
    {
        if (!waitForAll)
        {
            for (const auto& entry : m_Swapchains)
            {
                for (const auto& frame : entry.second.m_FrameResources)
                {
                    if (frame.m_InFlightFence != VK_NULL_HANDLE && vkGetFenceStatus(m_Device, frame.m_InFlightFence) != VK_SUCCESS) return;
                }
            }
        }
        for (const auto& retired : m_RetiredResourceSets)
        {
            if (retired.m_Pool != VK_NULL_HANDLE) vkDestroyDescriptorPool(m_Device, retired.m_Pool, nullptr);
            for (std::uint64_t id : retired.m_BufferIds) releaseBufferResourceSetReference(id);
        }
        m_RetiredResourceSets.clear();
        for (const auto& retired : m_RetiredPipelines)
        {
            if (retired.m_Pipeline != VK_NULL_HANDLE) vkDestroyPipeline(m_Device, retired.m_Pipeline, nullptr);
            if (retired.m_Layout != VK_NULL_HANDLE) vkDestroyPipelineLayout(m_Device, retired.m_Layout, nullptr);
            for (VkDescriptorSetLayout setLayout : retired.m_SetLayouts)
                if (setLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(m_Device, setLayout, nullptr);
        }
        m_RetiredPipelines.clear();
    }

    std::shared_ptr<KLS_GraphicsPipelineResource> KLS_Driver_Vulkan::createGraphicsPipelineResource(KLS_WindowId windowId,
        const KLS_PipelineVariantDescription& d, std::span<const KLS_ShaderModuleBinding> modules)
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        const auto swap = m_Swapchains.find(windowId);
        if (m_Device == VK_NULL_HANDLE || swap == m_Swapchains.end() || modules.empty() || d.m_ColorFormats.size() != 1)
        {
            return {};
        }
        std::vector<VkPipelineShaderStageCreateInfo> stages;
        stages.reserve(modules.size());
        bool hasVertex = false, hasFragment = false;
        for (const auto& binding : modules)
        {
            const auto* module = dynamic_cast<const KLS_ShaderModuleResource_Vulkan*>(binding.m_Module.get());
            const VkShaderStageFlagBits stage = toVkStage(binding.m_Stage);
            if (module == nullptr || stage == 0 || binding.m_EntryPoint.empty()) { KLS_ERROR("Vulkan pipeline received an invalid shader stage module"); return {}; }
            hasVertex |= stage == VK_SHADER_STAGE_VERTEX_BIT;
            hasFragment |= stage == VK_SHADER_STAGE_FRAGMENT_BIT;
            VkPipelineShaderStageCreateInfo info{}; info.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            info.stage = stage; info.module = module->getModule(); info.pName = binding.m_EntryPoint.c_str(); stages.push_back(info);
        }
        // Shader module handles are private to the backend resource. Use the native handle through its backend-local representation.
        if (!hasVertex || !hasFragment || toVkTopology(d.m_Topology) == VK_PRIMITIVE_TOPOLOGY_MAX_ENUM ||
            toVkTargetFormat(d.m_ColorFormats[0]) == VK_FORMAT_UNDEFINED || toVkTargetFormat(d.m_ColorFormats[0]) != swap->second.m_ColorFormat ||
            (d.m_DepthMode != KLS_PIPELINE_DEPTH_MODE::KLS_DISABLED && toVkTargetFormat(d.m_DepthFormat) != swap->second.m_DepthFormat))
        { return {}; }
        if (d.m_SampleCount != 1) { KLS_ERROR("Vulkan swapchain pipelines currently support sample count 1"); return {}; }

        std::vector<VkVertexInputBindingDescription> bindings;
        for (const auto& b : d.m_VertexBindings) bindings.push_back({ b.m_Binding, b.m_Stride, b.m_Rate == KLS_VERTEX_RATE::KLS_PER_INSTANCE ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX });
        std::vector<VkVertexInputAttributeDescription> attributes;
        for (const auto& a : d.m_VertexAttributes)
        {
            const VkFormat f = toVkVertexFormat(a.m_Format); if (f == VK_FORMAT_UNDEFINED) { KLS_ERROR("Unsupported Vulkan vertex attribute format"); return {}; }
            attributes.push_back({ a.m_Location, a.m_Binding, f, a.m_Offset });
        }
        std::uint32_t maxSet = 0;
        if (!d.m_ResourceBindings.empty())
        {
            for (const auto& binding : d.m_ResourceBindings) maxSet = std::max(maxSet, binding.m_Set);
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(m_PhysicalDevice, &properties);
            if (maxSet >= properties.limits.maxBoundDescriptorSets) { KLS_ERROR("Reflected shader descriptor set index exceeds device limits"); return {}; }
        }
        std::vector<VkDescriptorSetLayout> setLayouts(d.m_ResourceBindings.empty() ? 0 : static_cast<std::size_t>(maxSet) + 1, VK_NULL_HANDLE);
        const auto toVkDescriptorType = [](KLS_RESOURCE_BINDING_TYPE type) -> VkDescriptorType
        {
            switch (type)
            {
            case KLS_RESOURCE_BINDING_TYPE::KLS_UNIFORM_BUFFER: return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_STORAGE_BUFFER: return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE: return VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
            case KLS_RESOURCE_BINDING_TYPE::KLS_STORAGE_IMAGE: return VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            case KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLER: return VK_DESCRIPTOR_TYPE_SAMPLER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_COMBINED_IMAGE_SAMPLER: return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_UNIFORM_TEXEL_BUFFER: return VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_STORAGE_TEXEL_BUFFER: return VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_INPUT_ATTACHMENT: return VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
            default: return VK_DESCRIPTOR_TYPE_MAX_ENUM;
            }
        };
        bool setLayoutsSucceeded = true;
        for (std::size_t setIndex = 0; setIndex < setLayouts.size() && setLayoutsSucceeded; ++setIndex)
        {
            const std::uint32_t set = static_cast<std::uint32_t>(setIndex);
            std::vector<VkDescriptorSetLayoutBinding> nativeBindings;
            for (const auto& binding : d.m_ResourceBindings)
            {
                if (binding.m_Set != set) continue;
                const VkDescriptorType type = toVkDescriptorType(binding.m_Type);
                if (type == VK_DESCRIPTOR_TYPE_MAX_ENUM || binding.m_Count == 0 || binding.m_StageMask == 0)
                { setLayoutsSucceeded = false; break; }
                VkDescriptorSetLayoutBinding native{};
                native.binding = binding.m_Binding; native.descriptorType = type; native.descriptorCount = binding.m_Count;
                native.stageFlags = toVkStageFlags(binding.m_StageMask);
                if (native.stageFlags == 0) { setLayoutsSucceeded = false; break; }
                nativeBindings.push_back(native);
            }
            if (!setLayoutsSucceeded) break;
            VkDescriptorSetLayoutCreateInfo setInfo{}; setInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            setInfo.bindingCount = static_cast<std::uint32_t>(nativeBindings.size()); setInfo.pBindings = nativeBindings.data();
            if (vkCreateDescriptorSetLayout(m_Device, &setInfo, nullptr, &setLayouts[setIndex]) != VK_SUCCESS) setLayoutsSucceeded = false;
        }
        if (!setLayoutsSucceeded)
        {
            for (VkDescriptorSetLayout setLayout : setLayouts) if (setLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(m_Device, setLayout, nullptr);
            KLS_ERROR("Failed creating Vulkan descriptor-set layouts for reflected shader resources"); return {};
        }
        VkPushConstantRange push{}; push.stageFlags = toVkStageFlags(d.m_PushConstantStageMask); push.size = d.m_PushConstantSize;
        VkPipelineLayoutCreateInfo layoutInfo{}; layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layoutInfo.setLayoutCount = static_cast<std::uint32_t>(setLayouts.size()); layoutInfo.pSetLayouts = setLayouts.data();
        if (push.size) { layoutInfo.pushConstantRangeCount = 1; layoutInfo.pPushConstantRanges = &push; }
        VkPipelineLayout layout = VK_NULL_HANDLE;
        if (vkCreatePipelineLayout(m_Device, &layoutInfo, nullptr, &layout) != VK_SUCCESS)
        {
            for (VkDescriptorSetLayout setLayout : setLayouts) if (setLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(m_Device, setLayout, nullptr);
            KLS_ERROR("vkCreatePipelineLayout failed for shader pipeline"); return {};
        }
        VkPipelineVertexInputStateCreateInfo vertex{}; vertex.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertex.vertexBindingDescriptionCount = static_cast<std::uint32_t>(bindings.size()); vertex.pVertexBindingDescriptions = bindings.data();
        vertex.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size()); vertex.pVertexAttributeDescriptions = attributes.data();
        VkPipelineInputAssemblyStateCreateInfo assembly{}; assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO; assembly.topology = toVkTopology(d.m_Topology);
        VkPipelineViewportStateCreateInfo viewport{}; viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO; viewport.viewportCount = 1; viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{}; raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.polygonMode = VK_POLYGON_MODE_FILL; raster.lineWidth = 1.0f;
        switch (d.m_CullMode) { case KLS_PIPELINE_CULL_MODE::KLS_NONE: raster.cullMode = VK_CULL_MODE_NONE; break; case KLS_PIPELINE_CULL_MODE::KLS_FRONT: raster.cullMode = VK_CULL_MODE_FRONT_BIT; break; case KLS_PIPELINE_CULL_MODE::KLS_BACK: raster.cullMode = VK_CULL_MODE_BACK_BIT; break; case KLS_PIPELINE_CULL_MODE::KLS_FRONT_AND_BACK: raster.cullMode = VK_CULL_MODE_FRONT_AND_BACK; break; }
        raster.frontFace = d.m_FrontFace == KLS_PIPELINE_FRONT_FACE::KLS_CLOCKWISE ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE;
        VkPipelineMultisampleStateCreateInfo samples{}; samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO; samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{}; depth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depth.depthTestEnable = d.m_DepthMode == KLS_PIPELINE_DEPTH_MODE::KLS_DISABLED ? VK_FALSE : VK_TRUE;
        depth.depthWriteEnable = d.m_DepthMode == KLS_PIPELINE_DEPTH_MODE::KLS_READ_WRITE ? VK_TRUE : VK_FALSE; depth.depthCompareOp = VK_COMPARE_OP_LESS;
        VkPipelineColorBlendAttachmentState blendAttachment{}; blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
        blendAttachment.blendEnable = d.m_BlendMode == KLS_PIPELINE_BLEND_MODE::KLS_ALPHA;
        if (blendAttachment.blendEnable) { blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; blendAttachment.colorBlendOp = VK_BLEND_OP_ADD; blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD; }
        VkPipelineColorBlendStateCreateInfo blend{}; blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO; blend.attachmentCount = 1; blend.pAttachments = &blendAttachment;
        const VkDynamicState dynamicStates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
        VkPipelineDynamicStateCreateInfo dynamic{}; dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO; dynamic.dynamicStateCount = 2; dynamic.pDynamicStates = dynamicStates;
        VkGraphicsPipelineCreateInfo info{}; info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO; info.stageCount = static_cast<std::uint32_t>(stages.size()); info.pStages = stages.data();
        info.pVertexInputState = &vertex; info.pInputAssemblyState = &assembly; info.pViewportState = &viewport; info.pRasterizationState = &raster; info.pMultisampleState = &samples;
        info.pDepthStencilState = &depth; info.pColorBlendState = &blend; info.pDynamicState = &dynamic; info.layout = layout; info.renderPass = swap->second.m_RenderPass;
        VkPipeline pipeline = VK_NULL_HANDLE;
        if (vkCreateGraphicsPipelines(m_Device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline) != VK_SUCCESS)
        {
            vkDestroyPipelineLayout(m_Device, layout, nullptr);
            for (VkDescriptorSetLayout setLayout : setLayouts) if (setLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(m_Device, setLayout, nullptr);
            KLS_ERROR("vkCreateGraphicsPipelines failed"); return {};
        }
        KLS_INFO("Created Vulkan graphics pipeline for shader {} revision {} on window {}", d.m_ShaderAsset.toString(), d.m_ShaderRevision, windowId);
        auto resource = std::make_shared<KLS_GraphicsPipelineResource_Vulkan>(layout, pipeline, std::move(setLayouts), d,
            [this](VkPipeline oldPipeline, VkPipelineLayout oldLayout, std::vector<VkDescriptorSetLayout> oldSetLayouts)
            { retirePipeline(oldPipeline, oldLayout, std::move(oldSetLayouts)); });
        retainGraphicsPipeline(resource);
        return resource;
    }
    std::shared_ptr<KLS_ResourceSetResource> KLS_Driver_Vulkan::createResourceSet(
        const std::shared_ptr<const KLS_GraphicsPipelineResource>& pipeline,
        std::span<const KLS_ResourceBindingValue> values)
    {
        std::unique_lock<std::mutex> lock(m_Mutex);
        const auto* nativePipeline = dynamic_cast<const KLS_GraphicsPipelineResource_Vulkan*>(pipeline.get());
        if (m_Device == VK_NULL_HANDLE || nativePipeline == nullptr || values.empty())
        {
            KLS_ERROR("Vulkan resource-set creation requires a live Vulkan pipeline and at least one binding");
            return {};
        }
        const auto& description = nativePipeline->getDescription();
        const auto& setLayouts = nativePipeline->getSetLayouts();
        if (description.m_ResourceBindings.empty() || setLayouts.empty())
        {
            KLS_ERROR("Cannot create a resource set for a pipeline without descriptor bindings");
            return {};
        }
        const auto toVkDescriptorType = [](KLS_RESOURCE_BINDING_TYPE type) -> VkDescriptorType
        {
            switch (type)
            {
            case KLS_RESOURCE_BINDING_TYPE::KLS_UNIFORM_BUFFER: return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_STORAGE_BUFFER: return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE: return VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
            case KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLER: return VK_DESCRIPTOR_TYPE_SAMPLER;
            case KLS_RESOURCE_BINDING_TYPE::KLS_COMBINED_IMAGE_SAMPLER: return VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            default: return VK_DESCRIPTOR_TYPE_MAX_ENUM;
            }
        };
        std::map<VkDescriptorType, std::uint32_t> poolCounts;
        std::uint64_t expectedValueCount = 0;
        for (const auto& binding : description.m_ResourceBindings)
        {
            const VkDescriptorType type = toVkDescriptorType(binding.m_Type);
            if (type == VK_DESCRIPTOR_TYPE_MAX_ENUM || binding.m_Count == 0)
            {
                KLS_ERROR("Vulkan resource sets support uniform/storage buffers, sampled images, samplers, and combined image samplers");
                return {};
            }
            if (poolCounts[type] > std::numeric_limits<std::uint32_t>::max() - binding.m_Count)
            {
                KLS_ERROR("Vulkan resource-set descriptor count exceeds device limits");
                return {};
            }
            poolCounts[type] += binding.m_Count;
            expectedValueCount += binding.m_Count;
        }
        if (expectedValueCount != values.size())
        {
            KLS_ERROR("Resource sets must populate every reflected descriptor array element exactly once");
            return {};
        }
        for (const auto& value : values)
        {
            const auto layout = std::find_if(description.m_ResourceBindings.begin(), description.m_ResourceBindings.end(),
                [&value](const auto& candidate) { return candidate.m_Set == value.m_Set && candidate.m_Binding == value.m_Binding; });
            const auto duplicates = std::count_if(values.begin(), values.end(), [&value](const auto& other)
                { return other.m_Set == value.m_Set && other.m_Binding == value.m_Binding && other.m_ArrayElement == value.m_ArrayElement; });
            if (layout == description.m_ResourceBindings.end() || layout->m_Type != value.m_Type ||
                value.m_ArrayElement >= layout->m_Count || duplicates != 1)
            {
                KLS_ERROR("Resource-set values contain an unknown, incompatible, or duplicate descriptor element");
                return {};
            }
        }
        for (const auto& binding : description.m_ResourceBindings)
            for (std::uint32_t element = 0; element < binding.m_Count; ++element)
                if (std::find_if(values.begin(), values.end(), [&binding, element](const auto& value)
                    { return value.m_Set == binding.m_Set && value.m_Binding == binding.m_Binding && value.m_ArrayElement == element; }) == values.end())
                {
                    KLS_ERROR("Resource-set descriptor array contains an unpopulated element");
                    return {};
                }

        if (m_QuadSampler == VK_NULL_HANDLE && !ensureQuadResources())
        {
            KLS_ERROR("Resource sets require the Vulkan default sampler");
            return {};
        }
        std::vector<VkDescriptorPoolSize> poolSizes;
        for (const auto& [type, count] : poolCounts) poolSizes.push_back({ type, count });
        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.maxSets = static_cast<std::uint32_t>(setLayouts.size());
        poolInfo.poolSizeCount = static_cast<std::uint32_t>(poolSizes.size());
        poolInfo.pPoolSizes = poolSizes.data();
        VkDescriptorPool pool = VK_NULL_HANDLE;
        if (vkCreateDescriptorPool(m_Device, &poolInfo, nullptr, &pool) != VK_SUCCESS)
        {
            KLS_ERROR("Failed creating Vulkan descriptor pool for resource set");
            return {};
        }
        std::vector<VkDescriptorSet> sets(setLayouts.size(), VK_NULL_HANDLE);
        VkDescriptorSetAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocate.descriptorPool = pool;
        allocate.descriptorSetCount = static_cast<std::uint32_t>(setLayouts.size());
        allocate.pSetLayouts = setLayouts.data();
        if (vkAllocateDescriptorSets(m_Device, &allocate, sets.data()) != VK_SUCCESS)
        {
            vkDestroyDescriptorPool(m_Device, pool, nullptr);
            KLS_ERROR("Failed allocating Vulkan descriptor sets");
            return {};
        }
        std::vector<std::shared_ptr<const KLS_Texture_GPU>> textures;
        std::vector<std::uint64_t> retainedBufferIds;
        std::vector<VkDescriptorImageInfo> imageInfos;
        std::vector<VkDescriptorBufferInfo> bufferInfos;
        std::vector<VkWriteDescriptorSet> writes;
        imageInfos.reserve(values.size());
        bufferInfos.reserve(values.size());
        writes.reserve(values.size());
        bool succeeded = true;
        for (const auto& value : values)
        {
            const VkDescriptorType type = toVkDescriptorType(value.m_Type);
            VkWriteDescriptorSet write{};
            write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet = sets[value.m_Set];
            write.dstBinding = value.m_Binding;
            write.dstArrayElement = value.m_ArrayElement;
            write.descriptorCount = 1;
            write.descriptorType = type;
            if (type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER || type == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER)
            {
                if (!value.m_Buffer.isValid() || value.m_Texture) { succeeded = false; break; }
                VkDescriptorBufferInfo info{};
                const VkDeviceSize range = value.m_BufferRange == 0
                    ? static_cast<VkDeviceSize>(value.m_Buffer.m_Size - value.m_BufferOffset)
                    : static_cast<VkDeviceSize>(value.m_BufferRange);
                if (!retainBufferForResourceSet(value.m_Buffer, type,
                    static_cast<VkDeviceSize>(value.m_BufferOffset), range, info))
                { succeeded = false; break; }
                retainedBufferIds.push_back(value.m_Buffer.m_Id);
                bufferInfos.push_back(info);
                write.pBufferInfo = &bufferInfos.back();
            }
            else if (type == VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE || type == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)
            {
                const auto* texture = dynamic_cast<const KLS_Texture_Vulkan_GPU*>(value.m_Texture.get());
                if (!texture || texture->m_View == VK_NULL_HANDLE ||
                    texture->m_Layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL || value.m_Buffer.isValid())
                { succeeded = false; break; }
                textures.push_back(value.m_Texture);
                imageInfos.push_back({ type == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ? m_QuadSampler : VK_NULL_HANDLE,
                    texture->m_View, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL });
                write.pImageInfo = &imageInfos.back();
            }
            else
            {
                if (value.m_Texture || value.m_Buffer.isValid()) { succeeded = false; break; }
                imageInfos.push_back({ m_QuadSampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED });
                write.pImageInfo = &imageInfos.back();
            }
            writes.push_back(write);
        }
        if (!succeeded)
        {
            vkDestroyDescriptorPool(m_Device, pool, nullptr);
            for (std::uint64_t id : retainedBufferIds) releaseBufferResourceSetReference(id);
            lock.unlock();
            textures.clear();
            KLS_ERROR("Resource-set values do not match descriptor kinds or resource readiness");
            return {};
        }
        vkUpdateDescriptorSets(m_Device, static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
        //KLS_INFO("Created Vulkan resource set for shader {} revision {} with {} descriptor values",
        //    description.m_ShaderAsset.toString(), description.m_ShaderRevision, values.size());
        auto resource = std::make_shared<KLS_ResourceSetResource_Vulkan>(pool, std::move(sets), pipeline,
            std::move(textures), std::move(retainedBufferIds),
            [this](VkDescriptorPool retiredPool, std::vector<std::uint64_t> bufferIds)
            { retireResourceSet(retiredPool, std::move(bufferIds)); });
        retainResourceSet(resource);
        return resource;
    }

}
