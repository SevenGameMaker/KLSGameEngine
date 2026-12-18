#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Texture_Vulkan_GPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS
{
	namespace core
	{
		KLS_Texture_Vulkan_GPU::KLS_Texture_Vulkan_GPU(KLS_Driver_Vulkan& driver, const KLS_UUID& uuid) : KLS_Texture_GPU(uuid), m_Driver(driver) {}

		KLS_Texture_Vulkan_GPU::~KLS_Texture_Vulkan_GPU()
		{
			cleanup();
		}

		bool KLS_Texture_Vulkan_GPU::create(const KLS_TextureDescription& description, const KLS_Texture_CPU::KLS_Texture_CPU_Info& source)
		{
			if (m_Image != VK_NULL_HANDLE)
			{
				KLS_ERROR("KLS_Texture_Vulkan_GPU::create() cannot replace an existing Vulkan texture");
				return KLS_FAILURE;
			}

			if (!m_Driver.createTexture(*this, description))
			{
				setStatus(KLS_ASSET_STATUS::KLSAS_FAILED);
				return KLS_FAILURE;
			}

			m_Description = description;
			if (!upload(source))
			{
				cleanup();
				setStatus(KLS_ASSET_STATUS::KLSAS_FAILED);
				return KLS_FAILURE;
			}

			setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
			return KLS_SUCCESS;
		}

		bool KLS_Texture_Vulkan_GPU::upload(const KLS_Texture_CPU::KLS_Texture_CPU_Info& source)
		{
			if (m_Image == VK_NULL_HANDLE || source.m_Width <= 0 || source.m_Height <= 0)
			{
				KLS_ERROR("KLS_Texture_Vulkan_GPU::upload() received an invalid texture or CPU image");
				return KLS_FAILURE;
			}

			KLS_TextureUploadDescription uploadDescription{};
			uploadDescription.m_Format = source.m_Format;
			uploadDescription.m_DataType = source.m_DataType;
			uploadDescription.m_ColorSpace = source.m_ColorSpace;
			uploadDescription.m_Width = static_cast<std::uint32_t>(source.m_Width);
			uploadDescription.m_Height = static_cast<std::uint32_t>(source.m_Height);
			uploadDescription.m_RowPitch = source.m_RowPitch;
			uploadDescription.m_SlicePitch = source.m_SlicePitch;
			if (!m_Driver.writeTexture(*this, uploadDescription,
				source.m_TextureData.data(), source.m_TextureData.size()))
			{
				return false;
			}

			setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
			return KLS_SUCCESS;
		}

		bool KLS_Texture_Vulkan_GPU::cleanup()
		{
			if (m_Image == VK_NULL_HANDLE)
			{
				return KLS_Texture_GPU::cleanup();
			}
			if (!m_Driver.destroyTexture(*this))
			{
				KLS_ERROR("KLS_Texture_Vulkan_GPU failed to destroy its Vulkan texture");
				return KLS_Texture_GPU::cleanup();
			}
			m_Description = {};
			setStatus(KLS_ASSET_STATUS::KLSAS_UNLOADED);
			return KLS_Texture_GPU::cleanup();
		}
	} // namespace core
} // namespace KLS


