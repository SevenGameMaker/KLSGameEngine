#pragma once

#include <filesystem>
#include <string>

namespace KLS::core
{
	// Versioned, human-readable project configuration. Runtime asset state and level data
	// intentionally live elsewhere; source identity remains in per-source .klsmeta files.
	struct KLS_Project final
	{
		static constexpr unsigned int k_CurrentVersion = 1;
		std::string m_Name;
		std::filesystem::path m_AssetDirectory = "Assets";

		std::filesystem::path resolveAssetDirectory(const std::filesystem::path& projectFile) const;
		bool save(const std::filesystem::path& projectFile, std::string& error) const;
		static bool load(const std::filesystem::path& projectFile, KLS_Project& project, std::string& error);
	};
}
