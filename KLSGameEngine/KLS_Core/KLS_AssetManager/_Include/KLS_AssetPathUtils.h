#pragma once

#include <filesystem>
#include <string>

namespace KLS
{
	namespace core
	{
		// Lower-cases ASCII only, so the result does not depend on the process locale.
		inline std::wstring LowerExtension(const std::filesystem::path& path)
		{
			std::wstring m_Extension = path.extension().wstring();
			for (wchar_t& m_Character : m_Extension)
			{
				if (m_Character >= L'A' && m_Character <= L'Z') { m_Character = static_cast<wchar_t>(m_Character - L'A' + L'a'); }
			}
			return m_Extension;
		}
	}
}
