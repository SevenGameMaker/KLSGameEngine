// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <chrono>
#include <filesystem>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{

		namespace
		{
			constexpr auto KLS_FILE_CHANGE_DEBOUNCE = std::chrono::milliseconds(150);

			std::filesystem::path PathFromUtf8(const std::string& path)
			{
				std::u8string m_Utf8Path;
				m_Utf8Path.reserve(path.size());
				for (const unsigned char m_Character : path) { m_Utf8Path.push_back(static_cast<char8_t>(m_Character)); }
				return std::filesystem::path(m_Utf8Path);
			}

			std::string PathToUtf8(const std::filesystem::path& path)
			{
				const std::u8string m_Utf8Path = path.u8string();
				std::string m_Result;
				m_Result.reserve(m_Utf8Path.size());
				for (const char8_t m_Character : m_Utf8Path) { m_Result.push_back(static_cast<char>(m_Character)); }
				return m_Result;
			}

		}


	} // namespace core
} // namespace KLS