#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/KLS_Window.h>
#include <functional>
#include <memory>
#include <vector>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		class KLS_WindowManager
		{
		public:
			KLS_WindowManager();
			~KLS_WindowManager();

			void initialize();
			bool cleanup();
			KLS_Window* createWindow(KLS_PLATFORM platform, const KLS_WindowCreationParameters& params);
			bool pumpMessages();
			bool hasOpenWindows() const;
			bool ownsAllWindows() const;
			KLS_Window* getWindow(size_t index) const;
			KLS_Window* getWindow(void* handle) const;
			KLS_Window* getWindowById(KLS_WindowId id) const;
			size_t getWindowCount() const;

			void setEventHandler(KLS_EventHandler* handler);
			bool dispatchEvent(const KLS_Event& event);

		private:
			std::vector<std::unique_ptr<KLS_Window>> m_Windows;
			KLS_EventHandler* m_EventHandler;
		};

	} // end core
} // end KLS
