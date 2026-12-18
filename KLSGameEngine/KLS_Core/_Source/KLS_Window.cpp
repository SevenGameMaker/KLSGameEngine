// include the needed header files
#include <KLS_Core/_Include/KLS_Window.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_Platform/KLS_Platform_Win64/_Include/KLS_Window_Win64.h>
#include <memory>
#include <utility>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		KLS_Window* KLS_createWindow(KLS_PLATFORM platform, const KLS_WindowCreationParameters& params)
		{
			KLS_TRACE("KLS_createWindow()");

			std::unique_ptr<KLS_Window> window;
			switch (platform)
			{
			case KLS_PLATFORM::KLSP_WIN64:
				window = std::make_unique<KLS_Window_Win64>();
				break;
			default:
				KLS_ERROR("KLS_createWindow() does not support platform {}", KLS_ENUM_TO_STRING(platform));
				return nullptr;
			}

			if (params.m_WindowId == KLS_INVALID_WINDOW_ID)
			{
				KLS_ERROR("KLS_createWindow() requires a nonzero window ID");
				return nullptr;
			}
			window->setId(params.m_WindowId);
			window->initialize();
			if (!window->create(params))
			{
				KLS_ERROR("KLS_createWindow() failed to create window");
				window->cleanup();
				return nullptr;
			}
			if (!window->postCreate())
			{
				KLS_ERROR("KLS_createWindow() failed to post create window");
				window->cleanup();
				return nullptr;
			}

			KLS_TRACE("KLS_Window created successfully");
			return window.release();
		}

		// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
		KLS_Window::KLS_Window()
		{
			KLS_TRACE("KLS_Window()");
		}

		KLS_Window::~KLS_Window()
		{
			KLS_TRACE("~KLS_Window()");
		}

		bool KLS_Window::cleanup()
		{
			m_KLSEventHandler = nullptr;
			return KLS_FAILURE;
		}
	
		bool KLS_Window::sendEvent(const KLS_Event& event) const
		{
			return m_KLSEventHandler && m_KLSEventHandler->onEvent(event);
		}

	} // end core
} // end KLS
