// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/KLS_EventHandler.h>
#include <cstdint>
#include <string>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		using KLS_WindowId = std::uint64_t;
		constexpr KLS_WindowId KLS_INVALID_WINDOW_ID = 0;
		using KLS_ViewId = std::uint64_t;
		constexpr KLS_ViewId KLS_INVALID_VIEW_ID = 0;

		struct KLS_WindowCreationParameters
		{
			KLS_WindowId m_WindowId = KLS_INVALID_WINDOW_ID;
			int m_Width = 800;
			int m_Height = 600;
			std::wstring m_Title = L"KLS Game Engine";
			void* m_NativeHandle = nullptr; // optional, non-owning native window handle (HWND on Win64)
			KLS_EventHandler* m_EventHandler = nullptr;
		};

	} // end core
} // end KLS
