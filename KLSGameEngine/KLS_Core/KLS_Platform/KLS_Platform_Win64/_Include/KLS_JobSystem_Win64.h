// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_JobSystem.h>

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_JobSystem_Win64 class
		*
		*/
		class KLS_JobSystem_Win64 : public KLS_JobSystem
		{
		private:
			struct KLS_WorkerQueue
			{
				std::mutex m_Mutex;
				std::deque<std::function<void()>> m_Jobs;
			};

		public:
			// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
			KLS_JobSystem_Win64();
			virtual ~KLS_JobSystem_Win64();

			// set all variables to a known value
			virtual void initialize();

			// dual creation allows for good error handling
			virtual bool create(KLS_EngineCreationParameters& params);

			// final creation method
			virtual bool postCreate();

			// Cleanup drains accepted jobs, then returns the base cleanup cascade sentinel.
			bool cleanup() override;

		public:
			size_t GetThreadCount() const noexcept override;
			bool WaitIdle() override;

		protected:
			bool Enqueue(std::function<void()> m_Job) override;
			bool HelpOne() override;
			void WaitForProgress(const std::function<bool()>& m_IsReady) override;

		private:
			void WorkerLoop(size_t m_WorkerIndex);

			void ExecuteJob(std::function<void()> m_Job);

			bool TryGetJob(
				size_t m_WorkerIndex,
				std::function<void()>& m_Job);

			bool HasQueuedJobs();

			static size_t GetDefaultThreadCount();

			static void SetWorkerThreadName(size_t m_WorkerIndex);

			static thread_local KLS_JobSystem* s_ActiveJobSystem;
			static thread_local size_t s_WorkerIndex;

			std::mutex m_LifecycleMutex;
			std::vector<std::unique_ptr<KLS_WorkerQueue>> m_Queues;
			struct WorkerStartInfo
			{
				KLS_JobSystem_Win64* m_Owner = nullptr;
				size_t m_Index = 0;
			};
			std::vector<void*> m_Workers;
			std::vector<WorkerStartInfo> m_WorkerStartInfo;

			std::atomic<size_t> m_NextQueue{ 0 };

			mutable std::mutex m_StateMutex;
			std::condition_variable m_JobCondition;
			std::condition_variable m_IdleCondition;

			size_t m_OutstandingJobs = 0;

			bool m_IsStarted = false;
			bool m_IsStopping = false;
			bool m_IsShutdown = false;

		};


	} // end core
} // end KLS
