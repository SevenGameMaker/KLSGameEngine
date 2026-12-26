#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_set>

namespace KLS::core
{
    // Storage for node-editor layouts. Call on the application thread.
    class KLS_DiagnosticGraphLayout final
    {
    public:
        bool load(const std::filesystem::path& path);
        bool save(std::string_view editorSettings);
        bool hasNode(std::uintptr_t editorId) const { return m_NodeIds.contains(editorId); }
        const std::string& data() const noexcept { return m_Data; }
        const std::string& error() const noexcept { return m_Error; }
        bool enabled() const noexcept { return !m_Path.empty(); }

    private:
        std::filesystem::path m_Path;
        std::string m_Data, m_Error;
        std::unordered_set<std::uintptr_t> m_NodeIds;
        bool m_CanSave = false;
    };
}
