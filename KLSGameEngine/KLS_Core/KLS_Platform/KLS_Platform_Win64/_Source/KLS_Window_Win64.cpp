// include the needed header files
#include <KLS_Core/KLS_Platform/KLS_Platform_Win64/_Include/KLS_Window_Win64.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_EventHandler.h>
#include <KLS_Core/_Include/KLS_Event.h>
#include <ImGui.h>
#include <mutex>
#include <windowsx.h>

#pragma comment(lib, "user32.lib")
// KLS_WINDOW_EVENT_TYPE::TEXT_INPUT needs handled

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		// ====================================================================
				//  Win32 virtual-key -> KLS_KEYCODE translation
				// ====================================================================
		static KLS_KEYCODE translateVKey(WPARAM vk, LPARAM lParam)
		{
			const bool extended = (lParam & (1 << 24)) != 0;

			switch (vk)
			{
			case VK_SPACE:      return KEY_SPACE;
			case VK_ESCAPE:     return KEY_ESCAPE;
			case VK_RETURN:     return extended ? KEY_KP_ENTER : KEY_ENTER;
			case VK_TAB:        return KEY_TAB;
			case VK_BACK:       return KEY_BACKSPACE;
			case VK_INSERT:     return KEY_INSERT;
			case VK_DELETE:     return KEY_DELETE;
			case VK_RIGHT:      return KEY_RIGHT;
			case VK_LEFT:       return KEY_LEFT;
			case VK_DOWN:       return KEY_DOWN;
			case VK_UP:         return KEY_UP;
			case VK_PRIOR:      return KEY_PAGE_UP;
			case VK_NEXT:       return KEY_PAGE_DOWN;
			case VK_HOME:       return KEY_HOME;
			case VK_END:        return KEY_END;
			case VK_CAPITAL:    return KEY_CAPS_LOCK;
			case VK_SCROLL:     return KEY_SCROLL_LOCK;
			case VK_NUMLOCK:    return KEY_NUM_LOCK;
			case VK_SNAPSHOT:   return KEY_PRINT_SCREEN;
			case VK_PAUSE:      return KEY_PAUSE;
			case VK_F1:         return KEY_F1;
			case VK_F2:         return KEY_F2;
			case VK_F3:         return KEY_F3;
			case VK_F4:         return KEY_F4;
			case VK_F5:         return KEY_F5;
			case VK_F6:         return KEY_F6;
			case VK_F7:         return KEY_F7;
			case VK_F8:         return KEY_F8;
			case VK_F9:         return KEY_F9;
			case VK_F10:        return KEY_F10;
			case VK_F11:        return KEY_F11;
			case VK_F12:        return KEY_F12;
			case VK_F13:        return KEY_F13;
			case VK_F14:        return KEY_F14;
			case VK_F15:        return KEY_F15;
			case VK_F16:        return KEY_F16;
			case VK_F17:        return KEY_F17;
			case VK_F18:        return KEY_F18;
			case VK_F19:        return KEY_F19;
			case VK_F20:        return KEY_F20;
			case VK_F21:        return KEY_F21;
			case VK_F22:        return KEY_F22;
			case VK_F23:        return KEY_F23;
			case VK_F24:        return KEY_F24;
			case VK_NUMPAD0:    return KEY_KP_0;
			case VK_NUMPAD1:    return KEY_KP_1;
			case VK_NUMPAD2:    return KEY_KP_2;
			case VK_NUMPAD3:    return KEY_KP_3;
			case VK_NUMPAD4:    return KEY_KP_4;
			case VK_NUMPAD5:    return KEY_KP_5;
			case VK_NUMPAD6:    return KEY_KP_6;
			case VK_NUMPAD7:    return KEY_KP_7;
			case VK_NUMPAD8:    return KEY_KP_8;
			case VK_NUMPAD9:    return KEY_KP_9;
			case VK_DECIMAL:    return KEY_KP_DECIMAL;
			case VK_DIVIDE:     return extended ? KEY_KP_DIVIDE : KEY_SLASH;
			case VK_MULTIPLY:   return KEY_KP_MULTIPLY;
			case VK_SUBTRACT:   return KEY_KP_SUBTRACT;
			case VK_ADD:        return KEY_KP_ADD;
			case VK_LSHIFT:     return KEY_LEFT_SHIFT;
			case VK_RSHIFT:     return KEY_RIGHT_SHIFT;
			case VK_SHIFT:
			{
				const UINT sc = static_cast<UINT>((lParam >> 16) & 0xFF);
				const UINT leftScan = MapVirtualKey(VK_LSHIFT, MAPVK_VK_TO_VSC);
				return (sc == leftScan) ? KEY_LEFT_SHIFT : KEY_RIGHT_SHIFT;
			}
			case VK_LCONTROL:   return KEY_LEFT_CONTROL;
			case VK_RCONTROL:   return KEY_RIGHT_CONTROL;
			case VK_CONTROL:    return extended ? KEY_RIGHT_CONTROL : KEY_LEFT_CONTROL;
			case VK_LMENU:      return KEY_LEFT_ALT;
			case VK_RMENU:      return KEY_RIGHT_ALT;
			case VK_MENU:       return extended ? KEY_RIGHT_ALT : KEY_LEFT_ALT;
			case VK_LWIN:       return KEY_LEFT_SUPER;
			case VK_RWIN:       return KEY_RIGHT_SUPER;
			case VK_APPS:       return KEY_MENU;
			case VK_OEM_1:      return KEY_SEMICOLON;
			case VK_OEM_PLUS:   return KEY_EQUAL;
			case VK_OEM_COMMA:  return KEY_COMMA;
			case VK_OEM_MINUS:  return KEY_MINUS;
			case VK_OEM_PERIOD: return KEY_PERIOD;
			case VK_OEM_2:      return KEY_SLASH;
			case VK_OEM_3:      return KEY_GRAVE_ACCENT;
			case VK_OEM_4:      return KEY_LEFT_BRACKET;
			case VK_OEM_5:      return KEY_BACKSLASH;
			case VK_OEM_6:      return KEY_RIGHT_BRACKET;
			case VK_OEM_7:      return KEY_APOSTROPHE;
			default:
				// Letters A-Z (65-90) and digits 0-9 (48-57) share values with KLS_KEYCODE
				if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
					return static_cast<KLS_KEYCODE>(vk);
				return KEY_UNKNOWN;
			}
		}

		namespace
		{
			constexpr wchar_t WindowClassName[] = L"KLSGameEngineWindow";
		}

		// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
		KLS_Window_Win64::KLS_Window_Win64()
		{
			KLS_TRACE("KLS_Window_Win64()");
		}

		KLS_Window_Win64::~KLS_Window_Win64()
		{
			KLS_TRACE("~KLS_Window_Win64()");
		}

		// set all variables to a known value
		void KLS_Window_Win64::initialize()
		{
			KLS_TRACE("KLS_Window_Win64::initialize()");
			m_WindowHandle = nullptr;
			m_OwnsWindow = false;
			m_IsOpen = false;
			
		}

		// dual creation allows for good error handling
		bool KLS_Window_Win64::create(const KLS_WindowCreationParameters& params)
		{
			KLS_TRACE("KLS_Window_Win64::create()");
	
			if (params.m_NativeHandle != nullptr)
			{
				HWND externalWindow = static_cast<HWND>(params.m_NativeHandle);
				if (!IsWindow(externalWindow))
				{
					KLS_ERROR("KLS_Window_Win64::create() received an invalid HWND");
					return KLS_FAILURE;
				}

				m_WindowHandle = externalWindow;
				m_IsOpen = true;
				return KLS_SUCCESS;
			}

			if (params.m_Width <= 0 || params.m_Height <= 0)
			{
				KLS_ERROR("KLS_Window_Win64::create() requires positive client dimensions");
				return KLS_FAILURE;
			}

			static std::once_flag registrationFlag;
			static bool classRegistered = false;
			std::call_once(registrationFlag, []()
			{
				HINSTANCE instance = GetModuleHandleW(nullptr);
				WNDCLASSEXW windowClass{};
				windowClass.cbSize = sizeof(windowClass);
				windowClass.style = CS_HREDRAW | CS_VREDRAW;
				windowClass.lpfnWndProc = &KLS_Window_Win64::WindowProc;
				windowClass.hInstance = instance;
				windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
				windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
				windowClass.lpszClassName = WindowClassName;

				if (RegisterClassExW(&windowClass) != 0)
				{
					classRegistered = true;
					return;
				}

				if (GetLastError() == ERROR_CLASS_ALREADY_EXISTS)
				{
					WNDCLASSEXW existingClass{};
					existingClass.cbSize = sizeof(existingClass);
					classRegistered = GetClassInfoExW(instance, WindowClassName, &existingClass) != FALSE
						&& existingClass.lpfnWndProc == &KLS_Window_Win64::WindowProc;
				}
			});

			if (!classRegistered)
			{
				KLS_ERROR("Failed to register the KLS Win64 window class (error {})", GetLastError());
				return KLS_FAILURE;
			}

			constexpr DWORD style = WS_OVERLAPPEDWINDOW;
			RECT windowRect{ 0, 0, params.m_Width, params.m_Height };
			if (!AdjustWindowRectEx(&windowRect, style, FALSE, 0))
			{
				KLS_ERROR("AdjustWindowRectEx failed (error {})", GetLastError());
				return KLS_FAILURE;
			}

			HINSTANCE instance = GetModuleHandleW(nullptr);
			m_OwnsWindow = true;
			m_WindowHandle = CreateWindowExW(
				0,
				WindowClassName,
				params.m_Title.c_str(),
				style,
				CW_USEDEFAULT,
				CW_USEDEFAULT,
				windowRect.right - windowRect.left,
				windowRect.bottom - windowRect.top,
				nullptr,
				nullptr,
				instance,
				this);
			if (m_WindowHandle == nullptr)
			{
				KLS_ERROR("CreateWindowExW failed (error {})", GetLastError());
				m_OwnsWindow = false;
				return KLS_FAILURE;
			}

			m_IsOpen = true;
			return KLS_SUCCESS;
		}

		// final creation method
		bool KLS_Window_Win64::postCreate()
		{
			KLS_TRACE("KLS_Window_Win64::postCreate()");
			if (m_OwnsWindow)
			{
				ShowWindow(m_WindowHandle, SW_SHOW);
				UpdateWindow(m_WindowHandle);
			}
			return KLS_SUCCESS;
		}

		// Release the wrapper and destroy only engine-owned windows.
		bool KLS_Window_Win64::cleanup()
		{
			KLS_TRACE("KLS_Window_Win64::cleanup()");
			if (m_OwnsWindow && m_WindowHandle != nullptr && IsWindow(m_WindowHandle)
				&& !DestroyWindow(m_WindowHandle) && IsWindow(m_WindowHandle))
			{
				KLS_ERROR("DestroyWindow failed during KLS_Window_Win64::cleanup() (error {})", GetLastError());
			}
			m_WindowHandle = nullptr;
			m_OwnsWindow = false;
			m_IsOpen = false;
			return KLS_Window::cleanup();
		}

		void* KLS_Window_Win64::getHandle() const
		{
			return static_cast<void*>(m_WindowHandle);
		}

		bool KLS_Window_Win64::ownsHandle() const
		{
			return m_OwnsWindow;
		}

		bool KLS_Window_Win64::isOpen() const
		{
			return m_IsOpen && m_WindowHandle != nullptr && IsWindow(m_WindowHandle) != FALSE;
		}

		bool KLS_Window_Win64::getClientSize(int& width, int& height) const
		{
			if (m_WindowHandle == nullptr || !IsWindow(m_WindowHandle))
			{
				return KLS_FAILURE;
			}

			RECT clientRect{};
			if (!GetClientRect(m_WindowHandle, &clientRect))
			{
				KLS_ERROR("GetClientRect failed (error {})", GetLastError());
				return KLS_FAILURE;
			}
			width = clientRect.right - clientRect.left;
			height = clientRect.bottom - clientRect.top;
			return KLS_SUCCESS;
		}

		bool KLS_Window_Win64::setTitle(const std::wstring& title)
		{
			if (m_WindowHandle == nullptr || !IsWindow(m_WindowHandle))
			{
				KLS_ERROR("Cannot set the title of a closed Win64 window");
				return KLS_FAILURE;
			}
			if (!SetWindowTextW(m_WindowHandle, title.c_str()))
			{
				KLS_ERROR("SetWindowTextW failed for window ID {} (error {})", getId(), GetLastError());
				return KLS_FAILURE;
			}
			return KLS_SUCCESS;
		}

		bool KLS_Window_Win64::pumpMessages()
		{
			if (!m_OwnsWindow)
			{
				return KLS_SUCCESS;
			}

			const HWND targetWindow = m_WindowHandle;
			MSG message{};
			while (targetWindow != nullptr && PeekMessageW(&message, targetWindow, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&message);
				DispatchMessageW(&message);
			}
			return KLS_SUCCESS;
		}

		bool ImGuiWantsMouse()
		{
			ImGuiIO& m_IO = ImGui::GetIO();
			return m_IO.WantCaptureMouse;
		}

		bool ImGuiWantsKeyboard()
		{
			ImGuiIO& m_IO = ImGui::GetIO();
			return m_IO.WantCaptureKeyboard;
		}

		//static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
		LRESULT CALLBACK KLS_Window_Win64::WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
		{
			KLS_Window_Win64* self = reinterpret_cast<KLS_Window_Win64*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
			//if (!self) return DefWindowProc(hwnd, msg, wParam, lParam);

			if (msg == WM_NCCREATE)
			{
				const auto* createParams = reinterpret_cast<const CREATESTRUCTW*>(lParam);
				self = static_cast<KLS_Window_Win64*>(createParams->lpCreateParams);
				self->m_WindowHandle = hwnd;
				SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
				return DefWindowProcW(hwnd, msg, wParam, lParam);
			}
			KLS_Event e = {};
			e.FromID = 1;// self->getId(); // why is this not working? it exceptions that self is null?
			e.FromName = "Win32Window";

			switch (msg)
			{
				// ── Window lifecycle ──────────────────────────────────────────
			case WM_CLOSE:
				self->m_IsOpen = false;
				e.EventType = KLS_EVT_SYSTEM;
				e.System.EventType = KLS_SYSTEM_CLOSE;
				self->sendEvent(e);
				PostQuitMessage(0);
				return 0;

			case WM_SIZE:
				self->width = static_cast<int>(LOWORD(lParam));
				self->height = static_cast<int>(HIWORD(lParam));

				e.EventType = KLS_EVT_SYSTEM;
				e.System.data0 = self->width;
				e.System.data1 = self->height;

				if (wParam == SIZE_MINIMIZED)
				{
					// if already minimized then do nothing, otherwise send the event
					if (self->m_Minimized) return DefWindowProc(hwnd, msg, wParam, lParam);;
					e.System.EventType = KLS_SYSTEM_WINDOWICONIFIED;
					self->m_Minimized = true;
					self->m_Maximized = false;
					self->sendEvent(e);
				}
				else
					if (wParam == SIZE_RESTORED)
					{
						if (self->m_Minimized)
						{
							e.System.EventType = KLS_SYSTEM_WINDOWRESTOREDFROMICONIFIED;
							self->m_Minimized = false;
							self->m_Maximized = false;
							self->sendEvent(e);
						}

						e.System.EventType = KLS_SYSTEM_WINDOWSIZED;
						self->m_Minimized = false;
						self->m_Maximized = false;
						self->sendEvent(e);
					}
					else
						if (wParam == SIZE_MAXIMIZED)
						{
							if (self->m_Minimized)
							{
								e.System.EventType = KLS_SYSTEM_WINDOWRESTOREDFROMICONIFIED;
								self->m_Minimized = false;
								self->m_Maximized = false;
								self->sendEvent(e);

								self->m_Minimized = false;
								self->m_Maximized = true;
								e.System.EventType = KLS_SYSTEM_WINDOWSIZED;
								self->sendEvent(e);
							}
							else
							{
								e.EventType = KLS_EVT_SYSTEM;
								e.System.data0 = self->width;
								e.System.data1 = self->height;
								e.System.EventType = KLS_SYSTEM_WINDOWSIZED;
								self->sendEvent(e);
							}
						}
				return 0;

			case WM_MOVE:
				e.EventType = KLS_EVT_SYSTEM;
				e.System.EventType = KLS_SYSTEM_WINDOWMOVED;
				e.System.data0 = static_cast<int>(LOWORD(lParam));
				e.System.data1 = static_cast<int>(HIWORD(lParam));
				self->sendEvent(e);
				return 0;

			case WM_SETFOCUS:
			case WM_KILLFOCUS:
				e.EventType = KLS_EVT_SYSTEM;
				e.System.EventType = KLS_SYSTEM_WINDOWFOCUS;
				e.System.wParam = static_cast<int64_t>(msg == WM_SETFOCUS ? 1 : 0);
				self->sendEvent(e);
				return 0;

			case WM_MOUSELEAVE:
				e.EventType = KLS_EVT_SYSTEM;
				e.System.EventType = KLS_SYSTEM_MOUSE_EXIT;
				self->sendEvent(e);
				return 0;

				// ── Keyboard ──────────────────────────────────────────────────
			case WM_KEYDOWN:
			case WM_SYSKEYDOWN:
			{
				//if (ImGuiWantsKeyboard()) return 0;
				KLS_KEYCODE key = translateVKey(wParam, lParam);
				if (key != KEY_UNKNOWN && key < KEY_COUNT) KLS_EventHandler::m_Keyboard[key] = KLSKS_DOWN;
				e.EventType = KLS_EVT_KEYBOARD;
				e.Keyboard.KeyDown = true;
				e.Keyboard.Key = key;
				e.Keyboard.Scancode = static_cast<int>((lParam >> 16) & 0xFF);
				self->sendEvent(e);
				return 0;
			}

			case WM_KEYUP:
			case WM_SYSKEYUP:
			{
				//if (ImGuiWantsKeyboard()) return 0;
				KLS_KEYCODE key = translateVKey(wParam, lParam);
				if (key != KEY_UNKNOWN && key < KEY_COUNT) KLS_EventHandler::m_Keyboard[key] = KLSKS_UP;
				e.EventType = KLS_EVT_KEYBOARD;
				e.Keyboard.KeyDown = false;
				e.Keyboard.Key = key;
				e.Keyboard.Scancode = static_cast<int>((lParam >> 16) & 0xFF);
				self->sendEvent(e);
				return 0;
			}

			// ── Mouse ────────────────────────────────────────────────────
			case WM_MOUSEMOVE:
				//if (ImGuiWantsMouse()) return 0;
				KLS_EventHandler::m_MouseX = GET_X_LPARAM(lParam);
				KLS_EventHandler::m_MouseY = GET_Y_LPARAM(lParam);
				e.EventType = KLS_EVT_MOUSE;
				e.Mouse.EventType = KLS_EVT_MOUSE_MOVED;
				e.Mouse.X = KLS_EventHandler::m_MouseX;
				e.Mouse.Y = KLS_EventHandler::m_MouseY;
				e.Mouse.LButton = KLS_EventHandler::m_LButton;
				e.Mouse.MButton = KLS_EventHandler::m_MButton;
				e.Mouse.RButton = KLS_EventHandler::m_RButton;
				e.Mouse.Shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
				e.Mouse.Control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
				self->sendEvent(e);
				return 0;

			case WM_LBUTTONDOWN:
				//if (ImGuiWantsMouse()) return 0;
				KLS_EventHandler::m_LButton = true;
				KLS_EventHandler::m_LButtonFirst = true;
				e.EventType = KLS_EVT_MOUSE;
				e.Mouse.EventType = KLS_EVT_LMOUSE_PRESSED;
				e.Mouse.X = GET_X_LPARAM(lParam);
				e.Mouse.Y = GET_Y_LPARAM(lParam);
				e.Mouse.LButton = true;
				e.Mouse.Shift = (wParam & MK_SHIFT) != 0;
				e.Mouse.Control = (wParam & MK_CONTROL) != 0;
				self->sendEvent(e);
				return 0;

			case WM_MBUTTONDOWN:
				//if (ImGuiWantsMouse()) return 0;
				KLS_EventHandler::m_MButton = true;
				KLS_EventHandler::m_MButtonFirst = true;
				e.EventType = KLS_EVT_MOUSE;
				e.Mouse.EventType = KLS_EVT_MMOUSE_PRESSED;
				e.Mouse.X = GET_X_LPARAM(lParam);
				e.Mouse.Y = GET_Y_LPARAM(lParam);
				e.Mouse.MButton = true;
				e.Mouse.Shift = (wParam & MK_SHIFT) != 0;
				e.Mouse.Control = (wParam & MK_CONTROL) != 0;
				self->sendEvent(e);
				return 0;

			case WM_RBUTTONDOWN:
				//if (ImGuiWantsMouse()) return 0;
				KLS_EventHandler::m_RButton = true;
				KLS_EventHandler::m_RButtonFirst = true;
				e.EventType = KLS_EVT_MOUSE;
				e.Mouse.EventType = KLS_EVT_RMOUSE_PRESSED;
				e.Mouse.X = GET_X_LPARAM(lParam);
				e.Mouse.Y = GET_Y_LPARAM(lParam);
				e.Mouse.RButton = true;
				e.Mouse.Shift = (wParam & MK_SHIFT) != 0;
				e.Mouse.Control = (wParam & MK_CONTROL) != 0;
				self->sendEvent(e);
				return 0;

			case WM_LBUTTONUP:
				//if (ImGuiWantsMouse()) return 0;
				KLS_EventHandler::m_LButton = false;
				e.EventType = KLS_EVT_MOUSE;
				e.Mouse.EventType = KLS_EVT_LMOUSE_RELEASED;
				e.Mouse.X = GET_X_LPARAM(lParam);
				e.Mouse.Y = GET_Y_LPARAM(lParam);
				self->sendEvent(e);
				return 0;

			case WM_MBUTTONUP:
				//if (ImGuiWantsMouse()) return 0;
				KLS_EventHandler::m_MButton = false;
				e.EventType = KLS_EVT_MOUSE;
				e.Mouse.EventType = KLS_EVT_MMOUSE_RELEASED;
				e.Mouse.X = GET_X_LPARAM(lParam);
				e.Mouse.Y = GET_Y_LPARAM(lParam);
				self->sendEvent(e);
				return 0;

			case WM_RBUTTONUP:
				//if (ImGuiWantsMouse()) return 0;
				KLS_EventHandler::m_RButton = false;
				e.EventType = KLS_EVT_MOUSE;
				e.Mouse.EventType = KLS_EVT_RMOUSE_RELEASED;
				e.Mouse.X = GET_X_LPARAM(lParam);
				e.Mouse.Y = GET_Y_LPARAM(lParam);
				self->sendEvent(e);
				return 0;

			case WM_MOUSEWHEEL:
				//if (ImGuiWantsMouse()) return 0;
				e.EventType = KLS_EVT_MOUSE;
				e.Mouse.EventType = KLS_EVT_MOUSE_WHEEL;
				e.Mouse.Wheel = GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
				e.Mouse.X = GET_X_LPARAM(lParam);
				e.Mouse.Y = GET_Y_LPARAM(lParam);
				e.Mouse.Shift = (wParam & MK_SHIFT) != 0;
				e.Mouse.Control = (wParam & MK_CONTROL) != 0;
				self->sendEvent(e);
				return 0;

			case WM_CHAR:
			{
				const uint32_t ch = static_cast<uint32_t>(wParam);

				// Ignore control characters (Backspace=8, Tab=9, Enter=13, Esc=27, etc.)
				if (ch >= 0x20 && ch != 0x7F)
				{
					e.EventType = KLS_EVENT_TYPE::KLS_EVT_TEXT;
					e.Text.Character = ch;
					e.Text.IsUTF16 = true;
					self->sendEvent(e);
				}
				return 0;
			}

			case WM_UNICHAR:
			{
				// Check whether the window supports WM_UNICHAR.
				if (wParam == UNICODE_NOCHAR)
					return TRUE;

				e.EventType = KLS_EVENT_TYPE::KLS_EVT_TEXT;
				e.Text.Character = static_cast<uint32_t>(wParam);
				e.Text.IsUTF16 = false;

				self->sendEvent(e);
				return 0;
			}
			}
			return DefWindowProc(hwnd, msg, wParam, lParam);
		}

	} // end core
} // end KLS
