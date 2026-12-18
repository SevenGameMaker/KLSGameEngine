// parse this file only once
#pragma once

// include the needed header files
// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Event.h>
#include <KLS_Core/_Include/KLS_KeyCodes.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		class KLS_EventHandler
		{
		private:
			int m_EventHandlerId = 0;
			std::string m_EventHandlerName = "EventHandler";

		public:
			int getEventHandlerId() const { return m_EventHandlerId; }
			void setEventHandlerId(int id) { m_EventHandlerId = id; }
			const std::string& getEventHandlerName() const { return m_EventHandlerName; }
			void setEventHandlerName(const std::string& name) { m_EventHandlerName = name; }

			// global input state — intentionally static for single-window access from anywhere
			static KLS_KEYSTATE m_Keyboard[KLS_KEYCODE::KEY_COUNT];

			static bool IsKeyPressed(KLS_KEYCODE keycode) { return (m_Keyboard[keycode] == KLSKS_DOWN || m_Keyboard[keycode] == KLSKS_PRESSED); }

			static bool IsKeyUp(KLS_KEYCODE keycode) { return (m_Keyboard[keycode] == KLSKS_UP || m_Keyboard[keycode] == KLSKS_RELEASED); }

			static int m_MouseX;

			static int m_MouseY;

			static bool m_LButton;
			static bool m_LButtonFirst;

			static bool m_MButton;
			static bool m_MButtonFirst;

			static bool m_RButton;
			static bool m_RButtonFirst;

		public:
			static int MouseX() { return m_MouseX; }

			static int MouseY() { return m_MouseY; }

			static bool LButton() { return m_LButton; }
			static bool LButtonFirst() { return m_LButtonFirst; }

			static bool MButton() { return m_MButton; }
			static bool MButtonFirst() { return m_MButtonFirst; }

			static bool RButton() { return m_RButton; }
			static bool RButtonFirst() { return m_RButtonFirst; }

			static void clearFirstButtons() { m_LButtonFirst = false; m_MButtonFirst = false; m_RButtonFirst = false; }
		public:
			KLS_EventHandler();

			virtual ~KLS_EventHandler();

			virtual bool onEvent(const KLS_Event& e);

			virtual bool onEventSystem(const KLS_Event& e);

			virtual bool onSystemClose(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemWindowMoved(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemWindowSized(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemWindowIconified(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }
			virtual bool onSystemWindowRestoredFromIconified(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemFrameBufferResized(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemWindowFocused(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemMouseEnter(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemMouseExit(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemFilenameDrop(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemLevelAdded(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemLevelRemoved(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemLevelPreChange(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onSystemLevelChanged(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onEventMouse(const KLS_Event& e);

			virtual bool onLMousePressed(const KLS_Event& e) { m_LButton = true; m_LButtonFirst = true; KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onMMousePressed(const KLS_Event& e) { m_MButton = true; m_MButtonFirst = true; KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onRMousePressed(const KLS_Event& e) { m_RButton = true; m_RButtonFirst = true; KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onLMouseReleased(const KLS_Event& e) { m_LButton = false; KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onMMouseReleased(const KLS_Event& e) { m_MButton = false; KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onRMouseReleased(const KLS_Event& e) { m_RButton = false; KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onMouseMoved(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onMouseWheel(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onEventKeyboard(const KLS_Event& e);

			virtual bool onKeyDown(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onKeyUp(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onTextInput(const KLS_Event& e) { KLS_LOG_EVENT(e); return KLS_FAILURE; }

			virtual bool onEventGame(const KLS_Event& e);

		};

	} // end namespace core
} // end namespace KLS