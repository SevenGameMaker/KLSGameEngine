// parse this file only once
// include the needed header files
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_EnumMagic.h>
#include <KLS_Core/_Include/KLS_String.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		Ref<spdlog::logger> g_CoreLogger;
		Ref<spdlog::logger>& KLS_Logger::GetCoreLogger() { return g_CoreLogger; }

		std::deque<KLS_Logger::LogEntry> KLS_Logger::s_LogBuffer;
		std::mutex KLS_Logger::s_LogBufferMutex;
		constexpr size_t KLS_Logger::s_LogBufferMax;
		std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> KLS_Logger::g_RingbufferSink;

		// Construct after logger state so it is destroyed before that state.
		KLS_Logger gGlobalLogger;

		KLS_Logger::KLS_Logger()
		{
			// setup the global logger
			initialize();

			// log this activity
			KLS_INFO("Logger initiated");
		}

		KLS_Logger::~KLS_Logger()
		{
			// log this activity
			KLS_INFO("Logger destroyed");
		}

		// setup our global logger
		void KLS_Logger::initialize()
		{
			std::vector<spdlog::sink_ptr> logSinks;
			logSinks.emplace_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
			logSinks.emplace_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>("KLS.log", true));

			g_RingbufferSink = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(512);
			logSinks.emplace_back(g_RingbufferSink);

			logSinks[0]->set_pattern("%^[%T] %n: %v%$");
			logSinks[1]->set_pattern("[%T] [%l] %n: %v");
			g_RingbufferSink->set_pattern("[%T] [%l] %n: %v");

			g_CoreLogger = std::make_shared<spdlog::logger>("KLS", begin(logSinks), end(logSinks));
			spdlog::register_logger(g_CoreLogger);
			g_CoreLogger->set_level(KLS_LOGLEVEL);
			g_CoreLogger->flush_on(KLS_LOGLEVEL);
		}

		void KLS_Logger::pushLogEntry(spdlog::level::level_enum level, const std::string& msg)
		{
			std::lock_guard<std::mutex> lock(s_LogBufferMutex);
			if (s_LogBuffer.size() >= s_LogBufferMax)
				s_LogBuffer.pop_front();
			s_LogBuffer.push_back(LogEntry{ level, msg });
		}

		std::vector<KLS_Logger::LogEntry> KLS_Logger::getRecentLogMessages()
		{
			std::lock_guard<std::mutex> lock(s_LogBufferMutex);
			return std::vector<LogEntry>(s_LogBuffer.begin(), s_LogBuffer.end());
		}

		// log an event to through the logger
		void KLS_Logger::LogEvent(const KLS_Event& e)
		{
			std::string text = "";
			//padToLength(text, gSpacer, ' ');

			text += "Event : ";
			text += std::to_string(e.FromID);
			text += " ";
			text += e.FromName.c_str();
			text += " ";
			text += KLS_ENUM_TO_STRING<KLS_EVENT_TYPE>(e.EventType);
			padToLength(text, KLS_PAD_EVENTTYPE, ' ');

			switch (e.EventType)
			{
			case KLS_EVT_SYSTEM:
				if (KLS_LOGGING_FLAGS & KLS_LOGGING_FLAG_SYSTEM)
				{
					text += " ";
					text += KLS_ENUM_TO_STRING<KLS_EVENT_SYSTEM>(e.System.EventType);
					padToLength(text, KLS_PAD_EVENTTYPE2, ' ');
					KLS_TRACE("{}", text.c_str());
				} break;
			case KLS_EVT_KEYBOARD:
				if (KLS_LOGGING_FLAGS & KLS_LOGGING_FLAG_KEYBOARD)
				{
					text += " ";
					if (e.Keyboard.KeyDown) text += "Key Pressed";
					else text += "Key Released";
					padToLength(text, KLS_PAD_EVENTTYPE2, ' ');
					text += keyCodetoString(e.Keyboard.Key, e.Keyboard.Scancode);
					KLS_TRACE("{}", text.c_str());
				} break;
			case KLS_EVT_MOUSE:
				if (KLS_LOGGING_FLAGS & KLS_LOGGING_FLAG_MOUSE)
				{
					if (e.Mouse.EventType == KLS_EVT_MOUSE_MOVED)
					{
						if (KLS_LOGGING_FLAGS & KLS_LOGGING_FLAG_MOUSEMOVE)
						{
							text += " ";
							text += KLS_ENUM_TO_STRING<KLS_EVENT_MOUSE>(e.Mouse.EventType);
							padToLength(text, KLS_PAD_EVENTTYPE2, ' ');
							text += "X ";
							text += std::to_string(e.Mouse.X);
							padToLength(text, KLS_PAD_X, ' ');
							text += "Y ";
							text += std::to_string(e.Mouse.Y);
							padToLength(text, KLS_PAD_Y, ' ');
							KLS_TRACE("{}", text.c_str());
						}
					}
					else
						if (e.Mouse.EventType == KLS_EVT_MOUSE_WHEEL)
						{
							text += " ";
							text += KLS_ENUM_TO_STRING<KLS_EVENT_MOUSE>(e.Mouse.EventType);
							padToLength(text, KLS_PAD_EVENTTYPE2, ' ');
							text += "X ";
							text += std::to_string(e.Mouse.X);
							padToLength(text, KLS_PAD_X, ' ');
							text += "Y ";
							text += std::to_string(e.Mouse.Y);
							padToLength(text, KLS_PAD_Y, ' ');
							text += " Wheel ";
							text += std::to_string(e.Mouse.Wheel);
							KLS_TRACE("{}", text.c_str());
						}
						else
						{
							text += " ";
							text += KLS_ENUM_TO_STRING<KLS_EVENT_MOUSE>(e.Mouse.EventType);
							padToLength(text, KLS_PAD_EVENTTYPE2, ' ');
							text += "X ";
							text += std::to_string(e.Mouse.X);
							padToLength(text, KLS_PAD_X, ' ');
							text += "Y ";
							text += std::to_string(e.Mouse.Y);
							padToLength(text, KLS_PAD_Y, ' ');
							KLS_TRACE("{}", text.c_str());
						}
				} break;
			}
		}
	} // end namespace core
} // end namespace KLS