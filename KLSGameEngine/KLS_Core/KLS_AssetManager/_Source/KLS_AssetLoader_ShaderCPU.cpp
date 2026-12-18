#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_ShaderCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_CPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <charconv>
#include <cctype>
#include <iterator>
#include <cwctype>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace KLS::core
{
    namespace
    {
        std::string trim(std::string value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) { return {}; }
            const auto last = value.find_last_not_of(" \t\r\n");
            return value.substr(first, last - first + 1);
        }

        std::string lower(std::string value)
        {
            std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return value;
        }

        std::filesystem::path pathFromUtf8(const std::string& value)
        {
            std::u8string encoded;
            encoded.reserve(value.size());
            for (unsigned char byte : value) { encoded.push_back(static_cast<char8_t>(byte)); }
            return std::filesystem::path(encoded);
        }
        bool readText(const std::filesystem::path& path, std::string& text)
        {
            std::error_code ec;
            const auto size = std::filesystem::file_size(path, ec);
            if (ec || size > 8u * 1024u * 1024u) { return false; }
            std::ifstream file(path, std::ios::binary);
            if (!file) { return false; }
            text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            return !file.bad() && text.size() == size;
        }

        bool resolvePath(const std::filesystem::path& base, const std::string& text, std::filesystem::path& result)
        {
            std::error_code ec;
            auto candidate = std::filesystem::absolute(base / pathFromUtf8(text), ec);
            if (ec) { return false; }
            result = candidate.lexically_normal();
            return true;
        }

        bool findInclude(const std::filesystem::path& includingFile, const std::string& name,
            const std::vector<std::filesystem::path>& includeDirectories, std::filesystem::path& found)
        {
            std::vector<std::filesystem::path> candidates{ includingFile.parent_path() / pathFromUtf8(name) };
            for (const auto& directory : includeDirectories) { candidates.push_back(directory / pathFromUtf8(name)); }
            std::error_code ec;
            for (const auto& candidate : candidates)
            {
                if (std::filesystem::is_regular_file(candidate, ec) && !ec)
                {
                    auto absolute = std::filesystem::absolute(candidate, ec);
                    if (!ec) { found = absolute.lexically_normal(); return true; }
                }
                ec.clear();
            }
            return false;
        }

        bool collectIncludes(const std::filesystem::path& source, const std::string& sourceText,
            const std::vector<std::filesystem::path>& includeDirectories, std::unordered_set<std::wstring>& visited,
            std::vector<KLS_ShaderSourceSnapshot>& snapshots, std::vector<std::filesystem::path>& dependencies, unsigned depth)
        {
            if (depth > 32) { return false; }
            std::istringstream lines(sourceText);
            std::string line;
            while (std::getline(lines, line))
            {
                auto pos = line.find("#include");
                if (pos == std::string::npos) { continue; }
                pos += 8;
                while (pos < line.size() && std::isspace(static_cast<unsigned char>(line[pos]))) { ++pos; }
                if (pos >= line.size() || (line[pos] != '"' && line[pos] != '<')) { continue; }
                const char close = line[pos] == '"' ? '"' : '>';
                const auto end = line.find(close, pos + 1);
                if (end == std::string::npos) { return false; }
                std::filesystem::path includePath;
                if (!findInclude(source, line.substr(pos + 1, end - pos - 1), includeDirectories, includePath)) { return false; }
                if (!visited.insert(includePath.native()).second) { continue; }
                std::string includeText;
                if (!readText(includePath, includeText)) { return false; }
                dependencies.push_back(includePath);
                snapshots.push_back({ includePath, includeText });
                if (!collectIncludes(includePath, includeText, includeDirectories, visited, snapshots, dependencies, depth + 1)) { return false; }
            }
            return true;
        }

        bool parseStage(std::string value, const std::filesystem::path& manifestDirectory, KLS_ShaderCPUInfo& info)
        {
            std::string fields[3];
            for (int i = 0; i < 2; ++i)
            {
                const auto separator = value.find('|');
                if (separator == std::string::npos) { return false; }
                fields[i] = trim(value.substr(0, separator));
                value.erase(0, separator + 1);
            }
            fields[2] = trim(value);
            KLS_ShaderStageSource stage;
            const std::string name = lower(fields[0]);
            if (name == "vertex") stage.m_Stage = KLS_SHADER_STAGE::KLS_VERTEX;
            else if (name == "hull") stage.m_Stage = KLS_SHADER_STAGE::KLS_HULL;
            else if (name == "domain") stage.m_Stage = KLS_SHADER_STAGE::KLS_DOMAIN;
            else if (name == "geometry") stage.m_Stage = KLS_SHADER_STAGE::KLS_GEOMETRY;
            else if (name == "fragment" || name == "pixel") stage.m_Stage = KLS_SHADER_STAGE::KLS_FRAGMENT;
            else if (name == "compute") stage.m_Stage = KLS_SHADER_STAGE::KLS_COMPUTE;
            else return false;
            if (fields[1].empty() || fields[2].empty() || !resolvePath(manifestDirectory, fields[1], stage.m_Path)) { return false; }
            stage.m_EntryPoint = fields[2];
            if (!readText(stage.m_Path, stage.m_Text)) { return false; }
            info.m_ReloadDependencies.push_back(stage.m_Path);
            std::unordered_set<std::wstring> visited;
            if (!collectIncludes(stage.m_Path, stage.m_Text, info.m_IncludeDirectories, visited, info.m_Includes, info.m_ReloadDependencies, 0)) { return false; }
            info.m_Stages.push_back(std::move(stage));
            return true;
        }
    }

    KLS_ASSET_TYPE KLS_AssetLoader_ShaderCPU::getAssetType() const noexcept { return KLS_ASSET_TYPE::KLSAT_SHADER; }

    bool KLS_AssetLoader_ShaderCPU::supports(const std::filesystem::path& path) const
    {
        std::wstring extension = path.extension().wstring();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
        return extension == L".kshader";
    }

    std::unique_ptr<KLS_Asset> KLS_AssetLoader_ShaderCPU::createAsset(const KLS_UUID& uuid) const
    {
        return std::make_unique<KLS_Shader_CPU>(uuid);
    }

    std::unique_ptr<KLS_Asset> KLS_AssetLoader_ShaderCPU::createDefaultAsset() const
    {
        auto shader = std::make_unique<KLS_Shader_CPU>(KLS_UUID());
        if (!shader->createDefaultData()) { return nullptr; }
        shader->setName("Default Shader");
        return shader;
    }
    bool KLS_AssetLoader_ShaderCPU::load(const std::filesystem::path& path, KLS_Asset& asset) const
    {
        auto* shader = dynamic_cast<KLS_Shader_CPU*>(&asset);
        if (shader == nullptr) { KLS_ERROR("Shader loader received a non-CPU-shader asset"); return false; }
        std::string manifest;
        if (!readText(path, manifest)) { KLS_WARN("Unable to read shader manifest '{}'", path.string()); return false; }
        KLS_ShaderCPUInfo info;
        std::error_code ec;
        const auto absolute = std::filesystem::absolute(path, ec);
        if (ec) { return false; }
        const auto directory = absolute.lexically_normal().parent_path();
        info.m_ReloadDependencies.push_back(absolute.lexically_normal());
        bool hasVersion = false, hasLanguage = false;
        std::vector<std::string> pendingStages;
        std::istringstream lines(manifest);
        std::string line;
        std::size_t lineNumber = 0;
        while (std::getline(lines, line))
        {
            ++lineNumber;
            line = trim(line);
            if (line.empty() || line[0] == '#' || line.rfind("//", 0) == 0) { continue; }
            const auto equals = line.find('=');
            if (equals == std::string::npos) { KLS_WARN("Invalid shader manifest '{}' at line {}", path.string(), lineNumber); return false; }
            const std::string key = lower(trim(line.substr(0, equals)));
            const std::string value = trim(line.substr(equals + 1));
            if (key == "version")
            {
                const auto parsed = std::from_chars(value.data(), value.data() + value.size(), info.m_ManifestVersion);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) { return false; }
                hasVersion = true;
            }
            else if (key == "language") { if (lower(value) != "hlsl") { KLS_WARN("Only HLSL shader sources are supported in '{}'", path.string()); return false; } hasLanguage = true; }
            else if (key == "include_dir") { std::filesystem::path includeDir; if (!resolvePath(directory, value, includeDir)) { return false; } info.m_IncludeDirectories.push_back(includeDir); }
            else if (key == "define") { if (value.empty()) { return false; } info.m_Defines.push_back(value); }
            else if (key == "stage") { pendingStages.push_back(value); }
            else { KLS_WARN("Unknown key '{}' in shader manifest '{}'", key, path.string()); return false; }
        }
        if (!hasVersion || !hasLanguage || info.m_ManifestVersion != 1 || pendingStages.empty()) { KLS_WARN("Shader manifest '{}' is missing required fields or stages", path.string()); return false; }
        for (const std::string& stage : pendingStages) { if (!parseStage(stage, directory, info)) { KLS_WARN("Invalid or unreadable shader stage in '{}'", path.string()); return false; } }
        std::sort(info.m_ReloadDependencies.begin(), info.m_ReloadDependencies.end());
        info.m_ReloadDependencies.erase(std::unique(info.m_ReloadDependencies.begin(), info.m_ReloadDependencies.end()), info.m_ReloadDependencies.end());
        if (!shader->createData(std::move(info))) { KLS_WARN("Invalid shader program described by '{}'", path.string()); return false; }
        return true;
    }
}
