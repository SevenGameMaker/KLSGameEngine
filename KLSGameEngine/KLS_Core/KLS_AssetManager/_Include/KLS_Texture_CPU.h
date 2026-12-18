// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_TextureTypes.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>

#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_Texture_CPU class
		*
		*/
		class KLS_Texture_CPU : public KLS_Asset
		{
		public:
			struct KLS_Texture_CPU_Info
			{
				int m_Width = 0; // width of the texture in pixels
				int m_Height = 0; // height of the texture in pixels
				int m_Channels = 0; // number of channels in the texture (1-4)
				KLS_TEXTURE_FORMAT m_Format = KLS_TEXTURE_FORMAT::RGBA; // format of the texture (R, RG, RGB, RGBA, DEPTH, STENCIL, DEPTH_STENCIL)
				KLS_TEXTURE_DATA_TYPE m_DataType = KLS_TEXTURE_DATA_TYPE::UNORM8; // data type of the texture (UINT8, SINT8, UNORM8, SNORM8, UINT16, SINT16, UNORM16, SNORM16, FLOAT16, UINT32, SINT32, FLOAT32)
				KLS_TEXTURE_COLOR_SPACE m_ColorSpace = KLS_TEXTURE_COLOR_SPACE::LINEAR; // color space of the texture (LINEAR, SRGB)
				std::size_t m_RowPitch = 0; // number of bytes between the start of one row of pixels and the start of the next row of pixels
				std::size_t m_SlicePitch = 0; // number of bytes between the start of one slice of pixels and the start of the next slice of pixels (for 3D textures)
				// assigned when the data is published; 0 means never published
				std::uint64_t m_Revision = 0; // the revision number of the texture data; incremented each time the data is published
				std::vector<uint8_t> m_TextureData; // the actual texture data in bytes
			};

			// Published data is immutable. A reload swaps in a new snapshot; readers keep the one they hold.
			using KLS_Texture_CPU_Snapshot = std::shared_ptr<const KLS_Texture_CPU_Info>;

		private:
			// The latest published data, or null if none has been published. Safe from any thread.
			std::atomic<KLS_Texture_CPU_Snapshot> m_Snapshot;

		public:
			// class constructor and destructor. The default constructor is for the "missing asset" placeholder.
			KLS_Texture_CPU();
			explicit KLS_Texture_CPU(const KLS_UUID& uuid);
			~KLS_Texture_CPU() override;

			// the "missing asset" placeholder. The GPU default is built from this too.
			static KLS_Texture_CPU_Info makeDefaultInfo();

			// Creates a texture from the given info. Returns false if the info is invalid. The texture data is copied.
			bool create(KLS_Texture_CPU_Info textureInfo);

			// Creates the data from the given info. Returns false if the info is invalid. The texture data is copied.
			bool createData(KLS_Texture_CPU_Info textureInfo);

			// Returns the latest published data, or null if none has been published. Safe from any thread.
			KLS_Texture_CPU_Snapshot getSnapshot() const noexcept;

			// Dumps the texture info to the log for debugging. Safe from any thread.
			virtual void dump(const std::string& prestring) const;
		};


	} // end core
} // end KLS