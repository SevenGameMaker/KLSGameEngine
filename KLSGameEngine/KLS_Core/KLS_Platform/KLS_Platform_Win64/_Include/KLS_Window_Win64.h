// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Window.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_Window_Win64 class
		*
		*/
		class KLS_Window_Win64 : public KLS_Window
		{
		public:
			// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
			KLS_Window_Win64();
			virtual ~KLS_Window_Win64();

			// set all variables to a known value
			virtual void initialize();

			// dual creation allows for good error handling
			virtual bool create(const KLS_WindowCreationParameters& params) override;

			// final creation method
			virtual bool postCreate();

			// Release the wrapper and destroy only engine-owned windows.
			bool cleanup() override;

			virtual void* getHandle() const override;
			virtual bool ownsHandle() const override;
			virtual bool isOpen() const override;
			virtual bool getClientSize(int& width, int& height) const override;
			virtual bool pumpMessages() override;
			virtual bool setTitle(const std::wstring& title) override;

		public:
			static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

			HWND m_WindowHandle = nullptr;
			bool m_OwnsWindow = false;
			bool m_IsOpen = false;

			int     width = 0;
			int     height = 0;
			bool	m_Minimized = false;
			bool	m_Maximized = false;

		};


	} // end core
} // end KLS
