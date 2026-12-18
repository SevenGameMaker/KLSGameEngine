// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Timer.h>
#include <chrono>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_Timer_Win64 class
		*
		*/
		class KLS_Timer_Win64 : public KLS_Timer
		{
		private:
			using clock = std::chrono::steady_clock;
			clock::time_point m_startTime;
			clock::time_point m_lastFrameTime;
			clock::time_point m_currentTime;
			double m_elapsedTime;
			int m_frameCount;
			double m_fps;
			double m_fpsTimeAccumulator;

		public:
			// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
			KLS_Timer_Win64();
			virtual ~KLS_Timer_Win64();

			// set all variables to a known value
			virtual void initialize() override;

			// dual creation allows for good error handling
			virtual bool create() override;

			// final creation method
			virtual bool postCreate() override;

			// Release timer state and return the base cleanup cascade sentinel.
			virtual bool cleanup() override;

		public:
			// reset the timer to zero and start counting again
			virtual void reset() override;

			// update the timer and return the elapsed time since the last tick
			virtual double tick() override;

			// return the total time since the timer was started
			virtual double getTotalTime() const override;

			// return the elapsed time since the last tick
			virtual double getElapsedTime() const override;

			// return the current frames per second
			virtual double getFPS() const override;

			// return a string with the current timer statistics
			virtual std::string getStatstext() const override;

			// dump the current timer statistics to the log
			virtual void dump() const override;
		};


	} // end core
} // end KLS
