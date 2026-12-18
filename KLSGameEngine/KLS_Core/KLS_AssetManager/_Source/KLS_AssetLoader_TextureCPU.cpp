#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define TINYDDSLOADER_IMPLEMENTATION
#include <tinyddsloader.h>
#define BCDEC_BC4BC5_PRECISE
#define BCDEC_IMPLEMENTATION
#include <bcdec.h>

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_TextureCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetPathUtils.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cwctype>
#include <fstream>
#include <limits>
#include <utility>

namespace KLS
{
	namespace core
	{
		namespace
		{
			// Rejects decompression bombs before any pixel memory is allocated.
			constexpr int KLS_MAX_TEXTURE_DIMENSION = 16384;
			constexpr size_t KLS_MAX_TEXTURE_BYTES = size_t(1) << 30;

			// Opens an image file for reading in binary mode. Returns nullptr on failure.
			FILE* OpenImageFile(const std::filesystem::path& path)
			{
				FILE* m_File = nullptr;
				if (_wfopen_s(&m_File, path.c_str(), L"rb") != 0)
				{
					KLS_WARN("Unable to open image file: {}", path.string()); 
					return nullptr;
				}
				return m_File;
			}

			bool LoadDDS(const std::filesystem::path& path, KLS_Texture_CPU& texture)
			{
				// Load the DDS file using tinyddsloader
				std::ifstream m_File(path, std::ios::binary);
				if (!m_File) { KLS_WARN("Unable to open DDS texture file: {}", path.string()); return KLS_FAILURE; }

				tinyddsloader::DDSFile m_DDS;
				if (m_DDS.Load(m_File) != tinyddsloader::Success) { KLS_WARN("Unable to parse DDS texture: {}", path.string());	return KLS_FAILURE;	}

				// Validate the DDS file
				if (m_DDS.GetTextureDimension() != tinyddsloader::DDSFile::TextureDimension::Texture2D || m_DDS.GetDepth() > 1 || m_DDS.GetArraySize() != 1 || m_DDS.IsCubemap())
					{ KLS_WARN("DDS texture '{}' is not a single 2D image", path.string());	return KLS_FAILURE; }

				const uint32_t m_Width = m_DDS.GetWidth();
				const uint32_t m_Height = m_DDS.GetHeight();
				if (m_Width == 0 || m_Height == 0 || m_Width > static_cast<uint32_t>(std::numeric_limits<int>::max()) || m_Height > static_cast<uint32_t>(std::numeric_limits<int>::max()))
					{ KLS_WARN("DDS texture '{}' has invalid dimensions", path.string()); return KLS_FAILURE;	}

				const auto* m_Image = m_DDS.GetImageData(0, 0);
				if (m_Image == nullptr || m_Image->m_mem == nullptr) { KLS_WARN("DDS texture '{}' has no base image data", path.string()); return KLS_FAILURE; }

				using Format = tinyddsloader::DDSFile::DXGIFormat;
				const Format m_Format = m_DDS.GetFormat();
				size_t m_BlockBytes = 0;
				int m_Channels = 4;
				bool m_SignedChannels = false;
				switch (m_Format)
				{
				case Format::BC1_Typeless:
				case Format::BC1_UNorm:
				case Format::BC1_UNorm_SRGB:
					m_BlockBytes = BCDEC_BC1_BLOCK_SIZE;
					break;
				case Format::BC2_Typeless:
				case Format::BC2_UNorm:
				case Format::BC2_UNorm_SRGB:
					m_BlockBytes = BCDEC_BC2_BLOCK_SIZE;
					break;
				case Format::BC3_Typeless:
				case Format::BC3_UNorm:
				case Format::BC3_UNorm_SRGB:
					m_BlockBytes = BCDEC_BC3_BLOCK_SIZE;
					break;
				case Format::BC4_Typeless:
				case Format::BC4_UNorm:
					m_BlockBytes = BCDEC_BC4_BLOCK_SIZE;
					m_Channels = 1;
					break;
				case Format::BC4_SNorm:
					m_BlockBytes = BCDEC_BC4_BLOCK_SIZE;
					m_Channels = 1;
					m_SignedChannels = true;
					break;
				case Format::BC5_Typeless:
				case Format::BC5_UNorm:
					m_BlockBytes = BCDEC_BC5_BLOCK_SIZE;
					m_Channels = 2;
					break;
				case Format::BC5_SNorm:
					m_BlockBytes = BCDEC_BC5_BLOCK_SIZE;
					m_Channels = 2;
					m_SignedChannels = true;
					break;
				case Format::BC7_Typeless:
				case Format::BC7_UNorm:
				case Format::BC7_UNorm_SRGB:
					m_BlockBytes = BCDEC_BC7_BLOCK_SIZE;
					break;
				default:
					KLS_WARN("DDS texture '{}' uses an unsupported format ({})", path.string(), static_cast<uint32_t>(m_Format));
					return KLS_FAILURE;
				}

				const size_t m_WidthSize = static_cast<size_t>(m_Width);
				const size_t m_HeightSize = static_cast<size_t>(m_Height);
				const size_t m_ChannelSize = static_cast<size_t>(m_Channels);
				const size_t m_MaxSize = std::numeric_limits<size_t>::max();
				if (m_WidthSize > m_MaxSize / m_HeightSize || m_WidthSize * m_HeightSize > m_MaxSize / m_ChannelSize) { KLS_WARN("DDS texture '{}' is too large", path.string()); return KLS_FAILURE; }

				const size_t m_OutputSize = m_WidthSize * m_HeightSize * m_ChannelSize;
				const size_t m_BlocksWide = (m_WidthSize + 3) / 4;
				const size_t m_BlocksHigh = (m_HeightSize + 3) / 4;
				if (m_BlocksWide > m_MaxSize / m_BlockBytes) { KLS_WARN("DDS texture '{}' has an invalid block layout", path.string()); return KLS_FAILURE;	}

				const size_t m_MinimumRowPitch = m_BlocksWide * m_BlockBytes;
				const size_t m_SourcePitch = m_Image->m_memPitch;
				const size_t m_SourceSize = m_Image->m_memSlicePitch;
				if (m_SourcePitch < m_MinimumRowPitch || m_BlocksHigh - 1 > (m_MaxSize - m_MinimumRowPitch) / m_SourcePitch || (m_BlocksHigh - 1) * m_SourcePitch + m_MinimumRowPitch > m_SourceSize)
					{ KLS_WARN("DDS texture '{}' has truncated image data", path.string()); return KLS_FAILURE; }

				KLS_Texture_CPU::KLS_Texture_CPU_Info m_Info;
				m_Info.m_Width = static_cast<int>(m_Width);
				m_Info.m_Height = static_cast<int>(m_Height);
				m_Info.m_Channels = m_Channels;
				m_Info.m_Format = m_Channels == 1 ? KLS_TEXTURE_FORMAT::R : (m_Channels == 2 ? KLS_TEXTURE_FORMAT::RG : KLS_TEXTURE_FORMAT::RGBA);
				m_Info.m_DataType = KLS_TEXTURE_DATA_TYPE::UNORM8;
				m_Info.m_ColorSpace = (m_Format == Format::BC1_UNorm_SRGB || m_Format == Format::BC2_UNorm_SRGB || m_Format == Format::BC3_UNorm_SRGB || m_Format == Format::BC7_UNorm_SRGB) ? KLS_TEXTURE_COLOR_SPACE::SRGB : KLS_TEXTURE_COLOR_SPACE::LINEAR;
				m_Info.m_TextureData.resize(m_OutputSize);

				const auto* m_Source = static_cast<const uint8_t*>(m_Image->m_mem);
				const size_t m_OutputPitch = m_WidthSize * m_ChannelSize;
				for (size_t m_BlockY = 0; m_BlockY < m_BlocksHigh; ++m_BlockY)
				{
					for (size_t m_BlockX = 0; m_BlockX < m_BlocksWide; ++m_BlockX)
					{
						const uint8_t* m_CompressedBlock = m_Source + m_BlockY * m_SourcePitch + m_BlockX * m_BlockBytes;
						std::array<signed char, 64> m_DecodedBlock{};
						const int m_DecodedPitch = m_Channels * 4;
						switch (m_Format)
						{
						case Format::BC1_Typeless:
						case Format::BC1_UNorm:
						case Format::BC1_UNorm_SRGB:
							bcdec_bc1(m_CompressedBlock, m_DecodedBlock.data(), m_DecodedPitch);
							break;
						case Format::BC2_Typeless:
						case Format::BC2_UNorm:
						case Format::BC2_UNorm_SRGB:
							bcdec_bc2(m_CompressedBlock, m_DecodedBlock.data(), m_DecodedPitch);
							break;
						case Format::BC3_Typeless:
						case Format::BC3_UNorm:
						case Format::BC3_UNorm_SRGB:
							bcdec_bc3(m_CompressedBlock, m_DecodedBlock.data(), m_DecodedPitch);
							break;
						case Format::BC4_Typeless:
						case Format::BC4_UNorm:
						case Format::BC4_SNorm:
							bcdec_bc4(m_CompressedBlock, m_DecodedBlock.data(), m_DecodedPitch, m_SignedChannels);
							break;
						case Format::BC5_Typeless:
						case Format::BC5_UNorm:
						case Format::BC5_SNorm:
							bcdec_bc5(m_CompressedBlock, m_DecodedBlock.data(), m_DecodedPitch, m_SignedChannels);
							break;
						case Format::BC7_Typeless:
						case Format::BC7_UNorm:
						case Format::BC7_UNorm_SRGB:
							bcdec_bc7(m_CompressedBlock, m_DecodedBlock.data(), m_DecodedPitch);
							break;
						default:
							return KLS_FAILURE;
						}

						for (size_t m_PixelY = 0; m_PixelY < 4; ++m_PixelY)
						{
							const size_t m_Y = m_BlockY * 4 + m_PixelY;
							if (m_Y >= m_HeightSize) { break; }
							for (size_t m_PixelX = 0; m_PixelX < 4; ++m_PixelX)
							{
								const size_t m_X = m_BlockX * 4 + m_PixelX;
								if (m_X >= m_WidthSize) { break; }
								const size_t m_BlockOffset = (m_PixelY * 4 + m_PixelX) * m_ChannelSize;
								const size_t m_OutputOffset = m_Y * m_OutputPitch + m_X * m_ChannelSize;
								for (size_t m_Channel = 0; m_Channel < m_ChannelSize; ++m_Channel)
								{
									const int m_Value = static_cast<int>(m_DecodedBlock[m_BlockOffset + m_Channel]);
									m_Info.m_TextureData[m_OutputOffset + m_Channel] = m_SignedChannels ? static_cast<uint8_t>((m_Value + 127) * 255 / 254) : static_cast<uint8_t>(static_cast<unsigned char>(m_DecodedBlock[m_BlockOffset + m_Channel]));
								}
							}
						}
					}
				}

				return texture.createData(std::move(m_Info));
			}

		}

		KLS_ASSET_TYPE KLS_AssetLoader_TextureCPU::getAssetType() const noexcept
		{
			return KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU;
		}

		bool KLS_AssetLoader_TextureCPU::supports(const std::filesystem::path& path) const
		{
			const std::wstring m_Extension = LowerExtension(path);
			return m_Extension == L".png" || m_Extension == L".jpg" ||
				m_Extension == L".jpeg" || m_Extension == L".bmp" ||
				m_Extension == L".tga" || m_Extension == L".gif" ||
				m_Extension == L".psd" || m_Extension == L".hdr" ||
				m_Extension == L".pic" || m_Extension == L".pnm" ||
				m_Extension == L".ppm" || m_Extension == L".pgm" ||
				m_Extension == L".dds";
		}

		std::unique_ptr<KLS_Asset> KLS_AssetLoader_TextureCPU::createAsset(const KLS_UUID& uuid) const
		{
			return std::make_unique<KLS_Texture_CPU>(uuid);
		}

		std::unique_ptr<KLS_Asset> KLS_AssetLoader_TextureCPU::createDefaultAsset() const
		{
			auto m_Texture = std::make_unique<KLS_Texture_CPU>(KLS_UUID());
			if (!m_Texture->create(KLS_Texture_CPU::makeDefaultInfo()))
			{
				KLS_WARN("Unable to create default CPU texture asset"); 
				return nullptr;
			}
			m_Texture->setName("Default Texture");
			return m_Texture;
		}

		bool KLS_AssetLoader_TextureCPU::load(const std::filesystem::path& path, KLS_Asset& asset) const
		{
			auto* m_Texture = dynamic_cast<KLS_Texture_CPU*>(&asset);
			if (m_Texture == nullptr)
			{
				KLS_ERROR("Texture loader received a non-CPU-texture asset");
				return KLS_FAILURE;
			}

			if (LowerExtension(path) == L".dds") { return LoadDDS(path, *m_Texture); }

			FILE* m_File = OpenImageFile(path);
			if (m_File == nullptr) { KLS_WARN("Unable to open texture file: {}", path.string()); return KLS_FAILURE; }

			int m_Width = 0;
			int m_Height = 0;
			int m_Channels = 0;
			const bool m_IsHDR = stbi_is_hdr_from_file(m_File) != 0;
			std::rewind(m_File);
			const bool m_HasInfo = stbi_info_from_file(m_File, &m_Width, &m_Height, &m_Channels) != 0;
			std::rewind(m_File);
			if (!m_HasInfo || m_Width <= 0 || m_Height <= 0 || m_Channels < 1 ||
				m_Width > KLS_MAX_TEXTURE_DIMENSION || m_Height > KLS_MAX_TEXTURE_DIMENSION ||
				static_cast<size_t>(m_Width) * static_cast<size_t>(m_Height) * static_cast<size_t>(m_Channels) *
				(m_IsHDR ? sizeof(float) : sizeof(stbi_uc)) > KLS_MAX_TEXTURE_BYTES)
			{
				std::fclose(m_File);
				KLS_WARN("Texture '{}' has unreadable or excessive dimensions", path.string());
				return KLS_FAILURE;
			}
			void* m_Pixels = m_IsHDR
				? static_cast<void*>(stbi_loadf_from_file(m_File, &m_Width, &m_Height, &m_Channels, 0))
				: static_cast<void*>(stbi_load_from_file(m_File, &m_Width, &m_Height, &m_Channels, 0));
			std::fclose(m_File);

			if (m_Pixels == nullptr)
			{
				const char* m_Reason = stbi_failure_reason();
				KLS_WARN("Unable to decode texture '{}': {}", path.string(),(m_Reason != nullptr) ? m_Reason : "unknown image decode error");
				return KLS_FAILURE;
			}

			struct PixelBufferGuard
			{
				void* m_Pixels;
				~PixelBufferGuard() { stbi_image_free(m_Pixels); }
			} m_PixelGuard{ m_Pixels };

			if (m_Width <= 0 || m_Height <= 0 || m_Channels < 1 || m_Channels > 4)
			{
				KLS_WARN("Decoded texture has invalid dimensions or channel count: {}", path.string());
				return KLS_FAILURE;
			}

			const size_t m_WidthSize = static_cast<size_t>(m_Width);
			const size_t m_HeightSize = static_cast<size_t>(m_Height);
			const size_t m_ChannelSize = static_cast<size_t>(m_Channels);
			const size_t m_ComponentSize = m_IsHDR ? sizeof(float) : sizeof(stbi_uc);
			const size_t m_MaxSize = std::numeric_limits<size_t>::max();
			if (m_WidthSize > m_MaxSize / m_HeightSize ||
				m_WidthSize * m_HeightSize > m_MaxSize / m_ChannelSize ||
				m_WidthSize * m_HeightSize * m_ChannelSize > m_MaxSize / m_ComponentSize)
			{
				KLS_WARN("Decoded texture is too large: {}", path.string());
				return KLS_FAILURE;
			}

			const size_t m_RowPitch = m_WidthSize * m_ChannelSize * m_ComponentSize;
			const size_t m_ByteCount = m_RowPitch * m_HeightSize;
			const auto* m_Bytes = static_cast<const uint8_t*>(m_Pixels);
			KLS_Texture_CPU::KLS_Texture_CPU_Info m_Info;
			m_Info.m_Width = m_Width;
			m_Info.m_Height = m_Height;
			m_Info.m_Channels = m_Channels;
			m_Info.m_Format = m_Channels == 1 ? KLS_TEXTURE_FORMAT::R : (m_Channels == 2 ? KLS_TEXTURE_FORMAT::RG : (m_Channels == 3 ? KLS_TEXTURE_FORMAT::RGB : KLS_TEXTURE_FORMAT::RGBA));
			m_Info.m_DataType = m_IsHDR ? KLS_TEXTURE_DATA_TYPE::FLOAT32 : KLS_TEXTURE_DATA_TYPE::UNORM8;
			m_Info.m_RowPitch = m_RowPitch;
			m_Info.m_SlicePitch = m_ByteCount;
			m_Info.m_TextureData.assign(m_Bytes, m_Bytes + m_ByteCount);
			return m_Texture->createData(std::move(m_Info));
		}
	}
}