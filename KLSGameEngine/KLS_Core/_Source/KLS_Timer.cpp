// include the needed header files
#include <KLS_Core/_Include/KLS_Timer.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_Platform/KLS_Platform_Win64/_Include/KLS_Timer_Win64.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		KLS_Timer* KLS_createTimer(KLS_PLATFORM platform)
		{
			switch (platform)
			{
			case KLS_PLATFORM::KLSP_WIN64:
			{
				KLS_Timer* timer = new KLS_Timer_Win64();
				timer->initialize();
				if (!timer->create()) { KLS_ERROR("KLS_createTimer: KLS_Timer_Win64 creation failed"); delete timer; return nullptr; }
				if (!timer->postCreate()) { KLS_ERROR("KLS_createTimer: KLS_Timer_Win64 post-creation failed"); delete timer; return nullptr; }
				KLS_TRACE("KLS_createTimer: KLS_Timer_Win64 created successfully");
				return timer;
			} break;
			}

			// log this activity
			KLS_ERROR("KLS_CreateTimer: Unsupported platform");
			return nullptr;
		}

		// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
		KLS_Timer::KLS_Timer() 
		{ 
			// log this activity
			KLS_TRACE("KLS_Timer()");
		}
		
		KLS_Timer::~KLS_Timer() 
		{ 
			// log this activity
			KLS_TRACE("~KLS_Timer()");
		}

	} // end core
} // end KLS