// include the needed header files
#include <KLS_Core/KLS_Platform/KLS_Platform_Win64/_Include/KLS_Timer_Win64.h>
#include <KLS_Core/_Include/KLS_Logger.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
		KLS_Timer_Win64::KLS_Timer_Win64() 
		{ 
			// log this activity
			KLS_TRACE("KLS_Timer_Win64()");
		}
		
		KLS_Timer_Win64::~KLS_Timer_Win64() 
		{ 
			// log this activity
			KLS_TRACE("~KLS_Timer_Win64()");
		}

		// set all variables to a known value
		void KLS_Timer_Win64::initialize()
		{
			// log this activity
			KLS_TRACE("KLS_Timer_Win64::initialize()");
		}

		// dual creation allows for good error handling
		bool KLS_Timer_Win64::create()
		{
			// log this activity
			KLS_TRACE("KLS_Timer_Win64::create()");

			return KLS_SUCCESS;
		}

		// final creation method
		bool KLS_Timer_Win64::postCreate()
		{
			// log this activity
			KLS_TRACE("KLS_Timer_Win64::postCreate()");

			// reset the timer to zero and start counting again
			reset();

			return KLS_SUCCESS;
		}

		// Release timer state.
		bool KLS_Timer_Win64::cleanup()
		{
			// log this activity
			KLS_TRACE("KLS_Timer_Win64::cleanup()");

			return KLS_Timer::cleanup();
		}

		// reset the timer to zero and start counting again
        void KLS_Timer_Win64::reset()
        {
            // log this activity
            KLS_TRACE("KLS_Timer_Win64::reset()");

            m_startTime = m_lastFrameTime = m_currentTime = clock::now();
            m_elapsedTime = 0.0;
            m_frameCount = 0;
            m_fps = 0.0;
            m_fpsTimeAccumulator = 0.0;
        }

		// update the timer and return the elapsed time since the last tick
        double KLS_Timer_Win64::tick()
        {
            m_currentTime = clock::now();
            std::chrono::duration<double> delta = m_currentTime - m_lastFrameTime;
            m_elapsedTime = delta.count();
            m_lastFrameTime = m_currentTime;

            // FPS calculation
            ++m_frameCount;
            m_fpsTimeAccumulator += m_elapsedTime;
            if (m_fpsTimeAccumulator >= 1.0)
            {
                m_fps = m_frameCount / m_fpsTimeAccumulator;
                m_frameCount = 0;
                m_fpsTimeAccumulator = 0.0;
            }
            return m_elapsedTime;
        }

		// return the total time since the timer was started
        double KLS_Timer_Win64::getTotalTime() const
        {
            std::chrono::duration<double> total = m_currentTime - m_startTime;
            return total.count();
        }

		// return the elapsed time since the last tick
        double KLS_Timer_Win64::getElapsedTime() const
        {
            return m_elapsedTime;
        }

		// return the current frames per second
        double KLS_Timer_Win64::getFPS() const
        {
            return m_fps;
        }

		// return a string with the current timer statistics
        std::string KLS_Timer_Win64::getStatstext() const
        {
            return "FPS: " + std::to_string(m_fps) + " | Elapsed Time: " + std::to_string(m_elapsedTime) + "s | Total Time: " + std::to_string(getTotalTime()) + "s";
        }

		void KLS_Timer_Win64::dump() const
		{
			KLS_INFO("{}", getStatstext());
		}

	} // end core
} // end KLS
