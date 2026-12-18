#include <KLS_Core/_Include/KLS_Project.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <locale>
#include <string_view>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace KLS::core
{
	namespace
	{
		constexpr std::uintmax_t k_MaxProjectFileSize = 1024ull * 1024ull;

		bool isValidUtf8(std::string_view text)
		{
			const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
			std::size_t index = 0;
			while (index < text.size())
			{
				const unsigned char lead = bytes[index++];
				if (lead <= 0x7f) continue;
				std::uint32_t codePoint = 0;
				std::size_t continuationCount = 0;
				if (lead >= 0xc2 && lead <= 0xdf) { codePoint = lead & 0x1f; continuationCount = 1; }
				else if (lead >= 0xe0 && lead <= 0xef) { codePoint = lead & 0x0f; continuationCount = 2; }
				else if (lead >= 0xf0 && lead <= 0xf4) { codePoint = lead & 0x07; continuationCount = 3; }
				else return false;
				if (continuationCount > text.size() - index) return false;
				for (std::size_t continuation = 0; continuation < continuationCount; ++continuation)
				{
					const unsigned char byte = bytes[index++];
					if ((byte & 0xc0) != 0x80) return false;
					codePoint = (codePoint << 6) | (byte & 0x3f);
				}
				if ((continuationCount == 1 && codePoint < 0x80) ||
					(continuationCount == 2 && codePoint < 0x800) ||
					(continuationCount == 3 && codePoint < 0x10000) ||
					(codePoint >= 0xd800 && codePoint <= 0xdfff) || codePoint > 0x10ffff) return false;
			}
			return true;
		}

		std::string pathToUtf8(const std::filesystem::path& path)
		{
			const auto encoded = path.generic_u8string();
			return { reinterpret_cast<const char*>(encoded.data()), encoded.size() };
		}

		bool pathFromUtf8(const std::string& encoded, std::filesystem::path& path)
		{
#ifdef _WIN32
			if (encoded.empty()) { return false; }
			const int wideLength = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, encoded.data(),
				static_cast<int>(encoded.size()), nullptr, 0);
			if (wideLength <= 0) { return false; }
			std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
			if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, encoded.data(), static_cast<int>(encoded.size()),
				wide.data(), wideLength) != wideLength) { return false; }
			path = std::filesystem::path(std::move(wide));
#else
			path = std::filesystem::path(encoded);
#endif
			return true;
		}

		bool replaceFile(const std::filesystem::path& temporary, const std::filesystem::path& destination,
			std::string& error)
		{
#ifdef _WIN32
			if (!MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			{
				error = "Could not replace project file (Windows error " + std::to_string(GetLastError()) + ")";
				return false;
			}
#else
			std::error_code ec;
			std::filesystem::rename(temporary, destination, ec);
			if (ec) { error = "Could not replace project file: " + ec.message(); return false; }
#endif
			return true;
		}
	}

	std::filesystem::path KLS_Project::resolveAssetDirectory(const std::filesystem::path& projectFile) const
	{
		if (m_AssetDirectory.is_absolute()) { return m_AssetDirectory.lexically_normal(); }
		return (projectFile.parent_path() / m_AssetDirectory).lexically_normal();
	}

	bool KLS_Project::save(const std::filesystem::path& projectFile, std::string& error) const
	{
		error.clear();
		if (projectFile.empty()) { error = "Project file path is empty"; return false; }
		if (m_Name.empty()) { error = "Project name is empty"; return false; }
		if (!isValidUtf8(m_Name)) { error = "Project name is not valid UTF-8"; return false; }
		if (m_AssetDirectory.empty()) { error = "Project asset directory is empty"; return false; }
		if (m_AssetDirectory.is_absolute()) { error = "Project asset directory must be relative to the project file"; return false; }
		const std::string assetDirectoryUtf8 = pathToUtf8(m_AssetDirectory);
		if (!isValidUtf8(assetDirectoryUtf8)) { error = "Project asset directory is not valid UTF-8"; return false; }

		std::error_code ec;
		const auto parent = projectFile.parent_path();
		if (!parent.empty())
		{
			std::filesystem::create_directories(parent, ec);
			if (ec) { error = "Could not create project directory: " + ec.message(); return false; }
		}

		auto temporary = projectFile;
		temporary += ".tmp";
		{
			std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
			if (!output) { error = "Could not open temporary project file for writing"; return false; }
			output.imbue(std::locale::classic());
			output << "KLS_PROJECT " << k_CurrentVersion << '\n'
				<< "name " << std::quoted(m_Name) << '\n'
				<< "asset_directory " << std::quoted(assetDirectoryUtf8) << '\n';
			output.flush();
			const auto outputPosition = output.tellp();
			if (!output.good() || outputPosition == std::streampos(-1) ||
				static_cast<std::streamoff>(outputPosition) > static_cast<std::streamoff>(k_MaxProjectFileSize))
			{
				error = "Could not write complete project file or configuration exceeds the 1 MiB limit";
				output.close();
				std::filesystem::remove(temporary, ec);
				return false;
			}
		}
		if (!replaceFile(temporary, projectFile, error))
		{
			std::filesystem::remove(temporary, ec);
			return false;
		}
		return true;
	}

	bool KLS_Project::load(const std::filesystem::path& projectFile, KLS_Project& project, std::string& error)
	{
		error.clear();
		std::error_code sizeError;
		const auto fileSize = std::filesystem::file_size(projectFile, sizeError);
		if (sizeError || fileSize > k_MaxProjectFileSize)
		{
			error = "Project file is missing or exceeds the 1 MiB limit";
			return false;
		}
		std::ifstream input(projectFile, std::ios::binary);
		if (!input) { error = "Could not open project file"; return false; }
		input.imbue(std::locale::classic());

		std::string signature;
		unsigned int version = 0;
		KLS_Project loaded;
		std::string key;
		std::string value;
		if (!(input >> signature >> version) || signature != "KLS_PROJECT" || version != k_CurrentVersion)
		{
			error = "Invalid or unsupported project file header";
			return false;
		}
		if (!(input >> key >> std::quoted(loaded.m_Name)) || key != "name" ||
			!(input >> key >> std::quoted(value)) || key != "asset_directory")
		{
			error = "Project file is missing a valid name or asset_directory";
			return false;
		}
		input >> std::ws;
		if (!input.eof()) { error = "Project file contains unexpected trailing data"; return false; }
		if (loaded.m_Name.empty() || value.empty()) { error = "Project name or asset directory is empty"; return false; }
		if (!isValidUtf8(loaded.m_Name) || !isValidUtf8(value))
		{
			error = "Project name or asset directory is not valid UTF-8";
			return false;
		}

		if (!pathFromUtf8(value, loaded.m_AssetDirectory))
		{
			error = "Project asset directory is not valid UTF-8";
			return false;
		}
		if (loaded.m_AssetDirectory.is_absolute())
		{
			error = "Project asset directory must be relative to the project file";
			return false;
		}
		project = std::move(loaded);
		return true;
	}
}
