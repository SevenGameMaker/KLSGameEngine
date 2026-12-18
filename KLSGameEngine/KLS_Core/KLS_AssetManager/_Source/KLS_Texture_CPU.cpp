#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>

namespace KLS
{
	namespace core
	{
		// the "missing asset" placeholder. The GPU default is built from this too.
		KLS_Texture_CPU::KLS_Texture_CPU_Info KLS_Texture_CPU::makeDefaultInfo()
		{
			constexpr int m_Size = 64;
			constexpr int m_CellSize = 8;
			KLS_Texture_CPU::KLS_Texture_CPU_Info m_Info;
				m_Info.m_Width = m_Size;
				m_Info.m_Height = m_Size;
				m_Info.m_Channels = 4;
				m_Info.m_Format = KLS_TEXTURE_FORMAT::RGBA;
				m_Info.m_DataType = KLS_TEXTURE_DATA_TYPE::UNORM8;
				m_Info.m_ColorSpace = KLS_TEXTURE_COLOR_SPACE::SRGB;
				m_Info.m_TextureData.resize(static_cast<std::size_t>(m_Size) * m_Size * 4);
			for (int m_Y = 0; m_Y < m_Size; ++m_Y)
			{
				for (int m_X = 0; m_X < m_Size; ++m_X)
				{
					const bool m_Red = ((m_X / m_CellSize) + (m_Y / m_CellSize)) % 2 == 0;
					uint8_t* m_Pixel = &m_Info.m_TextureData[(static_cast<std::size_t>(m_Y) * m_Size + m_X) * 4];
						m_Pixel[0] = m_Red ? 255 : 0;
						m_Pixel[1] = 0;
						m_Pixel[2] = m_Red ? 0 : 255;
						m_Pixel[3] = 255;
				}
			}
			return m_Info;
		}

		KLS_Texture_CPU::KLS_Texture_CPU() : KLS_Asset(KLS_UUID(), KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU) {}
		KLS_Texture_CPU::KLS_Texture_CPU(const KLS_UUID& uuid) : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU) {}
		KLS_Texture_CPU::~KLS_Texture_CPU() { KLS_TRACE("Destroying KLS_Texture_CPU {} '{}'", getUUID(), getName()); }

		bool KLS_Texture_CPU::create(KLS_Texture_CPU_Info textureInfo)
		{
			if (!createData(std::move(textureInfo))) { setStatus(KLS_ASSET_STATUS::KLSAS_FAILED); return false;	}
			setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
			return KLS_SUCCESS;
		}

		bool KLS_Texture_CPU::createData(KLS_Texture_CPU_Info textureInfo)
		{
			if (textureInfo.m_Width <= 0 || textureInfo.m_Height <= 0 || textureInfo.m_Channels < 1 || textureInfo.m_Channels > 4) 
			{
				KLS_WARN("Texture '{}' has invalid dimensions or channel count", getName()); 
				return KLS_FAILURE; 
			}

			const int m_FormatChannels = textureInfo.m_Format == KLS_TEXTURE_FORMAT::R || textureInfo.m_Format == KLS_TEXTURE_FORMAT::DEPTH ||	textureInfo.m_Format == KLS_TEXTURE_FORMAT::STENCIL ||
				textureInfo.m_Format == KLS_TEXTURE_FORMAT::DEPTH_STENCIL ? 1 : (textureInfo.m_Format == KLS_TEXTURE_FORMAT::RG ? 2 : (textureInfo.m_Format == KLS_TEXTURE_FORMAT::RGB ? 3 : (textureInfo.m_Format == KLS_TEXTURE_FORMAT::RGBA ? 4 : 0)));
			if (m_FormatChannels != textureInfo.m_Channels) 
			{
				KLS_WARN("Texture '{}' has mismatched format and channel count", getName()); 
				return KLS_FAILURE;
			}

			std::size_t m_ComponentBytes = 0;
			switch (textureInfo.m_DataType)
			{
			case KLS_TEXTURE_DATA_TYPE::UINT8:
			case KLS_TEXTURE_DATA_TYPE::SINT8:
			case KLS_TEXTURE_DATA_TYPE::UNORM8:
			case KLS_TEXTURE_DATA_TYPE::SNORM8:
				m_ComponentBytes = 1;
				break;
			case KLS_TEXTURE_DATA_TYPE::UINT16:
			case KLS_TEXTURE_DATA_TYPE::SINT16:
			case KLS_TEXTURE_DATA_TYPE::UNORM16:
			case KLS_TEXTURE_DATA_TYPE::SNORM16:
			case KLS_TEXTURE_DATA_TYPE::FLOAT16:
				m_ComponentBytes = 2;
				break;
			case KLS_TEXTURE_DATA_TYPE::UINT32:
			case KLS_TEXTURE_DATA_TYPE::SINT32:
			case KLS_TEXTURE_DATA_TYPE::FLOAT32:
				m_ComponentBytes = 4;
				break;
			default:
				KLS_WARN("Texture '{}' has unsupported data type", getName()); 
				return KLS_FAILURE;
			}

			const std::size_t m_Width = static_cast<std::size_t>(textureInfo.m_Width);
			const std::size_t m_Height = static_cast<std::size_t>(textureInfo.m_Height);
			const std::size_t m_Channels = static_cast<std::size_t>(textureInfo.m_Channels);
			const std::size_t m_MaxSize = std::numeric_limits<std::size_t>::max();
			if (m_Width > m_MaxSize / m_Channels || m_Width * m_Channels > m_MaxSize / m_ComponentBytes)
			{
				KLS_WARN("Texture '{}' has dimensions that are too large", getName());
				return KLS_FAILURE;
			}
			const std::size_t m_MinimumRowPitch = m_Width * m_Channels * m_ComponentBytes;
			if (textureInfo.m_RowPitch == 0) { textureInfo.m_RowPitch = m_MinimumRowPitch; }
			if (textureInfo.m_RowPitch < m_MinimumRowPitch || m_Height > m_MaxSize / textureInfo.m_RowPitch)
			{
				KLS_WARN("Texture '{}' has row pitch that is too small or height that is too large", getName());
				return KLS_FAILURE;
			}
			const std::size_t m_MinimumSlicePitch = textureInfo.m_RowPitch * m_Height;
			if (textureInfo.m_SlicePitch == 0) { textureInfo.m_SlicePitch = m_MinimumSlicePitch; }
			if (textureInfo.m_SlicePitch < m_MinimumSlicePitch || textureInfo.m_TextureData.size() < textureInfo.m_SlicePitch)
			{
				KLS_WARN("Texture '{}' has slice pitch that is too small or texture data that is too small", getName());
				return KLS_FAILURE;
			}

			// An asset has one loader at a time, so the next revision number stays valid until it is published.
			textureInfo.m_Revision = getRevision() + 1;
			m_Snapshot.store(std::make_shared<const KLS_Texture_CPU_Info>(std::move(textureInfo)),std::memory_order_release);
			publishRevision();
			return KLS_SUCCESS;
		}

		// Returns the latest published data, or null if none has been published. Safe from any thread.
		KLS_Texture_CPU::KLS_Texture_CPU_Snapshot KLS_Texture_CPU::getSnapshot() const noexcept { return m_Snapshot.load(std::memory_order_acquire); }

		void KLS_Texture_CPU::dump(const std::string& prestring) const
		{
			const auto m_Data = getSnapshot();
			if (m_Data == nullptr)
			{
				KLS_WARN("{} {} '{}' has no data", getUUID(), prestring, getName());
				return;
			}
			KLS_INFO("{} {} '{}' width: {}, height: {}, channels: {}, data size: {}", getUUID(), prestring, getName(), m_Data->m_Width, m_Data->m_Height, m_Data->m_Channels, m_Data->m_TextureData.size());
		}

	}
}
