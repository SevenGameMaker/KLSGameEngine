// include the needed header files
#include <KLS_Core/_Include/KLS_WindowManager.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <algorithm>
#include <utility>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		KLS_WindowManager::KLS_WindowManager()
		{
			KLS_TRACE("KLS_WindowManager()");
		}

		KLS_WindowManager::~KLS_WindowManager()
		{
			KLS_TRACE("~KLS_WindowManager()");
			cleanup();
		}

		void KLS_WindowManager::initialize()
		{
			KLS_TRACE("KLS_WindowManager::initialize()");
		}

		bool KLS_WindowManager::cleanup()
		{
			KLS_TRACE("KLS_WindowManager::cleanup()");
			for (auto& window : m_Windows)
			{
				if (window != nullptr) { window->cleanup(); }
			}
			m_Windows.clear();
			m_EventHandler = nullptr;
			return KLS_FAILURE;
		}

		KLS_Window* KLS_WindowManager::createWindow(KLS_PLATFORM platform, const KLS_WindowCreationParameters& params)
		{
			if (params.m_WindowId == KLS_INVALID_WINDOW_ID)
			{
				KLS_ERROR("KLS_WindowManager::createWindow() requires a nonzero window ID");
				return nullptr;
			}
			if (getWindowById(params.m_WindowId) != nullptr)
			{
				KLS_ERROR("KLS_WindowManager::createWindow() received duplicate window ID {}", params.m_WindowId);
				return nullptr;
			}

			std::unique_ptr<KLS_Window> window(KLS_createWindow(platform, params));
			if (window == nullptr)
			{
				KLS_ERROR("KLS_WindowManager::createWindow() failed");
				return nullptr;
			}

			//window->setEventHandler([this](const KLS_WindowEvent& event)
			//{
			//	return dispatchEvent(event);
			//});
			window->setKLSEventHandler(params.m_EventHandler);

			KLS_Window* result = window.get();
			m_Windows.push_back(std::move(window));
			return result;
		}

		bool KLS_WindowManager::pumpMessages()
		{
			std::vector<KLS_Window*> windows;
			windows.reserve(m_Windows.size());
			for (const auto& window : m_Windows)
			{
				windows.push_back(window.get());
			}

			for (KLS_Window* window : windows)
			{
				if (!window->pumpMessages())
				{
					KLS_ERROR("KLS_WindowManager::pumpMessages() failed");
					return KLS_FAILURE;
				}
			}
			return KLS_SUCCESS;
		}

		bool KLS_WindowManager::hasOpenWindows() const
		{
			for (const auto& window : m_Windows)
			{
				if (window->isOpen())
				{
					return true;
				}
			}
			return false;
		}

		bool KLS_WindowManager::ownsAllWindows() const
		{
			return std::all_of(m_Windows.begin(), m_Windows.end(), [](const auto& window)
			{
				return window->ownsHandle();
			});
		}

		KLS_Window* KLS_WindowManager::getWindow(size_t index) const
		{
			return index < m_Windows.size() ? m_Windows[index].get() : nullptr;
		}

		KLS_Window* KLS_WindowManager::getWindow(void* handle) const
		{
			const auto window = std::find_if(m_Windows.begin(), m_Windows.end(), [handle](const auto& candidate)
			{
				return candidate->getHandle() == handle;
			});
			return window != m_Windows.end() ? window->get() : nullptr;
		}

		KLS_Window* KLS_WindowManager::getWindowById(KLS_WindowId id) const
		{
			const auto window = std::find_if(m_Windows.begin(), m_Windows.end(), [id](const auto& candidate)
			{
				return candidate->getId() == id;
			});
			return window != m_Windows.end() ? window->get() : nullptr;
		}

		size_t KLS_WindowManager::getWindowCount() const
		{
			return m_Windows.size();
		}

		void KLS_WindowManager::setEventHandler(KLS_EventHandler* handler)
		{
			m_EventHandler = handler;
		}

		bool KLS_WindowManager::dispatchEvent(const KLS_Event& event)
		{
			KLS_Window* window = getWindowById(event.FromID);
			if (window == nullptr)
			{
				KLS_ERROR("KLS_WindowManager::dispatchEvent() received an event for unknown window ID {}", event.FromID);
				return KLS_FAILURE;
			}
			
			//window->updateKeyState(event);
			KLS_Event routedEvent = event;
			if (m_EventHandler)
			{
				return m_EventHandler->onEvent(routedEvent);
			}
			return KLS_SUCCESS;
		}

	} // end core
} // end KLS
