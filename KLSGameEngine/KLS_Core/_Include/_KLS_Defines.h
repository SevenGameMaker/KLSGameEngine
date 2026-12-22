#pragma once
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// debug logging defines

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ============================================================
// Movement logging.
//
// Enable per-build by defining KLS_MOVEMENT_LOG_ENABLED. Defaults
// to on in Debug, off in Release. All logs go through KLS_INFO
// so they appear in the console but can be filtered.
//
// Every log line carries the entity ID (id=N) for grep.
// ============================================================
#ifndef KLS_MOVEMENT_LOG_ENABLED
#  ifdef _DEBUG
#    define KLS_MOVEMENT_LOG_ENABLED 1
#  else
#    define KLS_MOVEMENT_LOG_ENABLED 1
#  endif
#endif

#if KLS_MOVEMENT_LOG_ENABLED
#  define KLS_MOV_LOG(fmt, ...) \
      KLS_INFO("[Move] " fmt, __VA_ARGS__)
#  define KLS_MOV_LOG_NOARGS(msg) \
      KLS_INFO("[Move] %s", msg)
#else
#  define KLS_MOV_LOG(fmt, ...)     ((void)0)
#  define KLS_MOV_LOG_NOARGS(msg)   ((void)0)
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// end debug logging defines
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


#define AUTO_QUIT false
#define KLS_ID_DEFAULTLEVEL 1

#define KLS_SUCCESS true
#define KLS_FAILURE false
#define KLS_DEFAULT_STRING "KLS_DEFAULT_STRING"
#define KLS_CHECK(x,msg,result) if(!(x)) { KLS_ERROR(msg); return result; }

#ifdef _DEBUG
#define KLS_ACTIVE_LOG_LEVEL KLS_LOG_LEVEL_TRACE
#else
#define KLS_ACTIVE_LOG_LEVEL KLS_LOG_LEVEL_WARN
#endif


#ifdef _DEBUG

#define KLS_LOGLEVEL spdlog::level::trace
#define KLS_LOGGING_FLAGS KLS_LOGGING_FLAGS_ALL
#define KLS_LOG_EVENT(x) ::KLS::core::KLS_Logger::LogEvent(x)

#define KLS_TRACE(...)		do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::trace, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->trace("{}", _msg);			} while(0)
#define KLS_INFO(...)		do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::info, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->info("{}", _msg);			} while(0)
#define KLS_WARN(...)		do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::warn, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->warn("{}", _msg);			} while(0)
#define KLS_ERROR(...)		do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::err, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->error("{}", _msg);			} while(0)
#define KLS_CRITICAL(...)	do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::critical, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->critical("{}", _msg);	} while(0)

#else

#define KLS_LOGLEVEL spdlog::level::trace
#define KLS_LOGGING_FLAGS KLS_LOGGING_FLAGS_ALL
#define KLS_LOG_EVENT(x) ::KLS::core::KLS_Logger::LogEvent(x)

#define KLS_TRACE(...)		do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::trace, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->trace("{}", _msg);			} while(0)
#define KLS_INFO(...)		do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::info, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->info("{}", _msg);			} while(0)
#define KLS_WARN(...)		do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::warn, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->warn("{}", _msg);			} while(0)
#define KLS_ERROR(...)		do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::err, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->error("{}", _msg);			} while(0)
#define KLS_CRITICAL(...)	do { auto _msg = std::format(__VA_ARGS__); ::KLS::core::KLS_Logger::pushLogEntry(spdlog::level::critical, _msg); ::KLS::core::KLS_Logger::GetCoreLogger()->critical("{}", _msg);	} while(0)
#endif

// logging flags to toggle what events / activites get logged through the logger
#define KLS_LOGGING_FLAG_SYSTEM		1<<1
#define KLS_LOGGING_FLAG_KEYBOARD	1<<2
#define KLS_LOGGING_FLAG_MOUSE		1<<3
#define KLS_LOGGING_FLAG_MOUSEMOVE	1<<4
#define KLS_LOGGING_FLAGS_ALL (KLS_LOGGING_FLAG_SYSTEM|KLS_LOGGING_FLAG_KEYBOARD|KLS_LOGGING_FLAG_MOUSE) //|KLS_LOGGING_FLAG_MOUSEMOVE)
#define KLS_LOGGING_FLAGS_NONE 0

// padding to make the logging look better
#define KLS_PAD_EVENTTYPE	45
#define KLS_PAD_EVENTTYPE2	KLS_PAD_EVENTTYPE + 26
#define KLS_PAD_X			77
#define KLS_PAD_Y			80
