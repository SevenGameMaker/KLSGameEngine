// include the needed header files
#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_Platform/KLS_Platform_Win64/_Include/KLS_JobSystem_Win64.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		KLS_JobSystem* KLS_createJobSystem(KLS_EngineCreationParameters& params)
		{
			// log this activity
			KLS_TRACE("KLS_createJobSystem()");

			// check the window type
			switch (params.m_Platform)
			{
				case KLS_PLATFORM::KLSP_WIN64:
				{
					KLS_JobSystem* js = new KLS_JobSystem_Win64();
					js->initialize();
					if (!js->create(params)) { KLS_ERROR("KLS_createJobSystem() failed to create job system"); delete js; return nullptr; }
					if (!js->postCreate()) { KLS_ERROR("KLS_createJobSystem() failed to post create job system"); delete js; return nullptr; }
					KLS_TRACE("KLS_JobSystem_Win64 job system created successfully");
					return js;
				} break;
			}

			// return nullptr
			return nullptr;
		}

		// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
		KLS_JobSystem::KLS_JobSystem()
		{
			// log this activity
			KLS_TRACE("KLS_JobSystem()");
		}

		KLS_JobSystem::~KLS_JobSystem()
		{
			// log this activity
			KLS_TRACE("~KLS_JobSystem()");
		}

	} // end core
} // end KLS