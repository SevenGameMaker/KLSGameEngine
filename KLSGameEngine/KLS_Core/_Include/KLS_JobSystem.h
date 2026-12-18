// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_EngineCreationParameters.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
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
		* KLS_JobSystem class
		*
		*/
		class KLS_JobSystem
		{
		public:
			// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
			KLS_JobSystem();
			virtual ~KLS_JobSystem();

			// set all variables to a known value
			virtual void initialize() = 0;

			// dual creation allows for good error handling
			virtual bool create(KLS_EngineCreationParameters& params) = 0;

			// final creation method
			virtual bool postCreate() = 0;

			// Cleanup drains accepted jobs; the base result is the cascade sentinel, not a status.
			virtual bool cleanup() { return KLS_FAILURE; }

			virtual size_t GetThreadCount() const noexcept = 0;
			// Call from outside a job; blocking a worker on global idleness can deadlock the pool.
			virtual bool WaitIdle() = 0;

			template<typename KLS_F, typename... KLS_Args>
			bool TrySubmit(std::future<std::invoke_result_t<std::decay_t<KLS_F>, std::decay_t<KLS_Args>...>>& m_Future,
				KLS_F&& m_Function, KLS_Args&&... m_Args)
			{
				using KLS_Result = std::invoke_result_t<std::decay_t<KLS_F>, std::decay_t<KLS_Args>...>;
				auto m_Task = std::make_shared<std::packaged_task<KLS_Result()>>(
					[m_Func = std::forward<KLS_F>(m_Function),
					... m_Values = std::forward<KLS_Args>(m_Args)]() mutable -> KLS_Result
					{
						return std::invoke(std::move(m_Func), std::move(m_Values)...);
					});

				auto m_ReadyFuture = m_Task->get_future();
				if (!Enqueue([m_Task]() { (*m_Task)(); })) { return KLS_FAILURE; }
				m_Future = std::move(m_ReadyFuture);
				return KLS_SUCCESS;
			}

			template<typename KLS_F>
			bool SubmitDetached(KLS_F&& m_Function)
			{
				using KLS_Func = std::decay_t<KLS_F>;
				auto m_Func = std::make_shared<KLS_Func>(std::forward<KLS_F>(m_Function));
				return Enqueue([m_Func]() mutable { std::invoke(std::move(*m_Func)); });
			}

			template<typename KLS_Result>
			bool Wait(std::future<KLS_Result>& m_Future)
			{
				if (!m_Future.valid()) { return KLS_FAILURE; }
				const auto m_IsReady = [&m_Future]()
				{
					return m_Future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
				};

				while (!m_IsReady())
				{
					if (!HelpOne())
					{
						WaitForProgress(m_IsReady);
					}
				}
				return KLS_SUCCESS;
			}

			// Callbacks must not throw. They run concurrently on workers and must synchronize shared state they mutate.
			template<typename KLS_F>
			bool ParallelFor(size_t m_Begin, size_t m_End, KLS_F&& m_Function)
			{
				if (m_End <= m_Begin)
				{
					return KLS_SUCCESS;
				}

				using KLS_Func = std::decay_t<KLS_F>;
				struct KLS_CompletionState
				{
					std::mutex m_Mutex;
					std::condition_variable m_Condition;
					size_t m_Remaining;
				};

				auto m_SharedFunc = std::make_shared<KLS_Func>(std::forward<KLS_F>(m_Function));
				const size_t m_Count = m_End - m_Begin;
				const size_t m_WorkerCount = GetThreadCount();
				const size_t m_BatchCount = (m_WorkerCount > 0) ? m_WorkerCount * 4 : 4;
				const size_t m_TargetTaskCount = (m_Count < m_BatchCount) ? m_Count : m_BatchCount;
				const size_t m_BatchSize = m_Count / m_TargetTaskCount + ((m_Count % m_TargetTaskCount) != 0);
				const size_t m_TaskCount = m_Count / m_BatchSize + ((m_Count % m_BatchSize) != 0);
				auto m_Completion = std::make_shared<KLS_CompletionState>();
				m_Completion->m_Remaining = m_TaskCount;
				std::vector<std::future<void>> m_Futures;
				m_Futures.reserve(m_TaskCount);

				for (size_t m_Start = m_Begin; m_Start < m_End;)
				{
					const size_t m_Remaining = m_End - m_Start;
					const size_t m_Size = (m_Remaining < m_BatchSize) ? m_Remaining : m_BatchSize;
					const size_t m_Stop = m_Start + m_Size;
					std::future<void> m_Future;
					const bool m_Submitted = TrySubmit(m_Future, [m_SharedFunc, m_Completion, m_Start, m_Stop]()
						{
							struct CompletionGuard
							{
								KLS_CompletionState& m_State;
								~CompletionGuard()
								{
									{
										std::lock_guard<std::mutex> lock(m_State.m_Mutex);
										--m_State.m_Remaining;
									}
									m_State.m_Condition.notify_all();
								}
							} m_Guard{ *m_Completion };
							for (size_t m_Index = m_Start; m_Index < m_Stop; ++m_Index)
							{
								std::invoke(*m_SharedFunc, m_Index);
							}
						});
					if (m_Submitted) { m_Futures.emplace_back(std::move(m_Future)); }
					else
					{
						std::lock_guard<std::mutex> m_Lock(m_Completion->m_Mutex);
						m_Completion->m_Remaining -= m_TaskCount - m_Futures.size();
						m_Completion->m_Condition.notify_all();
						break;
					}
					m_Start = m_Stop;
				}

				for (;;)
				{
					{
						std::lock_guard<std::mutex> m_Lock(m_Completion->m_Mutex);
						if (m_Completion->m_Remaining == 0)
						{
							break;
						}
					}

					if (!HelpOne())
					{
						std::unique_lock<std::mutex> m_Lock(m_Completion->m_Mutex);
						m_Completion->m_Condition.wait(m_Lock, [&m_Completion]()
							{
								return m_Completion->m_Remaining == 0;
							});
					}
				}

				for (auto& m_Future : m_Futures) { m_Future.wait(); }
				return m_Futures.size() == m_TaskCount;
			}

		protected:
			virtual bool Enqueue(std::function<void()> m_Job) = 0;
			virtual bool HelpOne() = 0;
			virtual void WaitForProgress(const std::function<bool()>& m_IsReady) = 0;
		};

		extern KLS_JobSystem* KLS_createJobSystem(KLS_EngineCreationParameters& params);

	} // end core
} // end KLS
