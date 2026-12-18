#pragma once

#include <cstdint>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		enum KLS_KEYCODE
		{
			KEY_UNKNOWN = -1,           ///< Unknown key
			KEY_SPACE = 32,             ///< Spacebar
			KEY_APOSTROPHE = 39,        ///< '
			KEY_COMMA = 44,             ///< ,
			KEY_MINUS = 45,             ///< -
			KEY_PERIOD = 46,            ///< .
			KEY_SLASH = 47,             ///< /
			KEY_0 = 48,                 ///< 0
			KEY_1 = 49,                 ///< 1
			KEY_2 = 50,                 ///< 2
			KEY_3 = 51,                 ///< 3
			KEY_4 = 52,                 ///< 4
			KEY_5 = 53,                 ///< 5
			KEY_6 = 54,                 ///< 6
			KEY_7 = 55,                 ///< 7
			KEY_8 = 56,                 ///< 8
			KEY_9 = 57,                 ///< 9
			KEY_SEMICOLON = 58,         ///< ;
			KEY_EQUAL = 61,             ///< =
			KEY_A = 65,                 ///< A
			KEY_B = 66,                 ///< B
			KEY_C = 67,                 ///< C
			KEY_D = 68,                 ///< D
			KEY_E = 69,                 ///< E
			KEY_F = 70,                 ///< F
			KEY_G = 71,                 ///< G
			KEY_H = 72,                 ///< H
			KEY_I = 73,                 ///< I
			KEY_J = 74,                 ///< J
			KEY_K = 75,                 ///< K
			KEY_L = 76,                 ///< L
			KEY_M = 77,                 ///< M
			KEY_N = 78,                 ///< N
			KEY_O = 79,                 ///< O
			KEY_P = 80,                 ///< P
			KEY_Q = 81,                 ///< Q
			KEY_R = 82,                 ///< R
			KEY_S = 83,                 ///< S
			KEY_T = 84,                 ///< T
			KEY_U = 85,                 ///< U
			KEY_V = 86,                 ///< V
			KEY_W = 87,                 ///< W
			KEY_X = 88,                 ///< X
			KEY_Y = 89,                 ///< Y
			KEY_Z = 90,                 ///< Z
			KEY_LEFT_BRACKET = 91,      ///< [
			KEY_BACKSLASH = 92,         ///< '\'
			KEY_RIGHT_BRACKET = 93,     ///< ]
			KEY_GRAVE_ACCENT = 96,      ///< `
			KEY_WORLD_1 = 161,          ///< non-US #1
			KEY_WORLD_2 = 162,          ///< non-US #2

			// Function and control keys
			KEY_ESCAPE = 256,           ///< Escape
			KEY_ENTER = 257,            ///< Enter
			KEY_TAB = 258,              ///< Tab
			KEY_BACKSPACE = 259,        ///< Backspace
			KEY_INSERT = 260,           ///< Insert
			KEY_DELETE = 261,           ///< Delete
			KEY_RIGHT = 262,            ///< Right arrow
			KEY_LEFT = 263,             ///< Left arrow
			KEY_DOWN = 264,             ///< Down arrow
			KEY_UP = 265,               ///< Up arrow
			KEY_PAGE_UP = 266,          ///< Page up
			KEY_PAGE_DOWN = 267,        ///< Page down
			KEY_HOME = 268,             ///< Home
			KEY_END = 269,              ///< End
			KEY_CAPS_LOCK = 280,        ///< Caps lock
			KEY_SCROLL_LOCK = 281,      ///< Scroll lock
			KEY_NUM_LOCK = 282,         ///< Num lock
			KEY_PRINT_SCREEN = 283,     ///< Print screen
			KEY_PAUSE = 284,            ///< Pause

			// Function keys
			KEY_F1 = 290,               ///< F1
			KEY_F2 = 291,               ///< F2
			KEY_F3 = 292,               ///< F3
			KEY_F4 = 293,               ///< F4
			KEY_F5 = 294,               ///< F5
			KEY_F6 = 295,               ///< F6
			KEY_F7 = 296,               ///< F7
			KEY_F8 = 297,               ///< F8
			KEY_F9 = 298,               ///< F9
			KEY_F10 = 299,              ///< F10
			KEY_F11 = 300,              ///< F11
			KEY_F12 = 301,              ///< F12
			KEY_F13 = 302,              ///< F13
			KEY_F14 = 303,              ///< F14
			KEY_F15 = 304,              ///< F15
			KEY_F16 = 305,              ///< F16
			KEY_F17 = 306,              ///< F17
			KEY_F18 = 307,              ///< F18
			KEY_F19 = 308,              ///< F19
			KEY_F20 = 309,              ///< F20
			KEY_F21 = 310,              ///< F21
			KEY_F22 = 311,              ///< F22
			KEY_F23 = 312,              ///< F23
			KEY_F24 = 313,              ///< F24
			KEY_F25 = 314,              ///< F25

			// Keypad
			KEY_KP_0 = 320,             ///< Keypad 0
			KEY_KP_1 = 321,             ///< Keypad 1
			KEY_KP_2 = 322,             ///< Keypad 2
			KEY_KP_3 = 323,             ///< Keypad 3
			KEY_KP_4 = 324,             ///< Keypad 4
			KEY_KP_5 = 325,             ///< Keypad 5
			KEY_KP_6 = 326,             ///< Keypad 6
			KEY_KP_7 = 327,             ///< Keypad 7
			KEY_KP_8 = 328,             ///< Keypad 8
			KEY_KP_9 = 329,             ///< Keypad 9
			KEY_KP_DECIMAL = 330,       ///< Keypad .
			KEY_KP_DIVIDE = 331,        ///< Keypad /
			KEY_KP_MULTIPLY = 332,      ///< Keypad *
			KEY_KP_SUBTRACT = 333,      ///< Keypad -
			KEY_KP_ADD = 334,           ///< Keypad +
			KEY_KP_ENTER = 335,         ///< Keypad Enter
			KEY_KP_EQUAL = 336,         ///< Keypad =

			// Modifier keys
			KEY_LEFT_SHIFT = 340,       ///< Left Shift
			KEY_LEFT_CONTROL = 341,     ///< Left Control
			KEY_LEFT_ALT = 342,         ///< Left Alt
			KEY_LEFT_SUPER = 343,       ///< Left Super (Windows/Command)
			KEY_RIGHT_SHIFT = 344,      ///< Right Shift
			KEY_RIGHT_CONTROL = 345,    ///< Right Control
			KEY_RIGHT_ALT = 346,        ///< Right Alt
			KEY_RIGHT_SUPER = 347,      ///< Right Super (Windows/Command)
			KEY_MENU = 348,             ///< Menu

			/**
			 * @brief Total number of keycodes.
			 */
			KEY_COUNT = 349
		};


	} // end core
} // end KLS
