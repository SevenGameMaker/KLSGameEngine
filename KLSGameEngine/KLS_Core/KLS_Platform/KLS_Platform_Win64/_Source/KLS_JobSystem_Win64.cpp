// include the needed header files
#include <KLS_Core/KLS_Platform/KLS_Platform_Win64/_Include/KLS_JobSystem_Win64.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <exception>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <Windows.h>
#endif

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
        thread_local KLS_JobSystem* KLS_JobSystem_Win64::s_ActiveJobSystem = nullptr;

        thread_local size_t KLS_JobSystem_Win64::s_WorkerIndex = 0;


        size_t KLS_JobSystem_Win64::GetDefaultThreadCount()
        {
            const DWORD m_Count = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            if (m_Count > 0) { return (m_Count > 1) ? static_cast<size_t>(m_Count - 1) : 1; }
            return 0;
        }


        void KLS_JobSystem_Win64::SetWorkerThreadName(size_t m_WorkerIndex)
        {
            using KLS_SetThreadDescription = HRESULT(WINAPI*)(HANDLE, PCWSTR);

            HMODULE m_Kernel32 = GetModuleHandleW(L"Kernel32.dll");

            if (m_Kernel32 == nullptr) { return; }

            auto m_SetThreadDescription =
                reinterpret_cast<KLS_SetThreadDescription>(
                    GetProcAddress(
                        m_Kernel32,
                        "SetThreadDescription"
                    )
                    );

            if (m_SetThreadDescription == nullptr) { return; }

            const std::wstring m_Name = L"KLS Job Worker " + std::to_wstring(m_WorkerIndex);

            m_SetThreadDescription(
                GetCurrentThread(),
                m_Name.c_str()
            );
        }

		// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
		KLS_JobSystem_Win64::KLS_JobSystem_Win64()
		{
			// log this activity
			KLS_TRACE("KLS_JobSystem_Win64()");
		}

		KLS_JobSystem_Win64::~KLS_JobSystem_Win64()
		{
			// log this activity
			KLS_TRACE("~KLS_JobSystem_Win64()");
			cleanup();
		}

		// set all variables to a known value
		void KLS_JobSystem_Win64::initialize()
		{
			// log this activity
			KLS_TRACE("KLS_JobSystem_Win64::initialize()");
        }

		// dual creation allows for good error handling
		bool KLS_JobSystem_Win64::create(KLS_EngineCreationParameters& params)
		{
			// log this activity
			KLS_TRACE("KLS_JobSystem_Win64::create()");

			std::lock_guard<std::mutex> m_LifecycleLock(m_LifecycleMutex);
			{
				std::lock_guard<std::mutex> m_StateLock(m_StateMutex);
				if (m_IsStarted || m_IsStopping || m_IsShutdown)
				{
					KLS_ERROR("KLS_JobSystem_Win64 cannot be started in its current state");
					return KLS_FAILURE;
				}
			}

			if (params.m_ThreadCount == 0) { params.m_ThreadCount = GetDefaultThreadCount(); }
			if (params.m_ThreadCount == 0) { params.m_ThreadCount = 1; }

			m_Queues.reserve(params.m_ThreadCount);
			m_Workers.reserve(params.m_ThreadCount);
			m_WorkerStartInfo.reserve(params.m_ThreadCount);
			for (size_t m_Index = 0; m_Index < params.m_ThreadCount; ++m_Index)
			{
				m_Queues.emplace_back(std::make_unique<KLS_WorkerQueue>());
				m_WorkerStartInfo.push_back(WorkerStartInfo{ this, m_Index });
			}

			for (size_t m_Index = 0; m_Index < params.m_ThreadCount; ++m_Index)
			{
				HANDLE worker = CreateThread(nullptr, 0,
					[](LPVOID context) -> DWORD
					{
						auto* start = static_cast<WorkerStartInfo*>(context);
						start->m_Owner->WorkerLoop(start->m_Index);
						return 0;
					},
					&m_WorkerStartInfo[m_Index], 0, nullptr);
				if (worker == nullptr)
				{
					KLS_ERROR("Failed to create Win64 job worker {} (Windows error {})", m_Index, GetLastError());
					{
						std::lock_guard<std::mutex> m_StateLock(m_StateMutex);
						m_IsStopping = true;
					}
					m_JobCondition.notify_all();
					for (void* handle : m_Workers) { WaitForSingleObject(handle, INFINITE); CloseHandle(handle); }
					m_Workers.clear();
					m_WorkerStartInfo.clear();
					m_Queues.clear();
					{
						std::lock_guard<std::mutex> m_StateLock(m_StateMutex);
						m_IsStopping = false;
						m_IsStarted = false;
					}
					return KLS_FAILURE;
				}
				m_Workers.emplace_back(worker);
			}

			std::lock_guard<std::mutex> m_StateLock(m_StateMutex);
			m_IsStarted = true;

			return KLS_SUCCESS;
		}

		// final creation method
		bool KLS_JobSystem_Win64::postCreate()
		{
			// log this activity	
			KLS_TRACE("KLS_JobSystem_Win64::postCreate()");

			return KLS_SUCCESS;
		}

		// Drain accepted work, then release all worker resources.
		bool KLS_JobSystem_Win64::cleanup()
		{
			// log this activity
			KLS_TRACE("KLS_JobSystem_Win64::cleanup()");

			if (s_ActiveJobSystem == this)
			{
				KLS_ERROR("KLS_JobSystem_Win64::cleanup() cannot be called from one of its jobs");
				return KLS_JobSystem::cleanup();
			}

			std::lock_guard<std::mutex> m_LifecycleLock(m_LifecycleMutex);
			{
				std::lock_guard<std::mutex> m_StateLock(m_StateMutex);
				if (m_IsShutdown) { return KLS_JobSystem::cleanup(); }
				m_IsStopping = true;
				m_IsStarted = false;
			}

			m_JobCondition.notify_all();

			for (void* worker : m_Workers)
			{
				if (WaitForSingleObject(worker, INFINITE) != WAIT_OBJECT_0)
				{
					KLS_ERROR("Failed while waiting for a Win64 job worker (Windows error {})", GetLastError());
					continue;
				}
				if (!CloseHandle(worker))
				{
					KLS_ERROR("Failed to release a Win64 job worker handle (Windows error {})", GetLastError());
				}
			}
			m_Workers.clear();
			m_WorkerStartInfo.clear();
			m_Queues.clear();

			{
				std::lock_guard<std::mutex> m_StateLock(m_StateMutex);
				m_IsShutdown = true;
			}

			return KLS_JobSystem::cleanup();
		}

        size_t KLS_JobSystem_Win64::GetThreadCount() const noexcept
        {
            return m_Workers.size();
        }


		bool KLS_JobSystem_Win64::Enqueue(std::function<void()> m_Job)
        {
            {
                std::lock_guard<std::mutex> m_StateLock(m_StateMutex);

                const bool m_IsWorkerJob = (s_ActiveJobSystem == this);
                if ((!m_IsStarted && !m_IsWorkerJob) ||
                    (m_IsStopping && !m_IsWorkerJob) ||
                    m_IsShutdown || m_Queues.empty())
                {
					return KLS_FAILURE;
                }

                if (!m_Job)
                {
					return KLS_FAILURE;
                }

                size_t m_QueueIndex;

                if (s_ActiveJobSystem == this)
                {
                    // Jobs submitted by workers go to their own queue.
                    m_QueueIndex = s_WorkerIndex;
                }
                else
                {
                    // External submissions are distributed across workers.
                    m_QueueIndex =
                        m_NextQueue.fetch_add(
                            1,
                            std::memory_order_relaxed
                        ) % m_Queues.size();
                }

                KLS_WorkerQueue& m_Queue = *m_Queues[m_QueueIndex];

                std::lock_guard<std::mutex> m_QueueLock(m_Queue.m_Mutex);

                // Count the job before making it visible to workers.
                ++m_OutstandingJobs;

				m_Queue.m_Jobs.emplace_back(std::move(m_Job));
            }

            m_JobCondition.notify_all();
			return KLS_SUCCESS;
        }


        bool KLS_JobSystem_Win64::TryGetJob(
            size_t m_WorkerIndex,
            std::function<void()>& m_Job)
        {
            // 1. Prefer the worker's own queue: newest job first.
            {
                KLS_WorkerQueue& m_Queue = *m_Queues[m_WorkerIndex];

                std::lock_guard<std::mutex> m_Lock(m_Queue.m_Mutex);

                if (!m_Queue.m_Jobs.empty())
                {
                    m_Job = std::move(m_Queue.m_Jobs.back());
                    m_Queue.m_Jobs.pop_back();
                    return true;
                }
            }

            // 2. Steal the oldest job from another worker.
            const size_t m_QueueCount = m_Queues.size();

            for (size_t m_Offset = 1;
                m_Offset < m_QueueCount;
                ++m_Offset)
            {
                const size_t m_Victim =
                    (m_WorkerIndex + m_Offset) % m_QueueCount;

                KLS_WorkerQueue& m_Queue = *m_Queues[m_Victim];

                std::lock_guard<std::mutex> m_Lock(m_Queue.m_Mutex);

                if (!m_Queue.m_Jobs.empty())
                {
                    m_Job = std::move(m_Queue.m_Jobs.front());
                    m_Queue.m_Jobs.pop_front();
                    return true;
                }
            }

            return false;
        }


        bool KLS_JobSystem_Win64::HasQueuedJobs()
        {
            for (auto& m_QueuePtr : m_Queues)
            {
                std::lock_guard<std::mutex> m_Lock(
                    m_QueuePtr->m_Mutex
                );

                if (!m_QueuePtr->m_Jobs.empty())
                {
                    return true;
                }
            }

            return false;
        }


        void KLS_JobSystem_Win64::ExecuteJob(std::function<void()> m_Job)
        {
			m_Job();

            bool m_IsIdle = false;
            {
                std::lock_guard<std::mutex> m_Lock(m_StateMutex);
                --m_OutstandingJobs;
                m_IsIdle = (m_OutstandingJobs == 0);
            }

            m_JobCondition.notify_all();
            if (m_IsIdle)
            {
                m_IdleCondition.notify_all();
            }
        }


        void KLS_JobSystem_Win64::WorkerLoop(size_t m_WorkerIndex)
        {
            s_ActiveJobSystem = this;
            s_WorkerIndex = m_WorkerIndex;

            SetWorkerThreadName(m_WorkerIndex);

            for (;;)
            {
                std::function<void()> m_Job;
                if (TryGetJob(m_WorkerIndex, m_Job))
                {
                    ExecuteJob(std::move(m_Job));
                    continue;
                }

                std::unique_lock<std::mutex> m_Lock(m_StateMutex);
                m_JobCondition.wait(m_Lock, [this]()
                    {
                        return HasQueuedJobs() || (m_IsStopping && m_OutstandingJobs == 0);
                    });
                if (m_IsStopping && m_OutstandingJobs == 0)
                {
                    break;
                }
            }

            s_ActiveJobSystem = nullptr;
        }


        bool KLS_JobSystem_Win64::HelpOne()
        {
            if (s_ActiveJobSystem != this)
            {
                return false;
            }

            std::function<void()> m_Job;
            if (!TryGetJob(s_WorkerIndex, m_Job))
            {
                return false;
            }

            ExecuteJob(std::move(m_Job));
            return true;
        }


        void KLS_JobSystem_Win64::WaitForProgress(
            const std::function<bool()>& m_IsReady)
        {
            std::unique_lock<std::mutex> m_Lock(m_StateMutex);
            m_JobCondition.wait(m_Lock, m_IsReady);
        }


		bool KLS_JobSystem_Win64::WaitIdle()
        {
            if (s_ActiveJobSystem == this)
            {
				KLS_ERROR("WaitIdle cannot be called from a job on the same job system");
				return KLS_FAILURE;
            }

            std::unique_lock<std::mutex> m_Lock(m_StateMutex);
            m_IdleCondition.wait(m_Lock, [this]() { return m_OutstandingJobs == 0; });
			return KLS_SUCCESS;
        }


	} // end core
} // end KLS
