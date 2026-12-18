#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_GPU.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>

namespace KLS
{
	namespace core
	{
		// Vulkan implementation of a GPU texture resource.
		class KLS_Texture_Vulkan_GPU final : public KLS_Texture_GPU
		{
		public:
			// class constructor and destructor.
			KLS_Texture_Vulkan_GPU(KLS_Driver_Vulkan& driver, const KLS_UUID& uuid);
			~KLS_Texture_Vulkan_GPU() override;

			// KLS_Texture_GPU interface implementation.
			bool create(const KLS_TextureDescription& description, const KLS_Texture_CPU::KLS_Texture_CPU_Info& source) override;

			// Uploads the given CPU texture data to the GPU texture. Returns false if the data is invalid or if the GPU texture has not been created yet.
			bool upload(const KLS_Texture_CPU::KLS_Texture_CPU_Info& source) override;

			// Cleans up the GPU texture. Returns false if the GPU texture has not been created yet.
			bool cleanup() override;

			// In KLS_Texture_Vulkan_GPU, public:
			unsigned long long getImGuiTextureId() const override
			{
				return reinterpret_cast<unsigned long long>(m_DescriptorSet);
			}

		private:
			friend class KLS_Driver_Vulkan;

			KLS_Driver_Vulkan& m_Driver;
			VkImage m_Image = VK_NULL_HANDLE;
			VkImageView m_View = VK_NULL_HANDLE;
			VkDeviceMemory m_Memory = VK_NULL_HANDLE;
			VkDescriptorSet m_DescriptorSet = VK_NULL_HANDLE;
			VkFormat m_Format = VK_FORMAT_UNDEFINED;
			VkImageLayout m_Layout = VK_IMAGE_LAYOUT_UNDEFINED;
		};

	} // namespace core
} // namespace KLS
