#include <KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticGraphLayout.h>

#include <crude_json.h>
#include <charconv>
#include <cmath>
#include <fstream>
#include <system_error>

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
        constexpr std::uintmax_t MaxLayoutBytes = 4 * 1024 * 1024;

        bool validNodeSettings(const std::string& key, const crude_json::value& value, std::uintptr_t& id)
        {
            if (!key.starts_with("node:") || !value.is_object()) return false;
            const char* begin = key.data() + 5;
            const char* end = key.data() + key.size();
            const auto parsed = std::from_chars(begin, end, id);
            if (parsed.ec != std::errc{} || parsed.ptr != end || !id) return false;
            const auto& location = value["location"];
            if (!location.is_object()) return false;
            const auto& x = location["x"];
            const auto& y = location["y"];
            if (!x.is_number() || !y.is_number()) return false;
            const double xx = x.get<double>(), yy = y.get<double>();
            return std::isfinite(xx) && std::isfinite(yy) && std::abs(xx) < 1e7 && std::abs(yy) < 1e7;
        }
    }

    bool KLS_DiagnosticGraphLayout::load(const std::filesystem::path& path)
    {
        m_Path = path;
        m_Data.clear();
        m_Error.clear();
        m_NodeIds.clear();
        m_CanSave = false;
        if (path.empty()) return true;
        std::error_code ec;
        const auto size = std::filesystem::file_size(path, ec);
        if (ec == std::errc::no_such_file_or_directory) { m_CanSave = true; return true; }
        if (ec) { m_Error = "Could not inspect graph layout."; return false; }
        if (size > MaxLayoutBytes) { m_Error = "Graph layout exceeds the size limit."; return false; }
        std::ifstream input(path, std::ios::binary);
        std::string data(static_cast<std::size_t>(size), '\0');
        if (!input || !input.read(data.data(), static_cast<std::streamsize>(size)))
        { m_Error = "Could not read graph layout."; return false; }
        auto root = crude_json::value::parse(data);
        if (!root.is_object() || !root["nodes"].is_object())
        { m_Error = "Invalid graph layout. Saving is disabled until the file is moved or removed and the application restarts."; return false; }
        auto& nodes = root["nodes"].get<crude_json::object>();
        for (auto it = nodes.begin(); it != nodes.end();)
        {
            std::uintptr_t id = 0;
            if (!validNodeSettings(it->first, it->second, id)) it = nodes.erase(it);
            else { m_NodeIds.insert(id); ++it; }
        }
        m_Data = root.dump();
        m_CanSave = true;
        return true;
    }

    bool KLS_DiagnosticGraphLayout::save(std::string_view editorSettings)
    {
        if (!m_CanSave || m_Path.empty()) return false;
        if (editorSettings.size() > MaxLayoutBytes) { m_Error = "Graph layout exceeds the size limit."; return false; }
        auto current = crude_json::value::parse(std::string(editorSettings));
        if (!current.is_object() || !current["nodes"].is_object())
        { m_Error = "Invalid graph layout from editor."; return false; }
        // Keep positions for systems temporarily absent from the current schedule.
        const auto previous = crude_json::value::parse(m_Data);
        if (previous.is_object() && previous["nodes"].is_object())
        {
            auto& nodes = current["nodes"].get<crude_json::object>();
            for (const auto& [key, value] : previous["nodes"].get<crude_json::object>())
                nodes.try_emplace(key, value);
        }
        const auto serialized = current.dump();
        if (serialized.size() > MaxLayoutBytes) { m_Error = "Graph layout exceeds the size limit."; return false; }
        auto temporary = m_Path;
        temporary += ".tmp";
        {
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            output.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
            output.close();
            if (!output) { m_Error = "Could not write graph layout."; return false; }
        }
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), m_Path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            m_Error = "Could not replace graph layout (Windows error " + std::to_string(GetLastError()) + ").";
            return false;
        }
#else
        std::error_code ec;
        std::filesystem::rename(temporary, m_Path, ec);
        if (ec)
        {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            m_Error = "Could not replace graph layout: " + ec.message();
            return false;
        }
#endif
        m_Data = serialized;
        m_Error.clear();
        return true;
    }
}
