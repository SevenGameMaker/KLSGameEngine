#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>
#include <limits>


namespace KLS
{
	namespace core
	{
		bool hasUsage(KLS_BUFFER_USAGE value, KLS_BUFFER_USAGE flag) { return (static_cast<std::uint32_t>(value) & static_cast<std::uint32_t>(flag)) != 0; }

		VkBufferUsageFlags KLS_Driver_Vulkan::toVulkanUsage(KLS_BUFFER_USAGE usage) const
		{
			VkBufferUsageFlags result = 0;
			if (hasUsage(usage, KLS_BUFFER_USAGE::VERTEX)) { result |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT; }
			if (hasUsage(usage, KLS_BUFFER_USAGE::INDEX)) { result |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT; }
			if (hasUsage(usage, KLS_BUFFER_USAGE::UNIFORM)) { result |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT; }
			if (hasUsage(usage, KLS_BUFFER_USAGE::STORAGE)) { result |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT; }
			if (hasUsage(usage, KLS_BUFFER_USAGE::TRANSFER_SOURCE)) { result |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT; }
			if (hasUsage(usage, KLS_BUFFER_USAGE::TRANSFER_DESTINATION)) { result |= VK_BUFFER_USAGE_TRANSFER_DST_BIT; }
			return result;
		}

		VkFormat KLS_Driver_Vulkan::toVulkanFormat(KLS_TEXTURE_FORMAT format, KLS_TEXTURE_DATA_TYPE dataType,
			KLS_TEXTURE_COLOR_SPACE colorSpace) const
		{
			if (format == KLS_TEXTURE_FORMAT::DEPTH)
			{
				if (dataType == KLS_TEXTURE_DATA_TYPE::UNORM16) { return VK_FORMAT_D16_UNORM; }
				if (dataType == KLS_TEXTURE_DATA_TYPE::FLOAT32) { return VK_FORMAT_D32_SFLOAT; }
				return VK_FORMAT_UNDEFINED;
			}
			if (format == KLS_TEXTURE_FORMAT::STENCIL && dataType == KLS_TEXTURE_DATA_TYPE::UINT8)
			{
				return VK_FORMAT_S8_UINT;
			}
			if (format == KLS_TEXTURE_FORMAT::DEPTH_STENCIL)
			{
				if (dataType == KLS_TEXTURE_DATA_TYPE::UNORM16) { return VK_FORMAT_D16_UNORM_S8_UINT; }
				if (dataType == KLS_TEXTURE_DATA_TYPE::UINT32) { return VK_FORMAT_D24_UNORM_S8_UINT; }
				return VK_FORMAT_UNDEFINED;
			}
			if (colorSpace == KLS_TEXTURE_COLOR_SPACE::SRGB &&
				(dataType != KLS_TEXTURE_DATA_TYPE::UNORM8 ||
					(format != KLS_TEXTURE_FORMAT::RGB && format != KLS_TEXTURE_FORMAT::RGBA)))
			{
				return VK_FORMAT_UNDEFINED;
			}

			const auto channelFormat = [format](VkFormat r, VkFormat rg, VkFormat rgb, VkFormat rgba)
				{
					switch (format)
					{
					case KLS_TEXTURE_FORMAT::R: return r;
					case KLS_TEXTURE_FORMAT::RG: return rg;
					case KLS_TEXTURE_FORMAT::RGB: return rgb;
					case KLS_TEXTURE_FORMAT::RGBA: return rgba;
					default: return VK_FORMAT_UNDEFINED;
					}
				};
			switch (dataType)
			{
			case KLS_TEXTURE_DATA_TYPE::UNORM8:
				if (colorSpace == KLS_TEXTURE_COLOR_SPACE::SRGB)
				{
					return channelFormat(VK_FORMAT_UNDEFINED, VK_FORMAT_UNDEFINED, VK_FORMAT_R8G8B8_SRGB, VK_FORMAT_R8G8B8A8_SRGB);
				}
				return channelFormat(VK_FORMAT_R8_UNORM, VK_FORMAT_R8G8_UNORM, VK_FORMAT_R8G8B8_UNORM, VK_FORMAT_R8G8B8A8_UNORM);
			case KLS_TEXTURE_DATA_TYPE::SNORM8:
				return channelFormat(VK_FORMAT_R8_SNORM, VK_FORMAT_R8G8_SNORM, VK_FORMAT_R8G8B8_SNORM, VK_FORMAT_R8G8B8A8_SNORM);
			case KLS_TEXTURE_DATA_TYPE::UINT8:
				return channelFormat(VK_FORMAT_R8_UINT, VK_FORMAT_R8G8_UINT, VK_FORMAT_R8G8B8_UINT, VK_FORMAT_R8G8B8A8_UINT);
			case KLS_TEXTURE_DATA_TYPE::SINT8:
				return channelFormat(VK_FORMAT_R8_SINT, VK_FORMAT_R8G8_SINT, VK_FORMAT_R8G8B8_SINT, VK_FORMAT_R8G8B8A8_SINT);
			case KLS_TEXTURE_DATA_TYPE::UNORM16:
				return channelFormat(VK_FORMAT_R16_UNORM, VK_FORMAT_R16G16_UNORM, VK_FORMAT_R16G16B16_UNORM, VK_FORMAT_R16G16B16A16_UNORM);
			case KLS_TEXTURE_DATA_TYPE::SNORM16:
				return channelFormat(VK_FORMAT_R16_SNORM, VK_FORMAT_R16G16_SNORM, VK_FORMAT_R16G16B16_SNORM, VK_FORMAT_R16G16B16A16_SNORM);
			case KLS_TEXTURE_DATA_TYPE::UINT16:
				return channelFormat(VK_FORMAT_R16_UINT, VK_FORMAT_R16G16_UINT, VK_FORMAT_R16G16B16_UINT, VK_FORMAT_R16G16B16A16_UINT);
			case KLS_TEXTURE_DATA_TYPE::SINT16:
				return channelFormat(VK_FORMAT_R16_SINT, VK_FORMAT_R16G16_SINT, VK_FORMAT_R16G16B16_SINT, VK_FORMAT_R16G16B16A16_SINT);
			case KLS_TEXTURE_DATA_TYPE::FLOAT16:
				return channelFormat(VK_FORMAT_R16_SFLOAT, VK_FORMAT_R16G16_SFLOAT, VK_FORMAT_R16G16B16_SFLOAT, VK_FORMAT_R16G16B16A16_SFLOAT);
			case KLS_TEXTURE_DATA_TYPE::UINT32:
				return channelFormat(VK_FORMAT_R32_UINT, VK_FORMAT_R32G32_UINT, VK_FORMAT_R32G32B32_UINT, VK_FORMAT_R32G32B32A32_UINT);
			case KLS_TEXTURE_DATA_TYPE::SINT32:
				return channelFormat(VK_FORMAT_R32_SINT, VK_FORMAT_R32G32_SINT, VK_FORMAT_R32G32B32_SINT, VK_FORMAT_R32G32B32A32_SINT);
			case KLS_TEXTURE_DATA_TYPE::FLOAT32:
				return channelFormat(VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32G32_SFLOAT, VK_FORMAT_R32G32B32_SFLOAT, VK_FORMAT_R32G32B32A32_SFLOAT);
			default:
				return VK_FORMAT_UNDEFINED;
			}
		}

		void KLS_Driver_Vulkan::releaseRetiredBuffer(RetiredBuffer& retired)
		{
			if (retired.m_Buffer != VK_NULL_HANDLE) vkDestroyBuffer(m_Device, retired.m_Buffer, nullptr);
			if (retired.m_Memory != VK_NULL_HANDLE) vkFreeMemory(m_Device, retired.m_Memory, nullptr);
			if (retired.m_Fence != VK_NULL_HANDLE) vkDestroyFence(m_Device, retired.m_Fence, nullptr);
			retired = {};
		}

		void KLS_Driver_Vulkan::collectRetiredBuffers(bool waitForAll)
		{
			for (auto it = m_RetiredBuffers.begin(); it != m_RetiredBuffers.end();)
			{
				const VkResult result = waitForAll
					? vkWaitForFences(m_Device, 1, &it->m_Fence, VK_TRUE, UINT64_MAX)
					: vkGetFenceStatus(m_Device, it->m_Fence);
				if (result == VK_SUCCESS)
				{
					releaseRetiredBuffer(*it);
					it = m_RetiredBuffers.erase(it);
				}
				else if (result == VK_NOT_READY && !waitForAll)
				{
					++it;
				}
				else
				{
					KLS_ERROR("Failed while collecting retired Vulkan buffers; VkResult {}", static_cast<int>(result));
					++it;
				}
			}
		}

		bool KLS_Driver_Vulkan::retainBufferForResourceSet(const KLS_DriverBuffer& handle, VkDescriptorType expectedType,
			VkDeviceSize offset, VkDeviceSize range, VkDescriptorBufferInfo& descriptor)
		{
			BufferAllocation* allocation = nullptr;
			if (!resolveBuffer(handle, allocation) || allocation->m_DestroyRequested || range == 0 ||
				offset > allocation->m_Size || range > allocation->m_Size - offset ||
				allocation->m_ResourceSetReferences == std::numeric_limits<std::uint32_t>::max())
			{
				KLS_ERROR("Resource set references an invalid Vulkan buffer or byte range");
				return false;
			}
			const bool uniform = expectedType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
			if ((!uniform && expectedType != VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) ||
				(uniform && (allocation->m_Usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) == 0) ||
				(!uniform && (allocation->m_Usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) == 0))
			{
				KLS_ERROR("Vulkan buffer usage does not match the shader descriptor type");
				return false;
			}
			VkPhysicalDeviceProperties properties{};
			vkGetPhysicalDeviceProperties(m_PhysicalDevice, &properties);
			const VkDeviceSize alignment = uniform ? properties.limits.minUniformBufferOffsetAlignment : properties.limits.minStorageBufferOffsetAlignment;
			const VkDeviceSize maxRange = uniform ? properties.limits.maxUniformBufferRange : properties.limits.maxStorageBufferRange;
			if ((alignment != 0 && offset % alignment != 0) || range > maxRange)
			{
				KLS_ERROR("Vulkan descriptor buffer range or offset violates device limits");
				return false;
			}
			descriptor = { allocation->m_Buffer, offset, range };
			++allocation->m_ResourceSetReferences;
			return true;
		}

		void KLS_Driver_Vulkan::queueBufferRetirement(std::uint64_t id, BufferAllocation& allocation)
		{
			RetiredBuffer retired{};
			retired.m_Buffer = allocation.m_Buffer;
			retired.m_Memory = allocation.m_Memory;
			VkFenceCreateInfo fenceInfo{};
			fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
			bool deferred = vkCreateFence(m_Device, &fenceInfo, nullptr, &retired.m_Fence) == VK_SUCCESS;
			if (deferred && vkQueueSubmit(m_GraphicsQueue, 0, nullptr, retired.m_Fence) != VK_SUCCESS)
			{
				vkDestroyFence(m_Device, retired.m_Fence, nullptr);
				retired.m_Fence = VK_NULL_HANDLE;
				deferred = false;
			}
			if (deferred) m_RetiredBuffers.push_back(retired);
			else
			{
				KLS_WARN("Could not queue deferred Vulkan buffer destruction; waiting for the device");
				vkDeviceWaitIdle(m_Device);
				releaseRetiredBuffer(retired);
			}
			m_Buffers.erase(id);
		}

		void KLS_Driver_Vulkan::releaseBufferResourceSetReference(std::uint64_t id)
		{
			const auto found = m_Buffers.find(id);
			if (found == m_Buffers.end()) return;
			BufferAllocation& allocation = found->second;
			if (allocation.m_ResourceSetReferences > 0) --allocation.m_ResourceSetReferences;
			if (allocation.m_DestroyRequested && allocation.m_ResourceSetReferences == 0)
				queueBufferRetirement(id, allocation);
		}

		bool KLS_Driver_Vulkan::createBuffer(const KLS_BufferCreateInfo& createInfo, KLS_DriverBuffer& buffer)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			if (m_Device != VK_NULL_HANDLE) collectRetiredBuffers(false);
			if (m_Device == VK_NULL_HANDLE || createInfo.m_Size == 0 ||
				createInfo.m_Size > static_cast<std::uint64_t>(std::numeric_limits<VkDeviceSize>::max()) ||
				toVulkanUsage(createInfo.m_Usage) == 0)
			{
				KLS_ERROR("KLS_Driver_Vulkan::createBuffer() received invalid parameters or an uninitialized driver");
				return false;
			}

			VkBufferCreateInfo bufferInfo{};
			bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
			bufferInfo.size = static_cast<VkDeviceSize>(createInfo.m_Size);
			bufferInfo.usage = toVulkanUsage(createInfo.m_Usage);
			if (createInfo.m_MemoryUsage == KLS_BUFFER_MEMORY_USAGE::GPU_ONLY)
			{
				bufferInfo.usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
			}
			bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

			BufferAllocation allocation{};
			allocation.m_Usage = bufferInfo.usage;
			allocation.m_MemoryUsage = createInfo.m_MemoryUsage;
			allocation.m_ResourceSetReferences = 0;
			allocation.m_DestroyRequested = false;
			VkResult result = vkCreateBuffer(m_Device, &bufferInfo, nullptr, &allocation.m_Buffer);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateBuffer failed with VkResult {}", static_cast<int>(result));
				return false;
			}

			VkMemoryRequirements requirements{};
			vkGetBufferMemoryRequirements(m_Device, allocation.m_Buffer, &requirements);
			VkMemoryPropertyFlags required = 0;
			VkMemoryPropertyFlags preferred = 0;
			switch (createInfo.m_MemoryUsage)
			{
			case KLS_BUFFER_MEMORY_USAGE::GPU_ONLY:
				required = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
				break;
			case KLS_BUFFER_MEMORY_USAGE::CPU_TO_GPU:
				required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
				preferred = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
				break;
			case KLS_BUFFER_MEMORY_USAGE::GPU_TO_CPU:
				required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
				preferred = VK_MEMORY_PROPERTY_HOST_CACHED_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
				break;
			default:
				KLS_ERROR("KLS_Driver_Vulkan::createBuffer() received an unsupported memory usage");
				vkDestroyBuffer(m_Device, allocation.m_Buffer, nullptr);
				return false;
			}

			std::uint32_t memoryTypeIndex = 0;
			if (!findMemoryType(requirements.memoryTypeBits, required, preferred, memoryTypeIndex, allocation.m_MemoryProperties))
			{
				KLS_ERROR("No compatible Vulkan memory type is available for the buffer");
				vkDestroyBuffer(m_Device, allocation.m_Buffer, nullptr);
				return false;
			}

			VkMemoryAllocateInfo allocationInfo{};
			allocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			allocationInfo.allocationSize = requirements.size;
			allocationInfo.memoryTypeIndex = memoryTypeIndex;
			result = vkAllocateMemory(m_Device, &allocationInfo, nullptr, &allocation.m_Memory);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkAllocateMemory for buffer failed with VkResult {}", static_cast<int>(result));
				vkDestroyBuffer(m_Device, allocation.m_Buffer, nullptr);
				return false;
			}

			result = vkBindBufferMemory(m_Device, allocation.m_Buffer, allocation.m_Memory, 0);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkBindBufferMemory failed with VkResult {}", static_cast<int>(result));
				vkFreeMemory(m_Device, allocation.m_Memory, nullptr);
				vkDestroyBuffer(m_Device, allocation.m_Buffer, nullptr);
				return false;
			}
			allocation.m_AllocationSize = requirements.size;
			allocation.m_Size = static_cast<VkDeviceSize>(createInfo.m_Size);

			std::uint64_t id = m_NextBufferId++;
			while (id == 0 || m_Buffers.find(id) != m_Buffers.end())
			{
				id = m_NextBufferId++;
			}
			m_Buffers.emplace(id, allocation);
			buffer.m_Id = id;
			buffer.m_Size = createInfo.m_Size;
			return true;
		}

		bool KLS_Driver_Vulkan::resolveBuffer(const KLS_DriverBuffer& handle, BufferAllocation*& allocation)
		{
			const auto found = m_Buffers.find(handle.m_Id);
			if (!handle.isValid() || found == m_Buffers.end() || found->second.m_DestroyRequested)
			{
				KLS_ERROR("A Vulkan buffer operation received an invalid or expired buffer handle");
				return false;
			}
			allocation = &found->second;
			return true;
		}

		bool KLS_Driver_Vulkan::destroyBuffer(KLS_DriverBuffer& buffer)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			BufferAllocation* allocation = nullptr;
			if (m_Device == VK_NULL_HANDLE || !resolveBuffer(buffer, allocation))
			{
				return false;
			}

			const std::uint64_t id = buffer.m_Id;
			allocation->m_DestroyRequested = true;
			if (allocation->m_ResourceSetReferences == 0) queueBufferRetirement(id, *allocation);
			buffer = {};
			return true;
		}

		bool KLS_Driver_Vulkan::writeBuffer(const KLS_DriverBuffer& buffer, std::uint64_t offset, const void* data, std::size_t size)
		{
			if (size == 0) { return true; }
			if (data == nullptr) { KLS_ERROR("writeBuffer() received a null source pointer"); return false; }

			std::lock_guard<std::mutex> lock(m_Mutex);
			BufferAllocation* allocation = nullptr;
			if (m_Device == VK_NULL_HANDLE || !resolveBuffer(buffer, allocation) ||
				offset > buffer.m_Size || size > buffer.m_Size - offset)
			{
				KLS_ERROR("writeBuffer() received an invalid driver state or byte range");
				return false;
			}

			if (allocation->m_MemoryUsage == KLS_BUFFER_MEMORY_USAGE::CPU_TO_GPU)
			{
				void* mapped = nullptr;
				VkResult result = vkMapMemory(m_Device, allocation->m_Memory, 0, VK_WHOLE_SIZE, 0, &mapped);
				if (result != VK_SUCCESS)
				{
					KLS_ERROR("vkMapMemory for write failed with VkResult {}", static_cast<int>(result));
					return false;
				}
				std::memcpy(static_cast<std::byte*>(mapped) + static_cast<std::size_t>(offset), data, size);
				if ((allocation->m_MemoryProperties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0)
				{
					VkMappedMemoryRange range{};
					range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
					range.memory = allocation->m_Memory;
					range.offset = 0;
					range.size = VK_WHOLE_SIZE;
					result = vkFlushMappedMemoryRanges(m_Device, 1, &range);
				}
				vkUnmapMemory(m_Device, allocation->m_Memory);
				if (result != VK_SUCCESS)
				{
					KLS_ERROR("vkFlushMappedMemoryRanges failed with VkResult {}", static_cast<int>(result));
					return false;
				}
				return true;
			}

			if (allocation->m_MemoryUsage != KLS_BUFFER_MEMORY_USAGE::GPU_ONLY ||
				(allocation->m_Usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT) == 0)
			{
				KLS_ERROR("writeBuffer() cannot write to this buffer memory type");
				return false;
			}

			VkBuffer stagingBuffer = VK_NULL_HANDLE;
			VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
			VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
			const auto releaseStagingResources = [&]()
				{
					if (commandBuffer != VK_NULL_HANDLE)
					{
						vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &commandBuffer);
					}
					if (stagingBuffer != VK_NULL_HANDLE)
					{
						vkDestroyBuffer(m_Device, stagingBuffer, nullptr);
					}
					if (stagingMemory != VK_NULL_HANDLE)
					{
						vkFreeMemory(m_Device, stagingMemory, nullptr);
					}
				};

			VkBufferCreateInfo stagingInfo{};
			stagingInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
			stagingInfo.size = static_cast<VkDeviceSize>(size);
			stagingInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
			stagingInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			VkResult result = vkCreateBuffer(m_Device, &stagingInfo, nullptr, &stagingBuffer);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateBuffer for staging upload failed with VkResult {}", static_cast<int>(result));
				return false;
			}

			VkMemoryRequirements stagingRequirements{};
			vkGetBufferMemoryRequirements(m_Device, stagingBuffer, &stagingRequirements);
			std::uint32_t stagingMemoryType = 0;
			VkMemoryPropertyFlags stagingMemoryProperties = 0;
			if (!findMemoryType(stagingRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
				VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stagingMemoryType, stagingMemoryProperties))
			{
				KLS_ERROR("No host-visible Vulkan memory type is available for a staging upload");
				releaseStagingResources();
				return false;
			}

			VkMemoryAllocateInfo stagingAllocationInfo{};
			stagingAllocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			stagingAllocationInfo.allocationSize = stagingRequirements.size;
			stagingAllocationInfo.memoryTypeIndex = stagingMemoryType;
			result = vkAllocateMemory(m_Device, &stagingAllocationInfo, nullptr, &stagingMemory);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkAllocateMemory for staging upload failed with VkResult {}", static_cast<int>(result));
				releaseStagingResources();
				return false;
			}
			result = vkBindBufferMemory(m_Device, stagingBuffer, stagingMemory, 0);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkBindBufferMemory for staging upload failed with VkResult {}", static_cast<int>(result));
				releaseStagingResources();
				return false;
			}

			void* mapped = nullptr;
			result = vkMapMemory(m_Device, stagingMemory, 0, VK_WHOLE_SIZE, 0, &mapped);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkMapMemory for staging upload failed with VkResult {}", static_cast<int>(result));
				releaseStagingResources();
				return false;
			}
			std::memcpy(mapped, data, size);
			if ((stagingMemoryProperties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0)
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
				KLS_ERROR("vkFlushMappedMemoryRanges for staging upload failed with VkResult {}", static_cast<int>(result));
				releaseStagingResources();
				return false;
			}

			VkCommandBufferAllocateInfo commandAllocationInfo{};
			commandAllocationInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
			commandAllocationInfo.commandPool = m_CommandPool;
			commandAllocationInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			commandAllocationInfo.commandBufferCount = 1;
			result = vkAllocateCommandBuffers(m_Device, &commandAllocationInfo, &commandBuffer);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkAllocateCommandBuffers for staging upload failed with VkResult {}", static_cast<int>(result));
				releaseStagingResources();
				return false;
			}

			VkCommandBufferBeginInfo beginInfo{};
			beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
			beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
			result = vkBeginCommandBuffer(commandBuffer, &beginInfo);
			if (result == VK_SUCCESS)
			{
				VkBufferCopy copy{};
				copy.size = static_cast<VkDeviceSize>(size);
				copy.dstOffset = static_cast<VkDeviceSize>(offset);
				vkCmdCopyBuffer(commandBuffer, stagingBuffer, allocation->m_Buffer, 1, &copy);
				result = vkEndCommandBuffer(commandBuffer);
			}
			if (result == VK_SUCCESS)
			{
				VkSubmitInfo submitInfo{};
				submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
				submitInfo.commandBufferCount = 1;
				submitInfo.pCommandBuffers = &commandBuffer;
				result = vkQueueSubmit(m_GraphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
				if (result == VK_SUCCESS)
				{
					result = vkQueueWaitIdle(m_GraphicsQueue);
				}
			}
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("Vulkan staging buffer upload failed with VkResult {}", static_cast<int>(result));
				releaseStagingResources();
				return false;
			}

			releaseStagingResources();
			return true;
		}

		bool KLS_Driver_Vulkan::readBuffer(const KLS_DriverBuffer& buffer, std::uint64_t offset, void* data, std::size_t size)
		{
			if (size == 0) { return true; }
			if (data == nullptr) { KLS_ERROR("readBuffer() received a null destination pointer"); return false; }

			std::lock_guard<std::mutex> lock(m_Mutex);
			BufferAllocation* allocation = nullptr;
			if (m_Device == VK_NULL_HANDLE || !resolveBuffer(buffer, allocation) ||
				allocation->m_MemoryUsage != KLS_BUFFER_MEMORY_USAGE::GPU_TO_CPU ||
				offset > buffer.m_Size || size > buffer.m_Size - offset)
			{
				KLS_ERROR("readBuffer() requires a GPU-to-CPU buffer and a valid byte range");
				return false;
			}

			void* mapped = nullptr;
			VkResult result = vkMapMemory(m_Device, allocation->m_Memory, 0, VK_WHOLE_SIZE, 0, &mapped);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkMapMemory for read failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			if ((allocation->m_MemoryProperties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0)
			{
				VkMappedMemoryRange range{};
				range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
				range.memory = allocation->m_Memory;
				range.offset = 0;
				range.size = VK_WHOLE_SIZE;
				result = vkInvalidateMappedMemoryRanges(m_Device, 1, &range);
			}
			if (result == VK_SUCCESS)
			{
				std::memcpy(data, static_cast<const std::byte*>(mapped) + static_cast<std::size_t>(offset), size);
			}
			vkUnmapMemory(m_Device, allocation->m_Memory);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkInvalidateMappedMemoryRanges failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			return true;
		}




	}
}
