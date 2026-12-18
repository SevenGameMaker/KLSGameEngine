// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/KLS_Event.h>

#define SPDLOG_USE_STD_FORMAT
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>

/**
 * @file KLS_Logger.h
 * @brief Defines the KLS_Logger class and custom formatters for GLM types to enable logging with spdlog.
 *
 * This header provides a global logger for the KLS engine, as well as fmt::formatter specializations
 * for common GLM vector and matrix types, allowing them to be logged using spdlog's formatting syntax.
 */

 // ===================== GLM Type Formatters for spdlog/fmt =====================

template <>
struct std::formatter<glm::vec3> : std::formatter<std::string> {
    template <typename FormatContext>
    auto format(const glm::vec3& v, FormatContext& ctx) {
        return std::formatter<std::string>::format(
            std::format("vec3({}, {}, {})", v.x, v.y, v.z), ctx);
    }
};

template <>
struct std::formatter<glm::vec2> : std::formatter<std::string> {
    template <typename FormatContext>
    auto format(const glm::vec2& v, FormatContext& ctx) {
        return std::formatter<std::string>::format(
            std::format("vec2({}, {})", v.x, v.y), ctx);
    }
};

template <>
struct std::formatter<glm::vec4> : std::formatter<std::string> {
    template <typename FormatContext>
    auto format(const glm::vec4& v, FormatContext& ctx) {
        return std::formatter<std::string>::format(
            std::format("vec4({}, {}, {}, {})", v.x, v.y, v.z, v.w), ctx);
    }
};

template <>
struct std::formatter<glm::mat3> : std::formatter<std::string> {
    template <typename FormatContext>
    auto format(const glm::mat3& m, FormatContext& ctx) {
        return std::formatter<std::string>::format(
            std::format(
                "mat3([{}, {}, {}], [{}, {}, {}], [{}, {}, {}])",
                m[0][0], m[0][1], m[0][2],
                m[1][0], m[1][1], m[1][2],
                m[2][0], m[2][1], m[2][2]
            ), ctx);
    }
};

template <>
struct std::formatter<glm::mat4> : std::formatter<std::string> {
    template <typename FormatContext>
    auto format(const glm::mat4& m, FormatContext& ctx) {
        return std::formatter<std::string>::format(
            std::format(
                "mat4([{}, {}, {}, {}], [{}, {}, {}, {}], [{}, {}, {}, {}], [{}, {}, {}, {}])",
                m[0][0], m[0][1], m[0][2], m[0][3],
                m[1][0], m[1][1], m[1][2], m[1][3],
                m[2][0], m[2][1], m[2][2], m[2][3],
                m[3][0], m[3][1], m[3][2], m[3][3]
            ), ctx);
    }
};

// easy method to create a shared_ptr
template<typename T>
using Ref = std::shared_ptr<T>;
template<typename T, typename ... Args>
constexpr Ref<T> createRef(Args&& ... args)
{
    return std::make_shared<T>(std::forward<Args>(args)...);
}

#include <spdlog/sinks/ringbuffer_sink.h>

// unclutter the global namespace
namespace KLS
{
    // unclutter the global namespace
    namespace core
    {

        /**
         * @class KLS_Logger
         * @brief Provides a global logger instance for the KLS engine using spdlog.
         *
         * KLS_Logger manages a singleton spdlog logger, allowing for thread-safe, formatted logging
         * throughout the application. The logger is initialized on first use and writes to a file.
         */
        class KLS_Logger
        {
        public:
            // class constructor / destructor (typically use initialize, create, postCreate and cleanup instead)
            KLS_Logger();
            virtual ~KLS_Logger();

            // set all class variables to a knwon value
            virtual void initialize();

            // return pointer to the logger
            static Ref<spdlog::logger>& GetCoreLogger();

            struct LogEntry
            {
                spdlog::level::level_enum level;
                std::string message;
            };

            static std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> g_RingbufferSink;

            static void pushLogEntry(spdlog::level::level_enum level, const std::string& msg);
            static std::vector<LogEntry> getRecentLogMessages();

            // log the event
            static void LogEvent(const KLS_Event& e);
        private:
            static std::deque<LogEntry> s_LogBuffer;
            static std::mutex s_LogBufferMutex;
            static constexpr size_t s_LogBufferMax = 512;
        };

        // instantiate our one and only global logger
        extern Ref<spdlog::logger> g_CoreLogger;

    } // end namespace core
} // end namespace KLS