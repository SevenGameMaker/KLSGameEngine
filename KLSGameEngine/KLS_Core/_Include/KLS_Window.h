// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_EngineCreationParameters.h>
#include <KLS_Core/_Include/KLS_WindowCreationParameters.h>
#include <KLS_Core/_Include/KLS_KeyCodes.h>
#include <KLS_Core/_Include/KLS_EventHandler.h>
#include <KLS_Core/_Include/KLS_Event.h>
#include <KLS_Core/_Include/KLS_EventHandler.h>
#include <KLS_Core/_Include/KLS_Event.h>
#include <cstdint>
#include <functional>
#include <bitset>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		class KLS_Window;

/*
		enum class KLS_WINDOW_EVENT_TYPE
		{
			KEY_DOWN,
            KEY_UP,
            FOCUS_LOST,
			MOUSE_BUTTON_DOWN,
			MOUSE_BUTTON_UP,
			MOUSE_MOVE,
			MOUSE_WHEEL,
			TEXT_INPUT,
			CLOSE_REQUESTED,
			RESIZED
		};
*/
        enum class KLS_MOUSE_BUTTON : std::uint8_t
        {
            NONE,
            LEFT,
            RIGHT,
            MIDDLE,
            X1,
            X2
        };

/*		struct KLS_WindowEvent
		{
			KLS_WINDOW_EVENT_TYPE m_Type = KLS_WINDOW_EVENT_TYPE::KEY_DOWN;
			KLS_Window* m_Window = nullptr;
			KLS_WindowId m_WindowId = KLS_INVALID_WINDOW_ID;
			KLS_KEYCODE m_KeyCode = KLS_KEYCODE::KEY_UNKNOWN;
			int m_Width = 0;
			int m_Height = 0;
            KLS_MOUSE_BUTTON m_MouseButton = KLS_MOUSE_BUTTON::NONE;
            int m_MouseX = 0;
            int m_MouseY = 0;
			int m_MouseWheelDelta = 0;
			// A UTF-16 code unit from the platform text-input stream (surrogate pairs arrive as two events).
			std::uint32_t m_TextCodeUnit = 0;
		};
*/
		/*
		* KLS_Window class
		*
		*/
		class KLS_Window
		{
		public:
			// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
			KLS_Window();
			virtual ~KLS_Window();

			// set all variables to a known value
			virtual void initialize() = 0;

			// dual creation allows for good error handling
			virtual bool create(const KLS_WindowCreationParameters& params) = 0;

			// final creation method
			virtual bool postCreate() = 0;

			// Releases this class's state, then returns KLS_FAILURE as the cleanup-cascade sentinel.
			virtual bool cleanup();

			virtual void* getHandle() const = 0;
			virtual bool ownsHandle() const = 0;
			virtual bool isOpen() const = 0;
			virtual bool getClientSize(int& width, int& height) const = 0;
			virtual bool pumpMessages() = 0;
			virtual bool setTitle(const std::wstring& title) = 0;

			KLS_WindowId getId() const { return m_WindowId; }
			void setId(KLS_WindowId id) { m_WindowId = id; }
			void setKLSEventHandler(KLS_EventHandler* handler) { m_KLSEventHandler = handler; }
  
			bool sendEvent(const KLS_Event& event) const;

		protected:
			//bool notifyEvent(const KLS_WindowEvent& event) const;
		private:
            friend class KLS_WindowManager;
 			KLS_WindowId m_WindowId = KLS_INVALID_WINDOW_ID;
			KLS_EventHandler* m_KLSEventHandler = nullptr;

		};

		extern KLS_Window* KLS_createWindow(KLS_PLATFORM platform, const KLS_WindowCreationParameters& params);

	} // end core
} // end KLS
