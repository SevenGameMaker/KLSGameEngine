// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_EngineCreationParameters.h>
#include <KLS_Core/_Include/KLS_Timer.h>
#include <KLS_Core/KLS_Diagnostics/_Include/KLS_Diagnostics.h>
#include <KLS_Core/_Include/KLS_Window.h>
#include <KLS_Core/_Include/KLS_WindowManager.h>
#include <KLS_Core/_Include/KLS_EventHandler.h>
#include <KLS_Core/_Include/KLS_Event.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_PipelineVariantCache.h>
#include <KLS_Core/KLS_Systems/_Include/KLS_System_CameraView.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshVisibilitySystem.h>
#include <KLS_Core/_Include/KLS_GameDatabase.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		class KLS_Timer;
		class KLS_WindowManager;
		class KLS_JobSystem; 
		class KLS_AssetManager;
		class KLS_DerivedAssetManager;
		class KLS_Driver;
		class KLS_ImGui;
		class KLS_LevelManager;
		class KLS_Level;


		/*
		* KLS_Application class
		* 
		*/
		class KLS_Application : public KLS_EventHandler
		{
		private:
			KLS_CameraViewService m_CameraViewService;

			bool m_Verbose = false;

            KLS_Diagnostics m_Diagnostics;
            KLS_DiagnosticMetricId m_FrameTimeMetric = 0;
            struct FrameGraphStats
            {
                static constexpr std::uint64_t k_ProfileWindowFrames = 600;
                std::uint64_t m_CompileCount = 0, m_ExecutionCount = 0, m_SampleFrames = 0;
                std::array<KLS_DiagnosticMetricId, 19> m_Metrics{};
            };
            void reportFrameProfile(KLS_WindowId windowId, FrameGraphStats& stats);
			struct WindowTitleState { std::wstring m_BaseTitle; std::wstring m_LastTitle; bool m_Managed = false; };
			struct WindowRenderState
			{
				KLS_FrameGraph m_FrameGraph;
				std::uint64_t m_FrameGraphPipelineVersion = 0;
				bool m_HasFrameGraphPipelineVersion = false;
				FrameGraphStats m_FrameGraphStats;
				WindowTitleState m_Title;
				std::vector<KLS_ViewportRect> m_Viewports;
				std::vector<KLS_RenderData> m_ViewData;
				double m_TitleStatsElapsedSeconds = 0.0;
				std::uint64_t m_TitleStatsFrameCount = 0;
			};

			KLS_MODE											m_Mode				= KLS_MODE::KLSM_INIT;
			KLS_EngineCreationParameters						m_Params;									// parameters for the application

			// TODO
			// should these be unique pointers? or should they be shared pointers? or should they be raw pointers?
			KLS_Timer*											m_Timer				= nullptr;				// timer for the application
			KLS_WindowManager									m_WindowManager;							// window manager for the application
			KLS_JobSystem*										m_JobSystem			= nullptr;				// job system for the application 
			KLS_LevelManager*									m_LevelManager		= nullptr;				// level manager for the application
			KLS_AssetManager*									m_AssetManager		= nullptr;				// CPU asset manager for the application
			KLS_DerivedAssetManager*							m_DerivedAssets		= nullptr;				// assets built from other assets (GPU textures, ...)
			KLS_Driver*											m_Driver			= nullptr;				// graphics driver for the application
			KLS_ImGui*											m_ImGui				= nullptr;				// ImGui for the application
			std::unique_ptr<KLSI_GameDatabase>					m_GameDatabase;

			std::unordered_map<KLS_WindowId, WindowRenderState> m_WindowRenderStates;

			// TODO
			// I split the system manager into two parts, one for entity systems and one for render systems.
			// is this a good design? I don't know. it seems like it might be a good idea to keep the systems separate, but I'm not sure if this is the best way to do it.
			KLS_SystemManager									m_SystemManager_Entities;					// system manager for the application
			KLS_RenderPreparationGraph							m_RenderPreparationGraph;				// preparation graph, separate from simulation and GPU passes

			// TODO
			// this seems ok if all systems 'feed' into and utilize the same render data. but if we have multiple systems that need to build their own render data, this will need to be rethought.
			// should this be a struct or just part of a larger struct that is passed around to whoever needs it?
			KLS_RenderData										m_RenderSceneData;							// the scene data for the current frame. this is built once per frame and used by all windows
			std::uint64_t										m_RenderSceneDataFrameIndex		= 0;		// the frame index of the scene data. if this is not equal to the current frame index, the scene data needs to be rebuilt
			bool												m_RenderSceneDataPrepared		= false;	// true if the scene data has been prepared for the current frame

			// TODO should this be managed in the derived asset manager?
			// it seems that anything wanting to use the shader should look it up by name in the derived asset manager, and not have to know about the application or the shader handle. 
			KLS_RenderPipeline									m_RenderPipeline;
			KLS_PipelineVariantCache							m_PipelineVariants;

			// TODO
			// it seems this is the only place that needs to know about the render data, so it seems ok to have it here. but if we have multiple systems that need to build their own render data, this will need to be rethought.
			// should there be a single struct that holds all render data for the current frame, and is passed around to whoever needs it? or should each system build its own render data and manage it separately?
			std::uint64_t										m_RenderFrameIndex		= 0;
			bool m_SimulationPaused = false;
			bool m_HasPendingSimulationPause = false;
			bool m_PendingSimulationPause = false;
			std::uint32_t m_PendingSimulationSteps = 0;

		public:
			KLS::core::KLS_AssetId m_ShaderGPUAssetId;
			KLS::core::KLS_AssetId								m_ShaderAssetId;
			double												m_RenderDeltaSeconds = 0.0;

			// Game content database registration.
			// The game constructs a concrete KLSI_GameDatabase implementation and
			// hands ownership to the application. Call this during create()/postCreate()
			// before returning from the app's overridden postCreate().
			void SetGameDatabase(std::unique_ptr<KLSI_GameDatabase> database) noexcept
			{
				m_GameDatabase = std::move(database);
			}

			KLSI_GameDatabase* GetGameDatabase() const noexcept
			{
				return m_GameDatabase.get();
			}

		public:
			// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
			KLS_Application();
			virtual ~KLS_Application();

			// set all variables to a known value
			virtual void initialize();

			// dual creation allows for good error handling
			virtual bool create(KLS_EngineCreationParameters& params);

			// final creation method
            // Called once after engine services and default systems are ready.
            virtual bool registerSystems(KLS_SystemRegistrar&, std::string&) { return true; }
			virtual bool postCreate();

			// Facade APIs keyed by render view, not by a fixed set of sample window IDs.
			bool setActiveCameraForView(KLS_ViewId viewId, KLS_Entity cameraEntity);
			bool clearActiveCameraForView(KLS_ViewId viewId);
			KLS_Entity getActiveCameraForView(KLS_ViewId viewId) const;
			const KLS_CameraSnapshot* getCameraSnapshot(KLS_ViewId viewId) const noexcept;	// Read-only snapshot valid until the next camera-view update.
			void forgetCameraSelectionsForLevel(int levelId);

			// Coordinates are normalized to the client area. Empty restores the default full-window view.
			bool setWindowViewports(KLS_WindowId windowId, const std::vector<KLS_ViewportRect>& viewports);
			std::vector<KLS_ViewportRect> getWindowViewports(KLS_WindowId windowId) const;
			bool requestMeshVisibilityMode(KLS_MeshVisibilityMode mode, float maxDistance = 2000.0f) noexcept;
            bool requestFrustumCullingEnabled(bool enabled) noexcept;
			bool isFrustumCullingEnabled() const noexcept;
			bool requestSimulationPaused(bool paused) noexcept;
			bool isSimulationPaused() const noexcept { return m_SimulationPaused; }

			// Queues one fixed 1/60-second simulation update; valid while paused or after a pause request.
			bool requestSimulationStep() noexcept;

			// Releases all services, then returns KLS_FAILURE as the root cleanup-cascade sentinel.
			virtual bool cleanup();

			// the main loop of the application. this is where the application does its work
			virtual void run();

			// Advances one application frame using a host-supplied elapsed time. Externally hosted applications call this from their message loop.
			bool tick(double elapsedSeconds);

			// KLS_Application_Render.cpp provides default implementations of these methods,	
			virtual void preFrame(const double& elapsedtime);
			virtual void frame(const double& elapsedtime);
			virtual void postFrame(const double& elapsedtime);
			virtual void ImGuiPreFrame(const double& elapsedtime);
			virtual void ImGuiFrame(const double& elapsedtime);

			bool onActiveLevelChanged(); // Invalidates level-dependent render state and updates camera/view bindings.
			bool clearForNewLevel(); // Compatibility alias for onActiveLevelChanged().
				virtual bool update(const KLS_SystemUpdateContext& context, std::string& error);
				virtual bool prepareRenderScene(const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const;
				virtual bool prepareRenderView(const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const;
				virtual bool prepareRender(const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const;
				virtual bool renderWindow(KLS_Window& window, const KLS_ClearColor& color);
				virtual bool configureRenderView(KLS_Window& window, KLS_RenderViewContext& view, std::string& error);
				virtual bool configureFrameGraph(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, const KLS_ClearColor& defaultClearColor, std::string& error);
				virtual bool updateFrameGraph(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, std::string& error);
				bool renderFrameGraph(KLS_Window& window, const KLS_ClearColor& color);

			// KLS_Application_Create.cpp provides default implementations of these methods, but derived applications can override them to provide custom behavior.
				virtual KLS_Window* createWindow(const KLS_WindowCreationParameters& params);
				virtual bool createDefaultLevel();
				virtual bool buildDefaultBuilders();
				virtual bool buildDefaultSystems();
					virtual bool buildDirectoryWatchers(std::filesystem::path AssetDirectory);
					virtual bool buildDefaultEntitySystems();
					virtual bool buildDefaultRenderSystems();

				void requestQuit() { m_Mode = KLS_MODE::KLSM_QUIT; };

				public:
					// KLS_Application_Events.cpp provides default implementations of these methods,
					virtual bool onEvent(const KLS_Event& event) override;
					virtual bool onEventMouse(const KLS_Event& e);
					virtual bool onLMousePressed(const KLS_Event& e);
					virtual bool onMMousePressed(const KLS_Event& e);
					virtual bool onRMousePressed(const KLS_Event& e);
					virtual bool onLMouseReleased(const KLS_Event& e);
					virtual bool onMMouseReleased(const KLS_Event& e);
					virtual bool onRMouseReleased(const KLS_Event& e);
					virtual bool onMouseMoved(const KLS_Event& e);
					virtual bool onMouseWheel(const KLS_Event& e);
					virtual bool onEventKeyboard(const KLS_Event& e);
					virtual bool onTextInput(const KLS_Event& e);
					virtual bool onKeyDown(const KLS_Event& e);
					virtual bool onKeyUp(const KLS_Event& e);
					virtual bool onSystemWindowSized(const KLS_Event& e);
					virtual bool onSystemWindowFocused(const KLS_Event& e);
					virtual bool onSystemClose(const KLS_Event& e);

		public:
				KLS_EngineCreationParameters&		getParams()									{ return m_Params;						}
				KLS_Timer*							getTimer()									{ return m_Timer;						}
				KLS_WindowManager&					getWindowManager()							{ return m_WindowManager;				}
				KLS_JobSystem*						getJobSystem()								{ return m_JobSystem;					}
				KLS_AssetManager*					getAssetManager()							{ return m_AssetManager;				}
				KLS_DerivedAssetManager*			getDerivedAssets()							{ return m_DerivedAssets;				}
				KLS_Driver*							getDriver()									{ return m_Driver;						}
				KLS_LevelManager*					getLevelManager()							{ return m_LevelManager;				}
				KLS_RenderPipeline&					getRenderPipeline() noexcept				{ return m_RenderPipeline;				}
				KLS_PipelineVariantCache&			getPipelineVariantCache() noexcept			{ return m_PipelineVariants;			}
				KLS_SystemManager&					getSystemManager_Entities() noexcept		{ return m_SystemManager_Entities;		}
				const KLS_SystemManager&			getSystemManager_Entities() const noexcept	{ return m_SystemManager_Entities;		}
                KLS_RenderPreparationGraph&			getRenderPreparationGraph() noexcept		{ return m_RenderPreparationGraph;		}
                const KLS_RenderPreparationGraph&	getRenderPreparationGraph() const noexcept	{ return m_RenderPreparationGraph;		}
                KLS_ImGui*							getImGui() noexcept                         { return m_ImGui;                       }
				KLS_SystemManager&					getSystemManager() noexcept					{ return m_SystemManager_Entities;		}
				const KLS_SystemManager&			getSystemManager() const noexcept			{ return m_SystemManager_Entities;		}

		protected:
			// Clears the current profile window without changing renderer or graph state; useful after warmup.
			void resetFrameProfileStats();
			void updateWindowPerformanceTitles(double elapsedSeconds);

		public:
			void setVerbose(bool value)
            {
                m_Verbose = value;
                m_Diagnostics.setLevel(value ? KLS_DiagnosticLevel::TIMING : KLS_DiagnosticLevel::BASIC);
            }
            KLS_Diagnostics& getDiagnostics() noexcept { return m_Diagnostics; }
            const KLS_Diagnostics& getDiagnostics() const noexcept { return m_Diagnostics; }
			bool getVerbose() const { return m_Verbose; }
		};


	} // end core
} // end KLS





