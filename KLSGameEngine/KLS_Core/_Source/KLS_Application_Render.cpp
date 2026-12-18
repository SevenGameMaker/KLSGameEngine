// include the needed header files
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_TextureGPUBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_MeshGPUBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_ShaderGPUBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_MaterialGPUBuilder.h>
#include <KLS_Core/KLS_Systems/_Include/_KLS_Systems.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_EntityRenderData.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MaterialAssetResolveSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshDrawGroupingSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_ClearRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshVisibilitySystem.h>
#include <KLS_Core/KLS_Renderer/_Include/myApp_Rendering_Systems.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph_ClearPass.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		bool KLS_Application::onActiveLevelChanged()
		{
			for (auto& [windowId, state] : m_WindowRenderStates)
			{
				(void)windowId;
				state.m_FrameGraph.reset();
				state.m_HasFrameGraphPipelineVersion = false;
				for (auto& packet : state.m_ViewData) packet.clear();
			}
			m_RenderSceneData.clear();
			m_RenderSceneDataPrepared = false;
			return m_CameraViewService.onActiveLevelChanged(*this);
		}

		bool KLS_Application::clearForNewLevel()
		{
			return onActiveLevelChanged();
		}

		bool KLS_Application::setActiveCameraForView(KLS_ViewId viewId, KLS_Entity cameraEntity)
		{
			return m_CameraViewService.setActiveCameraForView(*this, viewId, cameraEntity);
		}

		bool KLS_Application::clearActiveCameraForView(KLS_ViewId viewId)
		{
			return m_CameraViewService.clearActiveCameraForView(*this, viewId);
		}

		KLS_Entity KLS_Application::getActiveCameraForView(KLS_ViewId viewId) const
		{
			return m_CameraViewService.getActiveCameraForView(viewId);
		}

		const KLS_CameraSnapshot* KLS_Application::getCameraSnapshot(KLS_ViewId viewId) const noexcept
		{
			return m_CameraViewService.getSnapshot(viewId);
		}

		std::vector<KLS_ViewportRect> KLS_Application::getWindowViewports(KLS_WindowId windowId) const
		{
			const auto found = m_WindowRenderStates.find(windowId);
			if (found != m_WindowRenderStates.end() && !found->second.m_Viewports.empty()) return found->second.m_Viewports;
			return { KLS_ViewportRect{ windowId, 0.0f, 0.0f, 1.0f, 1.0f } };
		}

		bool KLS_Application::setWindowViewports(KLS_WindowId windowId, const std::vector<KLS_ViewportRect>& viewports)
		{
			if (windowId == KLS_INVALID_WINDOW_ID || m_WindowManager.getWindowById(windowId) == nullptr) return KLS_FAILURE;
			auto* level = m_LevelManager != nullptr ? m_LevelManager->getActiveLevel() : nullptr;
			const KLS_Entity fallback = level != nullptr ? level->getActiveCameraEntity() : KLS_Entity{};
			if (level != nullptr && !fallback.isValid())
			{
				KLS_ERROR("Cannot configure viewports because the active level has no camera");
				return KLS_FAILURE;
			}
			std::vector<KLS_ViewportRect> validated = viewports;
			if (validated.empty()) validated.push_back({ windowId, 0.0f, 0.0f, 1.0f, 1.0f });
			for (std::size_t i = 0; i < validated.size(); ++i)
			{
				const auto& a = validated[i];
				if (a.m_ViewId == KLS_INVALID_VIEW_ID || !std::isfinite(a.m_X) || !std::isfinite(a.m_Y) ||
					!std::isfinite(a.m_Width) || !std::isfinite(a.m_Height) || a.m_X < 0.0f || a.m_Y < 0.0f ||
					a.m_Width <= 0.0f || a.m_Height <= 0.0f || a.m_X + a.m_Width > 1.0f || a.m_Y + a.m_Height > 1.0f)
				{
					KLS_ERROR("Invalid normalized viewport rectangle for view {}", a.m_ViewId);
					return KLS_FAILURE;
				}
				for (std::size_t j = 0; j < i; ++j)
				{
					const auto& b = validated[j];
					if (a.m_ViewId == b.m_ViewId ||
						(a.m_X < b.m_X + b.m_Width && b.m_X < a.m_X + a.m_Width &&
						 a.m_Y < b.m_Y + b.m_Height && b.m_Y < a.m_Y + a.m_Height))
					{
						KLS_ERROR("Viewport IDs must be unique and viewport rectangles must not overlap");
						return KLS_FAILURE;
					}
				}
				for (std::size_t windowIndex = 0; windowIndex < m_WindowManager.getWindowCount(); ++windowIndex)
				{
					const auto* otherWindow = m_WindowManager.getWindow(windowIndex);
					if (otherWindow != nullptr && otherWindow->getId() != windowId && otherWindow->getId() == a.m_ViewId)
					{
						KLS_ERROR("View ID {} collides with another window's default view", a.m_ViewId);
						return KLS_FAILURE;
					}
				}
				for (const auto& [otherWindowId, otherState] : m_WindowRenderStates)
				{
					if (otherWindowId == windowId) continue;
					const auto& otherViews = otherState.m_Viewports;
					if (std::any_of(otherViews.begin(), otherViews.end(), [&a](const KLS_ViewportRect& b) { return b.m_ViewId == a.m_ViewId; }))
					{
						KLS_ERROR("View ID {} is already registered to another window", a.m_ViewId);
						return KLS_FAILURE;
					}
				}
			}

			const auto previous = getWindowViewports(windowId);
			for (const auto& oldView : previous)
			{
				const bool retained = std::any_of(validated.begin(), validated.end(), [&oldView](const KLS_ViewportRect& v) { return v.m_ViewId == oldView.m_ViewId; });
				if (retained) continue;
				m_CameraViewService.forgetCameraSelectionsForView(*this, oldView.m_ViewId);
			}

			auto& windowState = m_WindowRenderStates[windowId];
			if (viewports.empty()) windowState.m_Viewports.clear();
			else windowState.m_Viewports = std::move(validated);
			windowState.m_FrameGraph.reset();
			windowState.m_HasFrameGraphPipelineVersion = false;
			windowState.m_FrameGraphStats = FrameGraphStats{};
			for (auto& packet : windowState.m_ViewData) packet.clear();

			if (level != nullptr)
			{
				for (const auto& viewport : getWindowViewports(windowId))
				{
					if (!getActiveCameraForView(viewport.m_ViewId).isValid() && !setActiveCameraForView(viewport.m_ViewId, fallback)) return KLS_FAILURE;
				}
			}
			KLS_INFO("Configured {} render viewports for window {}", getWindowViewports(windowId).size(), windowId);
			return KLS_SUCCESS;
		}

		void KLS_Application::forgetCameraSelectionsForLevel(int levelId)
		{
			m_CameraViewService.forgetCameraSelectionsForLevel(levelId);
		}

		bool KLS_Application::requestFrustumCullingEnabled(bool enabled) noexcept
		{
			auto* visibilitySystem = m_RenderPreparationGraph.findSystem<KLS_MeshVisibilitySystem>(
				KLS_RenderPreparationScope::VIEW, KLS_MeshVisibilitySystem::kSystemName);
			if (visibilitySystem == nullptr) return KLS_FAILURE;
			visibilitySystem->requestFrustumCullingEnabled(enabled);
			return KLS_SUCCESS;
		}

		bool KLS_Application::isFrustumCullingEnabled() const noexcept
		{
			const auto* visibilitySystem = m_RenderPreparationGraph.findSystem<KLS_MeshVisibilitySystem>(
				KLS_RenderPreparationScope::VIEW, KLS_MeshVisibilitySystem::kSystemName);
			return visibilitySystem != nullptr && visibilitySystem->isFrustumCullingEnabled();
		}

		bool KLS_Application::requestSimulationPaused(bool paused) noexcept
		{
			m_PendingSimulationPause = paused;
			m_HasPendingSimulationPause = true;
			if (!paused) m_PendingSimulationSteps = 0;
			return true;
		}

		bool KLS_Application::requestSimulationStep() noexcept
		{
			const bool pauseWillBeActive = m_HasPendingSimulationPause ? m_PendingSimulationPause : m_SimulationPaused;
			if (!pauseWillBeActive || m_PendingSimulationSteps == UINT32_MAX) return false;
			++m_PendingSimulationSteps;
			KLS_INFO("Queued one simulation step at 60 Hz");
			return true;
		}

		bool KLS_Application::renderWindow(KLS_Window& window, const KLS_ClearColor& color)
		{
			return renderFrameGraph(window, color);
		}

		bool KLS_Application::renderFrameGraph(KLS_Window& window, const KLS_ClearColor& color)
		{
			if (m_Driver == nullptr) { return false; }

			using ProfileClock = std::chrono::steady_clock;
			const auto millisecondsSince = [](ProfileClock::time_point from) { return std::chrono::duration<double, std::milli>(ProfileClock::now() - from).count(); };
			double sceneMs = 0.0;

			int viewportWidth = 0;
			int viewportHeight = 0;
			if (!window.getClientSize(viewportWidth, viewportHeight))
			{
				KLS_ERROR("Failed to query viewport size for window ID {}", window.getId());
				return false;
			}
			const std::uint32_t clientWidth = viewportWidth > 0 ? static_cast<std::uint32_t>(viewportWidth) : 0;
			const std::uint32_t clientHeight = viewportHeight > 0 ? static_cast<std::uint32_t>(viewportHeight) : 0;

			auto activeLevel = m_LevelManager->getActiveLevel();
			if (activeLevel == nullptr) { KLS_ERROR("Cannot prepare rendering without an active level"); return false; }

			std::string pipelineError;
			if (!m_RenderSceneDataPrepared || m_RenderSceneDataFrameIndex != m_RenderFrameIndex)
			{
				m_RenderSceneData.clear();
				const auto sceneStart = ProfileClock::now();
				const KLS_RenderFrameContext sceneContext{
					m_RenderFrameIndex, KLS_INVALID_WINDOW_ID, m_RenderDeltaSeconds, KLS_RenderViewContext{} };
				if (!prepareRenderScene(sceneContext, m_RenderSceneData, pipelineError))
				{
					KLS_ERROR("Active level scene render preparation failed: {}", pipelineError);
					return false;
				}
				m_RenderSceneData.seal();
				sceneMs = millisecondsSince(sceneStart);
				m_RenderSceneDataFrameIndex = m_RenderFrameIndex;
				m_RenderSceneDataPrepared = true;
			}
			const auto viewStart = ProfileClock::now();
			const auto viewportDescriptions = getWindowViewports(window.getId());
			auto& windowState = m_WindowRenderStates[window.getId()];
			auto& viewData = windowState.m_ViewData;
			viewData.resize(viewportDescriptions.size());
			for (auto& packets : viewData) packets.clear();
			std::vector<KLS_RenderViewSubmission> viewSubmissions;
			viewSubmissions.reserve(viewportDescriptions.size());
			std::size_t viewIndex = 0;
			for (const KLS_ViewportRect& rectangle : viewportDescriptions)
			{
				KLS_RenderViewContext view;
				view.m_ViewId = rectangle.m_ViewId;
				view.m_ViewportX = static_cast<std::uint32_t>(std::lround(rectangle.m_X * clientWidth));
				view.m_ViewportY = static_cast<std::uint32_t>(std::lround(rectangle.m_Y * clientHeight));
				const std::uint32_t right = static_cast<std::uint32_t>(std::lround((rectangle.m_X + rectangle.m_Width) * clientWidth));
				const std::uint32_t bottom = static_cast<std::uint32_t>(std::lround((rectangle.m_Y + rectangle.m_Height) * clientHeight));
				view.m_ViewportWidth = right > view.m_ViewportX ? right - view.m_ViewportX : 0;
				view.m_ViewportHeight = bottom > view.m_ViewportY ? bottom - view.m_ViewportY : 0;
				if (view.m_ViewportWidth == 0 || view.m_ViewportHeight == 0) continue;
				std::string viewError;
				if (!configureRenderView(window, view, viewError))
				{
					KLS_ERROR("Failed to configure render view {} for window ID {}: {}", view.m_ViewId, window.getId(), viewError);
					return false;
				}
				KLS_RenderData& packets = viewData[viewIndex++];
				if (!packets.setParent(&m_RenderSceneData))
				{
					KLS_ERROR("Could not attach the sealed scene snapshot to view {}", view.m_ViewId);
					return false;
				}
				const KLS_RenderFrameContext viewFrame{ m_RenderFrameIndex, window.getId(), m_RenderDeltaSeconds, view };
				if (!prepareRenderView(viewFrame, packets, pipelineError))
				{
					KLS_ERROR("Active level view render preparation failed for view {}: {}", view.m_ViewId, pipelineError);
					return false;
				}
				packets.seal();
				viewSubmissions.push_back({ view, &packets });
			}
			if (viewSubmissions.empty()) return true;
			const KLS_RenderViewContext view = viewSubmissions.front().m_View;
			KLS_RenderFrameContext frameContext{ m_RenderFrameIndex, window.getId(), m_RenderDeltaSeconds, view, &viewSubmissions };
			const KLS_RenderData& primaryViewData = *viewSubmissions.front().m_Data;
			const double viewMs = millisecondsSince(viewStart);
			const auto graphStart = ProfileClock::now();
			KLS_FrameGraph& frameGraph = windowState.m_FrameGraph;
			const bool hasRendererModules = m_RenderPipeline.rendererCount() != 0;
			const std::uint64_t pipelineVersion = m_RenderPipeline.topologyVersion();
			const bool pipelineTopologyChanged = !windowState.m_HasFrameGraphPipelineVersion || windowState.m_FrameGraphPipelineVersion != pipelineVersion;
			bool rebuildGraph = !frameGraph.isCompiled() || pipelineTopologyChanged;
			if (!rebuildGraph)
			{
				if (hasRendererModules)
				{
					bool rendererTopologyChanged = false;
					if (!m_RenderPipeline.update(frameContext, primaryViewData, frameGraph, rendererTopologyChanged, pipelineError))
					{
						KLS_ERROR("Renderer update failed for window ID {}: {}", window.getId(), pipelineError);
						return false;
					}
					rebuildGraph = rendererTopologyChanged;
				}
			}
			if (rebuildGraph)
			{
				frameGraph.reset();
				const auto backbuffer = frameGraph.importBackbuffer(window.getId());
				if (!backbuffer.isValid() || !configureFrameGraph(frameContext, primaryViewData, frameGraph, color, pipelineError))
				{
					if (pipelineError.empty()) { pipelineError = "Derived application did not register its framegraph passes"; }
					KLS_ERROR("Application failed to configure framegraph for window ID {}: {}", window.getId(), pipelineError);
					return false;
				}
				std::string error;
				if (!frameGraph.compile(error))
				{
					KLS_ERROR("Failed to compile framegraph for window ID {}: {}", window.getId(), error);
					return false;
				}
				windowState.m_FrameGraphPipelineVersion = pipelineVersion;
				windowState.m_HasFrameGraphPipelineVersion = true;
				++windowState.m_FrameGraphStats.m_CompileCount;
				std::string moduleOrder;
				for (const std::string& moduleName : m_RenderPipeline.getExecutionOrder()) { moduleOrder += (moduleOrder.empty() ? "" : " -> ") + moduleName; }
				KLS_INFO("Framegraph for window {} compiled with {} passes; renderer module order: {}", window.getId(), frameGraph.getPassCount(), moduleOrder);
			}
			if (!updateFrameGraph(frameContext, primaryViewData, frameGraph, pipelineError))
			{
				KLS_ERROR("Application failed to update framegraph for window ID {}: {}", window.getId(), pipelineError);
				return false;
			}

				const double graphMs = millisecondsSince(graphStart);
				const auto executeStart = ProfileClock::now();
				const bool executed = m_Driver->executeFrameGraph(window, frameGraph);

				if (m_Verbose && executed)
				{
					FrameGraphStats& stats = windowState.m_FrameGraphStats;
					const double executeMs = millisecondsSince(executeStart);
					const KLS_DriverFrameStats driverStats = m_Driver->getLastFrameStats();
					++stats.m_ExecutionCount;
					++stats.m_SampleFrames;
					const std::size_t sampleIndex = static_cast<std::size_t>(stats.m_SampleFrames - 1);
					stats.m_SceneMs += sceneMs; stats.m_ViewMs += viewMs; stats.m_GraphMs += graphMs; stats.m_ExecuteMs += executeMs;
					stats.m_MaxExecuteMs = (std::max)(stats.m_MaxExecuteMs, executeMs);
					stats.m_FenceWaitMs += driverStats.m_FenceWaitMs; stats.m_AcquireWaitMs += driverStats.m_AcquireWaitMs;
					stats.m_RecordMs += driverStats.m_RecordMs; stats.m_QueueSubmitMs += driverStats.m_QueueSubmitMs;
					stats.m_QueuePresentMs += driverStats.m_QueuePresentMs; stats.m_SubmitPresentMs += driverStats.m_SubmitPresentMs;
					stats.m_TotalSamples[sampleIndex] = sceneMs + viewMs + graphMs + executeMs;
					stats.m_SceneSamples[sampleIndex] = sceneMs;
					stats.m_ViewSamples[sampleIndex] = viewMs;
					stats.m_GraphSamples[sampleIndex] = graphMs;
					stats.m_ExecuteSamples[sampleIndex] = executeMs;
					stats.m_FenceWaitSamples[sampleIndex] = driverStats.m_FenceWaitMs;
					stats.m_AcquireWaitSamples[sampleIndex] = driverStats.m_AcquireWaitMs;
					stats.m_RecordSamples[sampleIndex] = driverStats.m_RecordMs;
					stats.m_QueueSubmitSamples[sampleIndex] = driverStats.m_QueueSubmitMs;
					stats.m_QueuePresentSamples[sampleIndex] = driverStats.m_QueuePresentMs;
					stats.m_SubmitPresentSamples[sampleIndex] = driverStats.m_SubmitPresentMs;
					if (driverStats.m_HasGpuTimestamp && stats.m_GpuSampleFrames < FrameGraphStats::k_ProfileWindowFrames)
					{
						stats.m_GpuExecutionMs += driverStats.m_GpuExecutionMs;
						stats.m_GpuExecutionSamples[static_cast<std::size_t>(stats.m_GpuSampleFrames++)] = driverStats.m_GpuExecutionMs;
					}
					stats.m_Draws += driverStats.m_DrawCalls; stats.m_Triangles += driverStats.m_Triangles;
					stats.m_PipelineBinds += driverStats.m_PipelineBinds; stats.m_ResourceSetBinds += driverStats.m_ResourceSetBinds;
					stats.m_RenderPasses += driverStats.m_RenderPasses; stats.m_Barriers += driverStats.m_Barriers; stats.m_Passes += driverStats.m_PassesExecuted;
					if (stats.m_SampleFrames >= FrameGraphStats::k_ProfileWindowFrames) { reportFrameProfile(window.getId(), stats); }
				}
				return executed;
		}
		void KLS_Application::reportFrameProfile(KLS_WindowId windowId, FrameGraphStats& stats)
		{
			if (!m_Verbose) { return; }
			if (stats.m_SampleFrames == 0) { return; }
			const double frames = static_cast<double>(stats.m_SampleFrames);
			const auto percentile = [count = static_cast<std::size_t>(stats.m_SampleFrames)](const auto& samples, double quantile)
			{
				auto ordered = samples;
				std::sort(ordered.begin(), ordered.begin() + count);
				const auto rank = static_cast<std::size_t>(std::ceil(quantile * static_cast<double>(count)));
				return ordered[(std::max)(static_cast<std::size_t>(1), rank) - 1];
			};
			KLS_INFO("Frame profile window {} ({} frames, avg ms): scene {:.4f} view {:.4f} graph {:.4f} execute {:.4f} (max {:.4f}) | driver: fence-wait {:.4f} acquire-wait {:.4f} record {:.4f} queue-submit {:.4f} queue-present {:.4f} submit+present {:.4f}",
				windowId, stats.m_SampleFrames, stats.m_SceneMs / frames, stats.m_ViewMs / frames, stats.m_GraphMs / frames,
				stats.m_ExecuteMs / frames, stats.m_MaxExecuteMs, stats.m_FenceWaitMs / frames, stats.m_AcquireWaitMs / frames,
				stats.m_RecordMs / frames, stats.m_QueueSubmitMs / frames, stats.m_QueuePresentMs / frames, stats.m_SubmitPresentMs / frames);
			KLS_INFO("Render-path percentiles window {} (ms, nearest-rank): total p50 {:.4f} p95 {:.4f} | scene p50 {:.4f} p95 {:.4f} | view p50 {:.4f} p95 {:.4f} | graph p50 {:.4f} p95 {:.4f} | execute p50 {:.4f} p95 {:.4f}",
				windowId, percentile(stats.m_TotalSamples, 0.50), percentile(stats.m_TotalSamples, 0.95),
				percentile(stats.m_SceneSamples, 0.50), percentile(stats.m_SceneSamples, 0.95),
				percentile(stats.m_ViewSamples, 0.50), percentile(stats.m_ViewSamples, 0.95),
				percentile(stats.m_GraphSamples, 0.50), percentile(stats.m_GraphSamples, 0.95),
				percentile(stats.m_ExecuteSamples, 0.50), percentile(stats.m_ExecuteSamples, 0.95));
			KLS_INFO("Driver profile percentiles window {} (ms): fence-wait p50 {:.4f} p95 {:.4f} | acquire-wait p50 {:.4f} p95 {:.4f} | record p50 {:.4f} p95 {:.4f} | queue-submit p50 {:.4f} p95 {:.4f} | queue-present p50 {:.4f} p95 {:.4f} | submit+present p50 {:.4f} p95 {:.4f}",
				windowId, percentile(stats.m_FenceWaitSamples, 0.50), percentile(stats.m_FenceWaitSamples, 0.95),
				percentile(stats.m_AcquireWaitSamples, 0.50), percentile(stats.m_AcquireWaitSamples, 0.95),
				percentile(stats.m_RecordSamples, 0.50), percentile(stats.m_RecordSamples, 0.95),
				percentile(stats.m_QueueSubmitSamples, 0.50), percentile(stats.m_QueueSubmitSamples, 0.95),
				percentile(stats.m_QueuePresentSamples, 0.50), percentile(stats.m_QueuePresentSamples, 0.95),
				percentile(stats.m_SubmitPresentSamples, 0.50), percentile(stats.m_SubmitPresentSamples, 0.95));
			if (stats.m_GpuSampleFrames > 0)
			{
				const auto gpuPercentile = [count = static_cast<std::size_t>(stats.m_GpuSampleFrames)](const auto& samples, double quantile)
				{
					auto ordered = samples;
					std::sort(ordered.begin(), ordered.begin() + count);
					const auto rank = static_cast<std::size_t>(std::ceil(quantile * static_cast<double>(count)));
					return ordered[(std::max)(static_cast<std::size_t>(1), rank) - 1];
				};
				KLS_INFO("GPU execution timestamps window {} ({} completed frames, ms): avg {:.4f} p50 {:.4f} p95 {:.4f}",
					windowId, stats.m_GpuSampleFrames, stats.m_GpuExecutionMs / static_cast<double>(stats.m_GpuSampleFrames),
					gpuPercentile(stats.m_GpuExecutionSamples, 0.50), gpuPercentile(stats.m_GpuExecutionSamples, 0.95));
			}
			else { KLS_INFO("GPU execution timestamps window {} unavailable (no timestamp-capable Vulkan queue)", windowId); }
			KLS_INFO("Frame counters window {} (avg per frame): passes {:.1f} render-passes {:.1f} draws {:.1f} triangles {:.1f} pipeline-binds {:.1f} resource-set-binds {:.1f} barriers {:.1f}",
				windowId, static_cast<double>(stats.m_Passes) / frames, static_cast<double>(stats.m_RenderPasses) / frames, static_cast<double>(stats.m_Draws) / frames,
				static_cast<double>(stats.m_Triangles) / frames, static_cast<double>(stats.m_PipelineBinds) / frames,
				static_cast<double>(stats.m_ResourceSetBinds) / frames, static_cast<double>(stats.m_Barriers) / frames);
			const std::uint64_t compiles = stats.m_CompileCount, executions = stats.m_ExecutionCount;
			stats = {};
			stats.m_CompileCount = compiles;
			stats.m_ExecutionCount = executions;
		}
		void KLS_Application::resetFrameProfileStats()
		{
			for (auto& [windowId, state] : m_WindowRenderStates)
			{
				(void)windowId;
				state.m_FrameGraphStats = FrameGraphStats{};
			}
		}
		bool KLS_Application::configureRenderView(KLS_Window& window, KLS_RenderViewContext& view, std::string& error)
		{
			error.clear();
			const auto* cameraSnapshot = m_CameraViewService.getSnapshot(view.m_ViewId);
			if (cameraSnapshot == nullptr || !cameraSnapshot->m_Valid) { error = "No active camera is assigned to this view"; return false; }
			const auto& snapshot = *cameraSnapshot;
			const auto& t = snapshot.m_Transform;
			const float width = static_cast<float>(view.m_ViewportWidth), height = static_cast<float>(view.m_ViewportHeight);
			if (width <= 0.0f || height <= 0.0f) return true;
			const auto& q = t.m_Rotation;
			const float forward[3] = { -2.0f * (q[0] * q[2] + q[3] * q[1]),-2.0f * (q[1] * q[2] - q[3] * q[0]),-(1.0f - 2.0f * (q[0] * q[0] + q[1] * q[1])) };
			const float worldUp[3] = { 0.0f,1.0f,0.0f };
			const auto normalize = [](float v[3]) { const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l > 1e-7f) for (int i = 0; i < 3; ++i)v[i] /= l; };
			float f[3] = { forward[0],forward[1],forward[2] }; normalize(f);
			float right[3] = { f[1] * worldUp[2] - f[2] * worldUp[1],f[2] * worldUp[0] - f[0] * worldUp[2],f[0] * worldUp[1] - f[1] * worldUp[0] }; normalize(right);
			float up[3] = { right[1] * f[2] - right[2] * f[1],right[2] * f[0] - right[0] * f[2],right[0] * f[1] - right[1] * f[0] };
			const auto& eye = t.m_Translation;
			auto& v = view.m_ViewMatrix;
			v = { right[0],up[0],-f[0],0,right[1],up[1],-f[1],0,right[2],up[2],-f[2],0,
				-(right[0] * eye[0] + right[1] * eye[1] + right[2] * eye[2]),-(up[0] * eye[0] + up[1] * eye[1] + up[2] * eye[2]),
				f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2],1 };
			const auto& camera = snapshot.m_Camera;
			const float focal = 1.0f / std::tan(camera.m_VerticalFovRadians * 0.5f), aspect = width / height;
			auto& projection = view.m_ProjectionMatrix; projection = {};
			projection[0] = focal / aspect; projection[5] = -focal;
			projection[10] = camera.m_FarPlane / (camera.m_NearPlane - camera.m_FarPlane); projection[11] = -1.0f;
			projection[14] = (camera.m_FarPlane * camera.m_NearPlane) / (camera.m_NearPlane - camera.m_FarPlane);
			view.m_CameraPosition = eye;
			return true;
		}
		bool KLS_Application::updateFrameGraph(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, std::string& error)
		{
			(void)frame; (void)data; (void)graph; (void)error;
			return true; // renderer modules refresh their own dynamic pass inputs
		}

		bool KLS_Application::configureFrameGraph(const KLS_RenderFrameContext& frame, const KLS_RenderData& data,
			KLS_FrameGraph& graph, const KLS_ClearColor& defaultClearColor, std::string& error)
		{
			const auto backbuffer = graph.getBackbuffer();
			if (!backbuffer.isValid()) { error = "HelloWorld framegraph has no imported backbuffer"; return false; }
			(void)defaultClearColor; // clearing is contributed by the clear renderer module
			if (!getRenderPipeline().contribute(frame, data, graph, error)) { return false; }
			if (!graph.addPresentPass(backbuffer)) { error = "HelloWorld could not add the present pass"; return false; }
			return true;
		}

		void KLS_Application::updateWindowPerformanceTitles(double elapsedSeconds)
		{
			for (auto& [windowId, state] : m_WindowRenderStates)
			{
				if (!state.m_Title.m_Managed) continue;
				if (elapsedSeconds > 0.0)
				{
					state.m_TitleStatsElapsedSeconds += elapsedSeconds;
					++state.m_TitleStatsFrameCount;
				}
				if (state.m_TitleStatsElapsedSeconds < 0.5 || state.m_TitleStatsFrameCount == 0) continue;
				const double fps = static_cast<double>(state.m_TitleStatsFrameCount) / state.m_TitleStatsElapsedSeconds;
				const double frameTimeMilliseconds = state.m_TitleStatsElapsedSeconds * 1000.0 /
					static_cast<double>(state.m_TitleStatsFrameCount);
				KLS_Window* window = m_WindowManager.getWindowById(windowId);
				if (window != nullptr && window->isOpen())
				{
					std::wostringstream title;
					title << state.m_Title.m_BaseTitle << L" | " << std::fixed << std::setprecision(1) << fps
						<< L" FPS | " << std::setprecision(2) << frameTimeMilliseconds << L" ms";
					const std::wstring formattedTitle = title.str();
					if (formattedTitle != state.m_Title.m_LastTitle && window->setTitle(formattedTitle))
						state.m_Title.m_LastTitle = formattedTitle;
				}
				state.m_TitleStatsElapsedSeconds = 0.0;
				state.m_TitleStatsFrameCount = 0;
			}
		}

		void KLS_Application::preFrame(const double& elapsedtime)
		{
			std::string systemError;
			const KLS_SystemUpdateContext systemContext{ m_RenderFrameIndex + 1, elapsedtime };
			if (!update(systemContext, systemError)) { KLS_ERROR("System update failed: {}", systemError); requestQuit(); }
		}

		void KLS_Application::ImGuiPreFrame(const double& elapsedtime)
		{
			if (m_ImGui)
			{
				m_ImGui->preFrame(elapsedtime);
				if (m_LevelManager != nullptr && m_LevelManager->getActiveLevel() != nullptr) m_LevelManager->getActiveLevel()->ImGuiPreFrame(elapsedtime);
			}
		}

		void KLS_Application::ImGuiFrame(const double& elapsedtime)
		{
			if (m_ImGui) m_ImGui->frame(elapsedtime);
		}

		void KLS_Application::frame(const double& elapsedtime)
		{
			m_RenderDeltaSeconds = elapsedtime;
			m_RenderFrameIndex++;

			if (m_Driver == nullptr) { KLS_WARN("KLS_Application::frame() called without a valid graphics driver; skipping rendering"); return; }

			const KLS_ClearColor defaultClearColor{};
			for (size_t index = 0; index < m_WindowManager.getWindowCount(); ++index)
			{
				KLS_Window* window = m_WindowManager.getWindow(index);
				if (window != nullptr && window->isOpen() && !renderWindow(*window, defaultClearColor))
				{
					KLS_ERROR("Failed to clear/present window ID {}", window->getId());
					requestQuit();
					return;
				}
			}
			updateWindowPerformanceTitles(elapsedtime);
		}

		void KLS_Application::postFrame(const double& elapsedtime)
		{
		}

		bool KLS_Application::update(const KLS_SystemUpdateContext& context, std::string& error)
		{
			if (m_LevelManager != nullptr && m_LevelManager->getActiveLevel() != nullptr)
			{
				if (!m_LevelManager->getActiveLevel()->preFrame(context, error)) { KLS_ERROR("Active level preframe failed: {}", error); return KLS_FAILURE; }
			}

			KLS_CHECK(m_SystemManager_Entities.update(context, error), "m_SystemManager_Entities.update failed", KLS_FAILURE);

			if (m_LevelManager != nullptr && m_LevelManager->getActiveLevel() != nullptr)
			{
				if (!m_LevelManager->getActiveLevel()->frame(context, error)) { KLS_ERROR("Active level frame failed: {}", error); return KLS_FAILURE; }
			}

			if (m_LevelManager != nullptr && m_LevelManager->getActiveLevel() != nullptr)
			{
				if (!m_LevelManager->getActiveLevel()->postFrame(context, error)) { KLS_ERROR("Active level postframe failed: {}", error); return KLS_FAILURE; }
			}

			return KLS_SUCCESS;
		}

		bool KLS_Application::prepareRenderScene(const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const
		{
			KLS_CHECK(m_RenderPreparationGraph.prepareScene(context, output, error), "m_RenderPreparationGraph.prepareScene failed", KLS_FAILURE);
			return KLS_SUCCESS;
		}

		bool KLS_Application::prepareRenderView(const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const
		{
			KLS_CHECK(m_RenderPreparationGraph.prepareView(context, output, error), "m_RenderPreparationGraph.prepareView failed", KLS_FAILURE);
			return KLS_SUCCESS;
		}

		bool KLS_Application::prepareRender(const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const
		{
			return prepareRenderScene(context, output, error) && prepareRenderView(context, output, error);
		}
	} // end core
} // end KLS





