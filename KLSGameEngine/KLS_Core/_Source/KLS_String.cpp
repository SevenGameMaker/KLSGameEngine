// include the needed header files
#include <KLS_Core/_Include/KLS_String.h>
#include <KLS_Core/_Include/KLS_KeyCodes.h>

#define NOMINMAX
#include <windows.h>

namespace KLS
{
	namespace core
	{
		std::string convertToMultiByte(std::wstring text)
		{
			// Get the path as a wide string
			std::wstring widePath = text;

			// Calculate the required size for the multibyte string
			int requiredSize = WideCharToMultiByte(CP_UTF8, 0, widePath.c_str(), -1, nullptr, 0, nullptr, nullptr);

			// Resize the string to accommodate the converted data
			std::string t(requiredSize, 0);

			// Perform the actual conversion from wide to multi-byte
			WideCharToMultiByte(CP_UTF8, 0, widePath.c_str(), -1, &t[0], requiredSize, nullptr, nullptr);

			// Update m_ImportFilename with the converted string
			return t;
		}

		std::wstring convertToWideString(std::string text)
		{
			// Get the path as a multi-byte string
			std::string multiBytePath = text;
			// Calculate the required size for the wide string
			int requiredSize = MultiByteToWideChar(CP_UTF8, 0, multiBytePath.c_str(), -1, nullptr, 0);
			// Resize the wide string to accommodate the converted data
			std::wstring widePath(requiredSize, 0);
			// Perform the actual conversion from multi-byte to wide
			MultiByteToWideChar(CP_UTF8, 0, multiBytePath.c_str(), -1, &widePath[0], requiredSize);
			// Update m_ImportFilename with the converted wide string
			return widePath;
		}

		void padToLength(std::string& text, int length, char pad)
		{
			if (length > text.length())
				text.append(length - text.length(), pad);
		}

		std::string keyCodetoString(int key, int scancode)
		{
			switch (key)
			{
			case KEY_UNKNOWN: return "KEY_UNKNOWN"; break;
			case KEY_SPACE: return "KEY_SPACE"; break;
			case KEY_APOSTROPHE: return "KEY_APOSTROPHE"; break;
			case KEY_COMMA: return "KEY_COMMA"; break;
			case KEY_MINUS: return "KEY_MINUS"; break;
			case KEY_PERIOD: return "KEY_PERIOD"; break;
			case KEY_SLASH: return "KEY_SLASH"; break;
			case KEY_0: return "KEY_0"; break;
			case KEY_1: return "KEY_1"; break;
			case KEY_2: return "KEY_2"; break;
			case KEY_3: return "KEY_3"; break;
			case KEY_4: return "KEY_4"; break;
			case KEY_5: return "KEY_5"; break;
			case KEY_6: return "KEY_6"; break;
			case KEY_7: return "KEY_7"; break;
			case KEY_8: return "KEY_8"; break;
			case KEY_9: return "KEY_9"; break;
			case KEY_SEMICOLON: return "KEY_SEMICOLON"; break;
			case KEY_EQUAL: return "KEY_EQUAL"; break;
			case KEY_A: return "KEY_A"; break;
			case KEY_B: return "KEY_B"; break;
			case KEY_C: return "KEY_C"; break;
			case KEY_D: return "KEY_D"; break;
			case KEY_E: return "KEY_E"; break;
			case KEY_F: return "KEY_F"; break;
			case KEY_G: return "KEY_G"; break;
			case KEY_H: return "KEY_H"; break;
			case KEY_I: return "KEY_I"; break;
			case KEY_J: return "KEY_J"; break;
			case KEY_K: return "KEY_K"; break;
			case KEY_L: return "KEY_L"; break;
			case KEY_M: return "KEY_M"; break;
			case KEY_N: return "KEY_N"; break;
			case KEY_O: return "KEY_O"; break;
			case KEY_P: return "KEY_P"; break;
			case KEY_Q: return "KEY_Q"; break;
			case KEY_R: return "KEY_R"; break;
			case KEY_S: return "KEY_S"; break;
			case KEY_T: return "KEY_T"; break;
			case KEY_U: return "KEY_U"; break;
			case KEY_V: return "KEY_V"; break;
			case KEY_W: return "KEY_W"; break;
			case KEY_X: return "KEY_X"; break;
			case KEY_Y: return "KEY_Y"; break;
			case KEY_Z: return "KEY_Z"; break;
			case KEY_LEFT_BRACKET: return "KEY_LEFT_BRACKET"; break;
			case KEY_BACKSLASH: return "KEY_BACKSLASH"; break;
			case KEY_RIGHT_BRACKET: return "KEY_RIGHT_BRACKET"; break;
			case KEY_GRAVE_ACCENT: return "KEY_GRAVE_ACCENT"; break;
			case KEY_WORLD_1: return "KEY_WORLD_1"; break;
			case KEY_WORLD_2: return "KEY_WORLD_2"; break;
			case KEY_ESCAPE: return "KEY_ESCAPE"; break;
			case KEY_ENTER: return "KEY_ENTER"; break;
			case KEY_TAB: return "KEY_TAB"; break;
			case KEY_BACKSPACE: return "KEY_BACKSPACE "; break;
			case KEY_INSERT: return "KEY_INSERT"; break;
			case KEY_DELETE: return "KEY_DELETE"; break;
			case KEY_RIGHT: return "KEY_RIGHT"; break;
			case KEY_LEFT: return "KEY_LEFT"; break;
			case KEY_DOWN: return "KEY_DOWN"; break;
			case KEY_UP: return "KEY_UP"; break;
			case KEY_PAGE_UP: return "KEY_PAGE_UP"; break;
			case KEY_PAGE_DOWN: return "KEY_PAGE_DOWN"; break;
			case KEY_HOME: return "KEY_HOME"; break;
			case KEY_END: return "KEY_END"; break;
			case KEY_CAPS_LOCK: return "KEY_CAPS_LOCK"; break;
			case KEY_SCROLL_LOCK: return "KEY_SCROLL_LOCK"; break;
			case KEY_NUM_LOCK: return "KEY_NUM_LOCK"; break;
			case KEY_PRINT_SCREEN: return "KEY_PRINT_SCREEN"; break;
			case KEY_PAUSE: return "KEY_PAUSE"; break;
			case KEY_F1: return "KEY_F1"; break;
			case KEY_F2: return "KEY_F2"; break;
			case KEY_F3: return "KEY_F3"; break;
			case KEY_F4: return "KEY_F4"; break;
			case KEY_F5: return "KEY_F5"; break;
			case KEY_F6: return "KEY_F6"; break;
			case KEY_F7: return "KEY_F7"; break;
			case KEY_F8: return "KEY_F8"; break;
			case KEY_F9: return "KEY_F9"; break;
			case KEY_F10: return "KEY_F10"; break;
			case KEY_F11: return "KEY_F11"; break;
			case KEY_F12: return "KEY_F12"; break;
			case KEY_F13: return "KEY_F13"; break;
			case KEY_F14: return "KEY_F14"; break;
			case KEY_F15: return "KEY_F15"; break;
			case KEY_F16: return "KEY_F16"; break;
			case KEY_F17: return "KEY_F17"; break;
			case KEY_F18: return "KEY_F18"; break;
			case KEY_F19: return "KEY_F19"; break;
			case KEY_F20: return "KEY_F20"; break;
			case KEY_F21: return "KEY_F21"; break;
			case KEY_F22: return "KEY_F22"; break;
			case KEY_F23: return "KEY_F23"; break;
			case KEY_F24: return "KEY_F24"; break;
			case KEY_F25: return "KEY_F25"; break;
			case KEY_KP_0: return "KEY_KP_0"; break;
			case KEY_KP_1: return "KEY_KP_1"; break;
			case KEY_KP_2: return "KEY_KP_2"; break;
			case KEY_KP_3: return "KEY_KP_3"; break;
			case KEY_KP_4: return "KEY_KP_4"; break;
			case KEY_KP_5: return "KEY_KP_5"; break;
			case KEY_KP_6: return "KEY_KP_6"; break;
			case KEY_KP_7: return "KEY_KP_7"; break;
			case KEY_KP_8: return "KEY_KP_8"; break;
			case KEY_KP_9: return "KEY_KP_9"; break;
			case KEY_KP_DECIMAL: return "KEY_KP_DECIMAL"; break;
			case KEY_KP_DIVIDE: return "KEY_KP_DIVIDE"; break;
			case KEY_KP_MULTIPLY: return "KEY_KP_MULTIPLY"; break;
			case KEY_KP_SUBTRACT: return "KEY_KP_SUBTRACT"; break;
			case KEY_KP_ADD: return "KEY_KP_ADD"; break;
			case KEY_KP_ENTER: return "KEY_KP_ENTER"; break;
			case KEY_KP_EQUAL: return "KEY_KP_EQUAL"; break;
			case KEY_LEFT_SHIFT: return "KEY_LEFT_SHIFT"; break;
			case KEY_LEFT_CONTROL: return "KEY_LEFT_CONTROL"; break;
			case KEY_LEFT_ALT: return "KEY_LEFT_ALT"; break;
			case KEY_LEFT_SUPER: return "KEY_LEFT_SUPER"; break;
			case KEY_RIGHT_SHIFT: return "KEY_RIGHT_SHIFT"; break;
			case KEY_RIGHT_CONTROL: return "KEY_RIGHT_CONTROL"; break;
			case KEY_RIGHT_ALT: return "KEY_RIGHT_ALT"; break;
			case KEY_RIGHT_SUPER: return "KEY_RIGHT_SUPER"; break;
			case KEY_MENU: return "KEY_MENU"; break;
			}
			return KLS_DEFAULT_STRING;
		}
	}
}