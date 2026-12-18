#pragma once

#include <cstdint>

namespace KLS
{
namespace core
{
	enum class KLS_TEXTURE_DIMENSION : std::uint8_t
	{
		TEXTURE_1D,
		TEXTURE_2D,
		TEXTURE_3D,
		CUBE
	};

	// Component layout and numeric interpretation are independent so CPU and GPU
	// representations can differ without exposing backend-specific formats.
	enum class KLS_TEXTURE_FORMAT : std::uint8_t
	{
		R,
		RG,
		RGB,
		RGBA,
		DEPTH,
		STENCIL,
		DEPTH_STENCIL
	};

	enum class KLS_TEXTURE_DATA_TYPE : std::uint8_t
	{
		UINT8,
		SINT8,
		UNORM8,
		SNORM8,
		UINT16,
		SINT16,
		UNORM16,
		SNORM16,
		FLOAT16,
		UINT32,
		SINT32,
		FLOAT32
	};

	enum class KLS_TEXTURE_COLOR_SPACE : std::uint8_t
	{
		LINEAR,
		SRGB
	};

	enum class KLS_TEXTURE_USAGE : std::uint32_t
	{
		NONE = 0,
		SAMPLED = 1u << 0,
		STORAGE = 1u << 1,
		COLOR_ATTACHMENT = 1u << 2,
		DEPTH_STENCIL_ATTACHMENT = 1u << 3,
		TRANSFER_SOURCE = 1u << 4,
		TRANSFER_DESTINATION = 1u << 5
	};

	constexpr KLS_TEXTURE_USAGE operator|(KLS_TEXTURE_USAGE lhs, KLS_TEXTURE_USAGE rhs) noexcept
	{
		return static_cast<KLS_TEXTURE_USAGE>(static_cast<std::uint32_t>(lhs) | static_cast<std::uint32_t>(rhs));
	}

	constexpr bool KLS_HAS_TEXTURE_USAGE(KLS_TEXTURE_USAGE value, KLS_TEXTURE_USAGE flag) noexcept
	{
		return (static_cast<std::uint32_t>(value) & static_cast<std::uint32_t>(flag)) != 0;
	}

	enum class KLS_TEXTURE_FILTER : std::uint8_t
	{
		NEAREST,
		LINEAR
	};

	enum class KLS_TEXTURE_ADDRESS_MODE : std::uint8_t
	{
		REPEAT,
		MIRRORED_REPEAT,
		CLAMP_TO_EDGE,
		CLAMP_TO_BORDER
	};

	struct KLS_TextureDescription
	{
		KLS_TEXTURE_DIMENSION m_Dimension = KLS_TEXTURE_DIMENSION::TEXTURE_2D;
		KLS_TEXTURE_FORMAT m_Format = KLS_TEXTURE_FORMAT::RGBA;
		KLS_TEXTURE_DATA_TYPE m_DataType = KLS_TEXTURE_DATA_TYPE::UNORM8;
		KLS_TEXTURE_COLOR_SPACE m_ColorSpace = KLS_TEXTURE_COLOR_SPACE::LINEAR;
		KLS_TEXTURE_USAGE m_Usage = KLS_TEXTURE_USAGE::SAMPLED | KLS_TEXTURE_USAGE::TRANSFER_DESTINATION;
		std::uint32_t m_Width = 0;
		std::uint32_t m_Height = 1;
		std::uint32_t m_Depth = 1;
		std::uint32_t m_MipLevels = 1;
		std::uint32_t m_ArrayLayers = 1;
	};

	struct KLS_TextureSamplerDescription
	{
		KLS_TEXTURE_FILTER m_MinFilter = KLS_TEXTURE_FILTER::LINEAR;
		KLS_TEXTURE_FILTER m_MagFilter = KLS_TEXTURE_FILTER::LINEAR;
		KLS_TEXTURE_ADDRESS_MODE m_AddressU = KLS_TEXTURE_ADDRESS_MODE::REPEAT;
		KLS_TEXTURE_ADDRESS_MODE m_AddressV = KLS_TEXTURE_ADDRESS_MODE::REPEAT;
		KLS_TEXTURE_ADDRESS_MODE m_AddressW = KLS_TEXTURE_ADDRESS_MODE::REPEAT;
		float m_MinLod = 0.0f;
		float m_MaxLod = 0.0f;
	};
}
}
