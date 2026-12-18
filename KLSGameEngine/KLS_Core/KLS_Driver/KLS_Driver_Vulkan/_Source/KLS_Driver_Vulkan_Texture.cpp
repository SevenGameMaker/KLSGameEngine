#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>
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

		std::unique_ptr<KLS_Texture_GPU> KLS_Driver_Vulkan::createTextureResource(const KLS_UUID& uuid)
		{
			return std::make_unique<KLS_Texture_Vulkan_GPU>(*this, uuid);
		}

		bool KLS_Driver_Vulkan::createTexture(KLS_Texture_Vulkan_GPU& texture, const KLS_TextureDescription& description)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			if (m_Device == VK_NULL_HANDLE || texture.m_Image != VK_NULL_HANDLE ||
				description.m_Dimension != KLS_TEXTURE_DIMENSION::TEXTURE_2D ||
				description.m_Width == 0 || description.m_Height == 0 || description.m_Depth != 1 ||
				description.m_MipLevels != 1 || description.m_ArrayLayers != 1 ||
				!KLS_HAS_TEXTURE_USAGE(description.m_Usage, KLS_TEXTURE_USAGE::SAMPLED) ||
				KLS_HAS_TEXTURE_USAGE(description.m_Usage, KLS_TEXTURE_USAGE::STORAGE) ||
				KLS_HAS_TEXTURE_USAGE(description.m_Usage, KLS_TEXTURE_USAGE::COLOR_ATTACHMENT) ||
				KLS_HAS_TEXTURE_USAGE(description.m_Usage, KLS_TEXTURE_USAGE::DEPTH_STENCIL_ATTACHMENT) ||
				!KLS_HAS_TEXTURE_USAGE(description.m_Usage, KLS_TEXTURE_USAGE::TRANSFER_DESTINATION))
			{
				KLS_ERROR("Vulkan texture creation currently requires a valid single-mip, single-layer 2D transfer destination");
				return false;
			}

			const VkFormat format = toVulkanFormat(description.m_Format, description.m_DataType, description.m_ColorSpace);
			if (format == VK_FORMAT_UNDEFINED || description.m_Format == KLS_TEXTURE_FORMAT::DEPTH ||
				description.m_Format == KLS_TEXTURE_FORMAT::STENCIL || description.m_Format == KLS_TEXTURE_FORMAT::DEPTH_STENCIL)
			{
				KLS_ERROR("Vulkan texture format/type/color-space combination is unsupported for this color upload path");
				return false;
			}
			VkFormatProperties formatProperties{};
			vkGetPhysicalDeviceFormatProperties(m_PhysicalDevice, format, &formatProperties);
			if ((formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) == 0)
			{
				KLS_ERROR("Vulkan device does not support optimal sampled-image use for the requested texture format");
				return false;
			}

			texture.m_Format = format;
			VkImageCreateInfo imageInfo{};
			imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
			imageInfo.imageType = VK_IMAGE_TYPE_2D;
			imageInfo.format = format;
			imageInfo.extent = { description.m_Width, description.m_Height, 1 };
			imageInfo.mipLevels = 1;
			imageInfo.arrayLayers = 1;
			imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
			imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
			imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
			if (KLS_HAS_TEXTURE_USAGE(description.m_Usage, KLS_TEXTURE_USAGE::SAMPLED)) { imageInfo.usage |= VK_IMAGE_USAGE_SAMPLED_BIT; }
			if (KLS_HAS_TEXTURE_USAGE(description.m_Usage, KLS_TEXTURE_USAGE::TRANSFER_SOURCE)) { imageInfo.usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT; }
			imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			VkResult result = vkCreateImage(m_Device, &imageInfo, nullptr, &texture.m_Image);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateImage for texture failed with VkResult {}", static_cast<int>(result));
				return false;
			}

			VkMemoryRequirements requirements{};
			vkGetImageMemoryRequirements(m_Device, texture.m_Image, &requirements);
			std::uint32_t memoryTypeIndex = 0;
			VkMemoryPropertyFlags memoryProperties = 0;
			if (!findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0,
				memoryTypeIndex, memoryProperties))
			{
				KLS_ERROR("No compatible device-local Vulkan memory type is available for the texture");
				vkDestroyImage(m_Device, texture.m_Image, nullptr);
				texture.m_Image = VK_NULL_HANDLE;
				return false;
			}
			VkMemoryAllocateInfo allocationInfo{};
			allocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			allocationInfo.allocationSize = requirements.size;
			allocationInfo.memoryTypeIndex = memoryTypeIndex;
			result = vkAllocateMemory(m_Device, &allocationInfo, nullptr, &texture.m_Memory);
			if (result == VK_SUCCESS) { result = vkBindImageMemory(m_Device, texture.m_Image, texture.m_Memory, 0); }
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("Vulkan texture memory allocation/bind failed with VkResult {}", static_cast<int>(result));
				if (texture.m_Memory != VK_NULL_HANDLE) { vkFreeMemory(m_Device, texture.m_Memory, nullptr); }
				vkDestroyImage(m_Device, texture.m_Image, nullptr);
				texture.m_Memory = VK_NULL_HANDLE;
				texture.m_Image = VK_NULL_HANDLE;
				return false;
			}

			VkImageViewCreateInfo viewInfo{};
			viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			viewInfo.image = texture.m_Image;
			viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
			viewInfo.format = format;
			viewInfo.components = { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
				VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY };
			viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			viewInfo.subresourceRange.levelCount = 1;
			viewInfo.subresourceRange.layerCount = 1;
			result = vkCreateImageView(m_Device, &viewInfo, nullptr, &texture.m_View);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateImageView for texture failed with VkResult {}", static_cast<int>(result));
				vkDestroyImage(m_Device, texture.m_Image, nullptr);
				vkFreeMemory(m_Device, texture.m_Memory, nullptr);
				texture.m_Image = VK_NULL_HANDLE;
				texture.m_Memory = VK_NULL_HANDLE;
				return false;
			}

			return true;
		}

		bool KLS_Driver_Vulkan::destroyTexture(KLS_Texture_Vulkan_GPU& texture)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			if (m_Device == VK_NULL_HANDLE || texture.m_Image == VK_NULL_HANDLE)
			{
				KLS_ERROR("Vulkan texture destruction received an invalid texture or device");
				return false;
			}
			// Frames and uploads still in flight may reference this image, so destruction waits for a fence
			// that signals once everything already submitted to the queue has finished. Nothing blocks here.
			collectRetiredTextures(false);
			RetiredTexture retired{ VK_NULL_HANDLE, texture.m_View, texture.m_Image, texture.m_Memory, texture.m_DescriptorSet };
			VkFenceCreateInfo fenceInfo{};
			fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
			bool deferred = vkCreateFence(m_Device, &fenceInfo, nullptr, &retired.m_Fence) == VK_SUCCESS;
			if (deferred && vkQueueSubmit(m_GraphicsQueue, 0, nullptr, retired.m_Fence) != VK_SUCCESS)
			{
				vkDestroyFence(m_Device, retired.m_Fence, nullptr);
				retired.m_Fence = VK_NULL_HANDLE;
				deferred = false;
			}
			if (deferred)
			{
				m_RetiredTextures.push_back(retired);
			}
			else
			{
				vkDeviceWaitIdle(m_Device);
				releaseRetiredTexture(retired);
			}
			texture.m_DescriptorSet = VK_NULL_HANDLE;
			texture.m_View = VK_NULL_HANDLE;
			texture.m_Image = VK_NULL_HANDLE;
			texture.m_Memory = VK_NULL_HANDLE;
			texture.m_Format = VK_FORMAT_UNDEFINED;
			texture.m_Layout = VK_IMAGE_LAYOUT_UNDEFINED;
			return true;
		}

		bool KLS_Driver_Vulkan::writeTexture(KLS_Texture_Vulkan_GPU& destination,
			const KLS_TextureUploadDescription& source, const void* data, std::size_t size)
		{
			if (data == nullptr || size == 0)
			{
				KLS_ERROR("writeTexture() requires a non-empty source image");
				return false;
			}
			std::lock_guard<std::mutex> lock(m_Mutex);
			if (m_Device == VK_NULL_HANDLE || destination.m_Image == VK_NULL_HANDLE)
			{
				KLS_ERROR("writeTexture() received an invalid Vulkan texture or device");
				return false;
			}
			retirePendingUploads(false);
			collectRetiredTextures(false);
			if (source.m_Width != destination.getDescription().m_Width ||
				source.m_Height != destination.getDescription().m_Height || source.m_Depth != 1)
			{
				KLS_ERROR("Vulkan texture upload dimensions do not match the destination image");
				return false;
			}

			const auto componentCount = [](KLS_TEXTURE_FORMAT format) -> std::size_t
				{
					switch (format)
					{
					case KLS_TEXTURE_FORMAT::R: return 1;
					case KLS_TEXTURE_FORMAT::RG: return 2;
					case KLS_TEXTURE_FORMAT::RGB: return 3;
					case KLS_TEXTURE_FORMAT::RGBA: return 4;
					default: return 0;
					}
				};
			const std::size_t sourceChannels = componentCount(source.m_Format);
			const std::size_t destinationChannels = componentCount(destination.getDescription().m_Format);
			if (sourceChannels == 0 || destinationChannels == 0)
			{
				KLS_ERROR("Vulkan texture upload currently supports color channel layouts only");
				return false;
			}
			const auto componentSize = [](KLS_TEXTURE_DATA_TYPE type) -> std::size_t
				{
					switch (type)
					{
					case KLS_TEXTURE_DATA_TYPE::UINT8:
					case KLS_TEXTURE_DATA_TYPE::SINT8:
					case KLS_TEXTURE_DATA_TYPE::UNORM8:
					case KLS_TEXTURE_DATA_TYPE::SNORM8: return 1;
					case KLS_TEXTURE_DATA_TYPE::UINT16:
					case KLS_TEXTURE_DATA_TYPE::SINT16:
					case KLS_TEXTURE_DATA_TYPE::UNORM16:
					case KLS_TEXTURE_DATA_TYPE::SNORM16:
					case KLS_TEXTURE_DATA_TYPE::FLOAT16: return 2;
					case KLS_TEXTURE_DATA_TYPE::UINT32:
					case KLS_TEXTURE_DATA_TYPE::SINT32:
					case KLS_TEXTURE_DATA_TYPE::FLOAT32: return 4;
					default: return 0;
					}
				};
			const std::size_t sourceComponentSize = componentSize(source.m_DataType);
			if (sourceComponentSize == 0)
			{
				KLS_ERROR("Vulkan texture upload received an unsupported source data type");
				return false;
			}
			const std::size_t sourceTightRow = static_cast<std::size_t>(source.m_Width) * sourceChannels * sourceComponentSize;
			const std::size_t sourceRowPitch = source.m_RowPitch == 0 ? sourceTightRow : source.m_RowPitch;
			if (sourceRowPitch < sourceTightRow || source.m_Height > std::numeric_limits<std::size_t>::max() / sourceRowPitch)
			{
				KLS_ERROR("Vulkan texture upload source pitch is invalid");
				return false;
			}
			const std::size_t sourceSlicePitch = source.m_SlicePitch == 0 ? sourceRowPitch * source.m_Height : source.m_SlicePitch;
			if (sourceSlicePitch < sourceRowPitch * source.m_Height || sourceSlicePitch > size)
			{
				KLS_ERROR("Vulkan texture upload source data is truncated");
				return false;
			}

			const bool exactMatch = source.m_Format == destination.getDescription().m_Format &&
				source.m_DataType == destination.getDescription().m_DataType &&
				source.m_ColorSpace == destination.getDescription().m_ColorSpace;
			const bool expandToRgba = source.m_DataType == KLS_TEXTURE_DATA_TYPE::UNORM8 &&
				destination.getDescription().m_DataType == KLS_TEXTURE_DATA_TYPE::UNORM8 &&
				destination.getDescription().m_Format == KLS_TEXTURE_FORMAT::RGBA &&
				source.m_ColorSpace == destination.getDescription().m_ColorSpace && sourceChannels < 4;
			if (!exactMatch && !expandToRgba)
			{
				KLS_ERROR("Vulkan texture upload cannot convert the requested source and destination formats");
				return false;
			}

			const std::size_t destinationComponentSize = componentSize(destination.getDescription().m_DataType);
			const std::size_t destinationRowPitch = static_cast<std::size_t>(source.m_Width) * destinationChannels * destinationComponentSize;
			if (destinationRowPitch > std::numeric_limits<std::size_t>::max() / source.m_Height)
			{
				KLS_ERROR("Vulkan texture upload size overflows addressable memory");
				return false;
			}
			std::vector<std::uint8_t> uploadBytes(destinationRowPitch * source.m_Height);
			const auto* sourceBytes = static_cast<const std::uint8_t*>(data);
			if (expandToRgba)
			{
				for (std::uint32_t y = 0; y < source.m_Height; ++y)
				{
					for (std::uint32_t x = 0; x < source.m_Width; ++x)
					{
						const std::size_t input = static_cast<std::size_t>(y) * sourceRowPitch + static_cast<std::size_t>(x) * sourceChannels;
						const std::size_t output = (static_cast<std::size_t>(y) * source.m_Width + x) * 4;
						uploadBytes[output] = sourceBytes[input];
						uploadBytes[output + 1] = sourceChannels > 1 ? sourceBytes[input + 1] : 0;
						uploadBytes[output + 2] = sourceChannels > 2 ? sourceBytes[input + 2] : 0;
						uploadBytes[output + 3] = sourceChannels > 3 ? sourceBytes[input + 3] : 255;
					}
				}
			}
			else
			{
				for (std::uint32_t y = 0; y < source.m_Height; ++y)
				{
					std::memcpy(uploadBytes.data() + static_cast<std::size_t>(y) * destinationRowPitch,
						sourceBytes + static_cast<std::size_t>(y) * sourceRowPitch, destinationRowPitch);
				}
			}

			VkBuffer stagingBuffer = VK_NULL_HANDLE;
			VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
			VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
			VkFence fence = VK_NULL_HANDLE;
			const auto releaseTemporaryResources = [&]()
				{
					if (fence != VK_NULL_HANDLE) { vkDestroyFence(m_Device, fence, nullptr); }
					if (commandBuffer != VK_NULL_HANDLE) { vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &commandBuffer); }
					if (stagingBuffer != VK_NULL_HANDLE) { vkDestroyBuffer(m_Device, stagingBuffer, nullptr); }
					if (stagingMemory != VK_NULL_HANDLE) { vkFreeMemory(m_Device, stagingMemory, nullptr); }
				};

			VkBufferCreateInfo stagingInfo{};
			stagingInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
			stagingInfo.size = static_cast<VkDeviceSize>(uploadBytes.size());
			stagingInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
			stagingInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			VkResult result = vkCreateBuffer(m_Device, &stagingInfo, nullptr, &stagingBuffer);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateBuffer for texture staging failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			VkMemoryRequirements stagingRequirements{};
			vkGetBufferMemoryRequirements(m_Device, stagingBuffer, &stagingRequirements);
			std::uint32_t stagingType = 0;
			VkMemoryPropertyFlags stagingProperties = 0;
			if (!findMemoryType(stagingRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
				VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stagingType, stagingProperties))
			{
				KLS_ERROR("No host-visible memory type is available for Vulkan texture upload");
				releaseTemporaryResources();
				return false;
			}
			VkMemoryAllocateInfo stagingAllocationInfo{};
			stagingAllocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			stagingAllocationInfo.allocationSize = stagingRequirements.size;
			stagingAllocationInfo.memoryTypeIndex = stagingType;
			result = vkAllocateMemory(m_Device, &stagingAllocationInfo, nullptr, &stagingMemory);
			if (result == VK_SUCCESS) { result = vkBindBufferMemory(m_Device, stagingBuffer, stagingMemory, 0); }
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("Vulkan texture staging memory allocation/bind failed with VkResult {}", static_cast<int>(result));
				releaseTemporaryResources();
				return false;
			}
			void* mapped = nullptr;
			result = vkMapMemory(m_Device, stagingMemory, 0, VK_WHOLE_SIZE, 0, &mapped);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkMapMemory for texture staging failed with VkResult {}", static_cast<int>(result));
				releaseTemporaryResources();
				return false;
			}
			std::memcpy(mapped, uploadBytes.data(), uploadBytes.size());
			if ((stagingProperties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0)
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
				KLS_ERROR("vkFlushMappedMemoryRanges for texture staging failed with VkResult {}", static_cast<int>(result));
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
				VkImageMemoryBarrier toTransfer{};
				toTransfer.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
				toTransfer.srcAccessMask = destination.m_Layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL ? VK_ACCESS_SHADER_READ_BIT : 0;
				toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
				toTransfer.oldLayout = destination.m_Layout;
				toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
				toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
				toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
				toTransfer.image = destination.m_Image;
				toTransfer.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				toTransfer.subresourceRange.levelCount = 1;
				toTransfer.subresourceRange.layerCount = 1;
				const VkPipelineStageFlags sourceStage = destination.m_Layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
					? VK_PIPELINE_STAGE_ALL_COMMANDS_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
				vkCmdPipelineBarrier(commandBuffer, sourceStage, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
					0, nullptr, 0, nullptr, 1, &toTransfer);

				VkBufferImageCopy copy{};
				copy.bufferRowLength = 0;
				copy.bufferImageHeight = 0;
				copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				copy.imageSubresource.layerCount = 1;
				copy.imageExtent = { source.m_Width, source.m_Height, 1 };
				vkCmdCopyBufferToImage(commandBuffer, stagingBuffer, destination.m_Image,
					VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

				VkImageMemoryBarrier toShader{};
				toShader.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
				toShader.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
				toShader.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
				toShader.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
				toShader.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
				toShader.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
				toShader.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
				toShader.image = destination.m_Image;
				toShader.subresourceRange = toTransfer.subresourceRange;
				vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
					VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &toShader);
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
				KLS_ERROR("Vulkan texture upload failed with VkResult {}", static_cast<int>(result));
				releaseTemporaryResources();
				return false;
			}
			// The GPU owns these until the fence signals; later work on the same queue is ordered after the upload.
			m_PendingUploads.push_back({ fence, commandBuffer, stagingBuffer, stagingMemory });
			destination.m_Layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

			if (!ensureTextureDescriptor(destination))
			{
				KLS_ERROR("KLS_Driver_Vulkan::writeTexture: ensureTextureDescriptor failed for '{}'",
					destination.getName());
				return false;
			}

			return true;
		}





	}
}