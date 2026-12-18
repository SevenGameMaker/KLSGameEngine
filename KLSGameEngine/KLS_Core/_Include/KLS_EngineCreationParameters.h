// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_EnumMagic.h>
#include <filesystem>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_EngineCreationParameters struct
		*
		*/
		struct KLS_EngineCreationParameters
		{
		public:
			KLS_PLATFORM m_Platform = KLS_PLATFORM::KLSP_WIN64; // default to Win64 for now
			KLS_DRIVERTYPE m_DriverType = KLS_DRIVERTYPE::KLSDT_VULKAN; // default to Vulkan for now
			KLS_PRESENT_MODE m_PresentMode = KLS_PRESENT_MODE::KLS_MAILBOX;// :KLS_IMMEDIATE;//  :KLS_FIFO; // FIFO is the Vulkan-required default
			bool m_EnableFrustumCulling = true;
			std::uint32_t m_FramesInFlight = 1;
			size_t m_ThreadCount = 10;
			std::filesystem::path m_AssetDirectory = std::filesystem::current_path() / "Assets"; // default to current directory + "Assets"
			// Optional versioned project file. When set, its asset root overrides m_AssetDirectory.
			std::filesystem::path m_ProjectFile;

			void dump()
			{
				KLS_TRACE("KLS_EngineCreationParameters::dump()");
				KLS_TRACE("  Platform: {}", KLS_ENUM_TO_STRING(m_Platform));
				KLS_TRACE("  Driver Type: {}", KLS_ENUM_TO_STRING(m_DriverType));
				KLS_TRACE("  Present Mode: {}", KLS_ENUM_TO_STRING(m_PresentMode));
				KLS_TRACE("  Frustum Culling: {}", m_EnableFrustumCulling ? "enabled" : "disabled");
				KLS_TRACE("  Frames In Flight: {}", m_FramesInFlight);
				KLS_TRACE("  Thread Count: {}", m_ThreadCount);
				if (!m_ProjectFile.empty()) { KLS_TRACE("  Project File: {}", m_ProjectFile.string()); }
			}
		};


	} // end core
} // end KLS
