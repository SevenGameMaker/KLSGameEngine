#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_MaterialCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_CPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <charconv>
#include <charconv>
#include <cctype>
#include <cwctype>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <type_traits>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string_view>
#include <vector>

namespace KLS::core
{
    namespace
    {
        std::string trim(std::string value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) return {};
            return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
        }

        std::string lower(std::string value)
        {
            std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return value;
        }

        std::vector<std::string> split(std::string_view text, char delimiter)
        {
            std::vector<std::string> fields;
            std::size_t begin = 0;
            for (;;)
            {
                const auto end = text.find(delimiter, begin);
                fields.push_back(trim(std::string(text.substr(begin, end == std::string_view::npos ? end : end - begin))));
                if (end == std::string_view::npos) return fields;
                begin = end + 1;
            }
        }

        bool parseFloat(std::string_view text, float& result)
        {
            std::string value = trim(std::string(text));
            const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result, std::chars_format::general);
            return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size() && std::isfinite(result);
        }

        template<std::size_t N>
        bool parseFloatArray(const std::string& text, std::array<float, N>& result)
        {
            const auto fields = split(text, ',');
            if (fields.size() != N) return false;
            for (std::size_t i = 0; i < N; ++i) if (!parseFloat(fields[i], result[i])) return false;
            return true;
        }

        bool parseParameter(const std::vector<std::string>& fields, KLS_MaterialParameter& parameter)
        {
            if (fields.size() != 3 || fields[0].empty()) return false;
            parameter.m_Name = fields[0];
            const std::string type = lower(fields[1]);
            if (type == "bool")
            {
                const auto value = lower(fields[2]);
                if (value == "true" || value == "1") parameter.m_Value = true;
                else if (value == "false" || value == "0") parameter.m_Value = false;
                else return false;
            }
            else if (type == "int")
            {
                std::int32_t value{};
                const auto parsed = std::from_chars(fields[2].data(), fields[2].data() + fields[2].size(), value);
                if (parsed.ec != std::errc{} || parsed.ptr != fields[2].data() + fields[2].size()) return false;
                parameter.m_Value = value;
            }
            else if (type == "uint")
            {
                std::uint32_t value{};
                const auto parsed = std::from_chars(fields[2].data(), fields[2].data() + fields[2].size(), value);
                if (parsed.ec != std::errc{} || parsed.ptr != fields[2].data() + fields[2].size()) return false;
                parameter.m_Value = value;
            }
            else if (type == "float")
            {
                float value{};
                if (!parseFloat(fields[2], value)) return false;
                parameter.m_Value = value;
            }
            else if (type == "float2") { std::array<float,2> v{}; if (!parseFloatArray(fields[2],v)) return false; parameter.m_Value=v; }
            else if (type == "float3") { std::array<float,3> v{}; if (!parseFloatArray(fields[2],v)) return false; parameter.m_Value=v; }
            else if (type == "float4") { std::array<float,4> v{}; if (!parseFloatArray(fields[2],v)) return false; parameter.m_Value=v; }
            else return false;
            return true;
        }

        bool isSafeField(const std::string& value)
        {
            return !value.empty() && value.find_first_of("|\r\n") == std::string::npos &&
                value.front() != ' ' && value.front() != '\t' && value.back() != ' ' && value.back() != '\t';
        }

        const char* parameterType(const KLS_MaterialParameterValue& value)
        {
            return std::visit([](const auto& typedValue) -> const char*
            {
                using T = std::decay_t<decltype(typedValue)>;
                if constexpr (std::is_same_v<T, bool>) return "bool";
                else if constexpr (std::is_same_v<T, std::int32_t>) return "int";
                else if constexpr (std::is_same_v<T, std::uint32_t>) return "uint";
                else if constexpr (std::is_same_v<T, float>) return "float";
                else if constexpr (std::is_same_v<T, std::array<float, 2>>) return "float2";
                else if constexpr (std::is_same_v<T, std::array<float, 3>>) return "float3";
                else return "float4";
            }, value);
        }

        void writeParameterValue(std::ostream& output, const KLS_MaterialParameterValue& value)
        {
            std::visit([&output](const auto& typedValue)
            {
                using T = std::decay_t<decltype(typedValue)>;
                if constexpr (std::is_same_v<T, bool>) output << (typedValue ? "true" : "false");
                else if constexpr (std::is_same_v<T, std::array<float, 2>> ||
                    std::is_same_v<T, std::array<float, 3>> || std::is_same_v<T, std::array<float, 4>>)
                {
                    for (std::size_t index = 0; index < typedValue.size(); ++index)
                    {
                        if (index != 0) output << ',';
                        output << typedValue[index];
                    }
                }
                else output << typedValue;
            }, value);
        }

    }

    KLS_ASSET_TYPE KLS_AssetLoader_MaterialCPU::getAssetType() const noexcept { return KLS_ASSET_TYPE::KLSAT_MATERIAL; }

    bool KLS_AssetLoader_MaterialCPU::supports(const std::filesystem::path& path) const
    {
        auto extension = path.extension().wstring();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
        return extension == L".kmat";
    }

    std::unique_ptr<KLS_Asset> KLS_AssetLoader_MaterialCPU::createAsset(const KLS_UUID& uuid) const
    {
        return std::make_unique<KLS_Material_CPU>(uuid);
    }

    std::unique_ptr<KLS_Asset> KLS_AssetLoader_MaterialCPU::createDefaultAsset() const
    {
        auto material = std::make_unique<KLS_Material_CPU>(KLS_UUID());
        if (!material->createDefaultData()) return nullptr;
        material->setName("Default Material");
        return material;
    }

    bool KLS_AssetLoader_MaterialCPU::load(const std::filesystem::path& path, KLS_Asset& asset) const
    {
        auto* material = dynamic_cast<KLS_Material_CPU*>(&asset);
        if (material == nullptr) { KLS_ERROR("Material loader received a non-CPU-material asset"); return false; }
        std::error_code ec;
        const auto size = std::filesystem::file_size(path, ec);
        if (ec || size > 4u * 1024u * 1024u) { KLS_WARN("Unable to read material asset '{}'", path.string()); return false; }
        std::ifstream file(path, std::ios::binary);
        if (!file) { KLS_WARN("Unable to open material asset '{}'", path.string()); return false; }
        std::string document((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (file.bad()) { KLS_WARN("Failed while reading material asset '{}'", path.string()); return false; }

        KLS_MaterialCPUInfo info;
        bool hasVersion = false;
        bool hasShader = false;
        std::istringstream lines(document);
        std::string line;
        std::size_t lineNumber = 0;
        while (std::getline(lines, line))
        {
            ++lineNumber;
            line = trim(std::move(line));
            if (line.empty() || line[0] == '#' || line.rfind("//", 0) == 0) continue;
            const auto equals = line.find('=');
            if (equals == std::string::npos) { KLS_WARN("Invalid material '{}' at line {}", path.string(), lineNumber); return false; }
            const auto key = lower(trim(line.substr(0, equals)));
            const auto value = trim(line.substr(equals + 1));
            if (key == "version")
            {
                std::uint32_t version{};
                const auto parsed = std::from_chars(value.data(), value.data() + value.size(), version);
                if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) return false;
                if (hasVersion) { KLS_WARN("Duplicate version in material '{}'", path.string()); return false; }
                info.m_FormatVersion = version; hasVersion = true;
            }
            else if (key == "shader")
            {
                if (hasShader || !KLS_AssetId::parse(value, info.m_ShaderProgram)) { KLS_WARN("Invalid or duplicate shader asset ID in material '{}'", path.string()); return false; }
                hasShader = true;
            }
            else if (key == "parameter")
            {
                KLS_MaterialParameter parameter;
                if (!parseParameter(split(value, '|'), parameter)) { KLS_WARN("Invalid material parameter in '{}' at line {}", path.string(), lineNumber); return false; }
                info.m_Parameters.push_back(std::move(parameter));
            }
            else if (key == "texture")
            {
                const auto fields = split(value, '|');
                KLS_MaterialTexture texture;
                if (fields.size() == 2)
                {
                    // Version 1 shorthand maps to set 0, binding 0.
                    if (fields[0].empty() || !KLS_AssetId::parse(fields[1], texture.m_TextureAsset))
                    { KLS_WARN("Invalid material texture reference in '{}' at line {}", path.string(), lineNumber); return false; }
                    texture.m_Slot = fields[0];
                }
                else if (fields.size() == 4)
                {
                    const auto setResult = std::from_chars(fields[1].data(), fields[1].data() + fields[1].size(), texture.m_Set);
                    const auto bindingResult = std::from_chars(fields[2].data(), fields[2].data() + fields[2].size(), texture.m_Binding);
                    if (fields[0].empty() || setResult.ec != std::errc{} || setResult.ptr != fields[1].data() + fields[1].size() ||
                        bindingResult.ec != std::errc{} || bindingResult.ptr != fields[2].data() + fields[2].size() ||
                        !KLS_AssetId::parse(fields[3], texture.m_TextureAsset))
                    { KLS_WARN("Invalid material texture binding in '{}' at line {}", path.string(), lineNumber); return false; }
                    texture.m_Slot = fields[0];
                }
                else { KLS_WARN("Invalid material texture reference in '{}' at line {}", path.string(), lineNumber); return false; }
                info.m_Textures.push_back(std::move(texture));
            }
            else { KLS_WARN("Unknown material key '{}' in '{}'", key, path.string()); return false; }
        }
        if (!hasVersion || (info.m_FormatVersion != 1 && info.m_FormatVersion != 2) || !hasShader || !info.m_ShaderProgram.isValid())
        { KLS_WARN("Material '{}' is missing its version or persistent shader reference", path.string()); return false; }
        if (!material->createData(std::move(info))) { KLS_WARN("Invalid material data in '{}'", path.string()); return false; }
        return true;
    }

    bool KLS_AssetLoader_MaterialCPU::save(const std::filesystem::path& path, const KLS_Material_CPU& material, std::string& error) const
    {
        error.clear();
        if (path.empty() || !supports(path)) { error = "Material save requires a non-empty .kmat path"; return false; }
        const auto snapshot = material.getSnapshot();
        if (!snapshot || !snapshot->m_ShaderProgram.isValid()) { error = "Material has no valid authored snapshot or shader reference"; return false; }
        KLS_Material_CPU validated(KLS_UUID(1));
        if (!validated.createData(*snapshot)) { error = "Material snapshot failed validation"; return false; }

        std::ostringstream document;
        document.imbue(std::locale::classic());
        document << std::setprecision(std::numeric_limits<float>::max_digits10);
        document << "version=2\nshader=" << snapshot->m_ShaderProgram.toString() << '\n';
        for (const auto& parameter : snapshot->m_Parameters)
        {
            if (!isSafeField(parameter.m_Name)) { error = "Material parameter name cannot be represented in .kmat"; return false; }
            document << "parameter=" << parameter.m_Name << '|' << parameterType(parameter.m_Value) << '|';
            writeParameterValue(document, parameter.m_Value);
            document << '\n';
        }
        for (const auto& texture : snapshot->m_Textures)
        {
            if (!isSafeField(texture.m_Slot) || !texture.m_TextureAsset.isValid())
            { error = "Material texture slot or persistent texture reference is invalid"; return false; }
            document << "texture=" << texture.m_Slot << '|' << texture.m_Set << '|' << texture.m_Binding << '|'
                << texture.m_TextureAsset.toString() << '\n';
        }

        std::error_code ec;
        const auto parent = path.parent_path();
        if (!parent.empty() && !std::filesystem::exists(parent, ec))
        { error = "Material destination directory does not exist"; return false; }
        if (ec) { error = "Unable to inspect material destination directory: " + ec.message(); return false; }
        const std::string suffix = ".kls-tmp-" + std::to_string(KLS_UUID().m_UUID);
        std::filesystem::path temporaryPath = path;
        temporaryPath += suffix;
        std::filesystem::path backupPath = path;
        backupPath += ".kls-backup-" + std::to_string(KLS_UUID().m_UUID);
        const std::string contents = document.str();
        constexpr std::size_t maximumMaterialBytes = 4u * 1024u * 1024u;
        if (contents.size() > maximumMaterialBytes) { error = "Serialized material exceeds the 4 MiB loader limit"; return false; }
        {
            std::ofstream file(temporaryPath, std::ios::binary | std::ios::trunc);
            if (!file) { error = "Unable to open temporary material file for writing"; return false; }
            file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
            file.flush();
            if (!file) { file.close(); std::filesystem::remove(temporaryPath, ec); error = "Failed while writing temporary material file"; return false; }
        }

        const bool destinationExists = std::filesystem::exists(path, ec);
        if (ec)
        {
            const std::string inspectionError = ec.message();
            std::error_code cleanupError;
            std::filesystem::remove(temporaryPath, cleanupError);
            error = "Unable to inspect material destination: " + inspectionError;
            return false;
        }
        if (destinationExists)
        {
            std::filesystem::rename(path, backupPath, ec);
            if (ec)
            {
                const std::string stageError = ec.message();
                std::error_code cleanupError;
                std::filesystem::remove(temporaryPath, cleanupError);
                error = "Unable to stage existing material before replacement: " + stageError;
                return false;
            }
        }
        std::filesystem::rename(temporaryPath, path, ec);
        if (ec)
        {
            const std::string replaceError = ec.message();
            std::error_code cleanupError;
            std::filesystem::remove(temporaryPath, cleanupError);
            if (destinationExists)
            {
                std::error_code restoreError;
                std::filesystem::rename(backupPath, path, restoreError);
                if (restoreError) error = "Material replacement failed and the prior file could not be restored: " + restoreError.message();
                else error = "Unable to replace material file: " + replaceError;
            }
            else error = "Unable to publish material file: " + replaceError;
            return false;
        }
        if (destinationExists)
        {
            std::filesystem::remove(backupPath, ec);
            if (ec) { error = "Material saved, but the prior-file backup could not be removed: " + ec.message(); return false; }
        }
        return true;
    }
}
