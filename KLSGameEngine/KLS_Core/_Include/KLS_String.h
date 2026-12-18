// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		extern std::string convertToMultiByte(std::wstring text);
		extern std::wstring convertToWideString(std::string text);

		extern void padToLength(std::string& text, int length, char pad);

		extern std::string keyCodetoString(int key, int scancode);

	} // end namespace core
} // end namespace KLS