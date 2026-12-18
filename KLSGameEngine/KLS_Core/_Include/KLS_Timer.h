// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_Application class
		*
		*/
		class KLS_Timer
		{
		private:

		public:
			// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
			KLS_Timer();
			virtual ~KLS_Timer();

			// set all variables to a known value
			virtual void initialize() = 0;

			// dual creation allows for good error handling
			virtual bool create() = 0;

			// final creation method
			virtual bool postCreate() = 0;

			// Releases this class's state, then returns KLS_FAILURE as the cleanup-cascade sentinel.
			virtual bool cleanup() { return KLS_FAILURE; }

		public:
			// reset the timer to zero and start counting again
			virtual void reset() = 0;

			// update the timer and return the elapsed time since the last tick
			virtual double tick() = 0;

			// return the total time since the timer was started
			virtual double getTotalTime() const = 0;

			// return the elapsed time since the last tick
			virtual double getElapsedTime() const = 0;

			// return the current frames per second
			virtual double getFPS() const = 0;

			// return a string with the current timer statistics
			virtual std::string getStatstext() const = 0;

			// dump the current timer statistics to the log
			virtual void dump() const = 0;
		};

		extern KLS_Timer* KLS_createTimer(KLS_PLATFORM platform);

	} // end core
} // end KLS
