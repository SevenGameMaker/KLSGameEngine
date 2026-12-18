// include the needed header files
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>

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

#include <cmath>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
		KLS_Application::KLS_Application()  
		{ 
			// log this activity
			KLS_TRACE("KLS_Application()");
		}
		
		KLS_Application::~KLS_Application()
		{
			cleanup();
			KLS_TRACE("~KLS_Application()");
		}

		// set all variables to a known value
		void KLS_Application::initialize()
		{
			m_CameraViewService.reset();
			m_SimulationPaused = false;
			m_HasPendingSimulationPause = false;
			m_PendingSimulationPause = false;
			m_PendingSimulationSteps = 0;
			// log this activity
			KLS_TRACE("KLS_Application::initialize()");
		}

		// the main loop of the application. this is where the application does its work
		void KLS_Application::run()
		{
			KLS_TRACE("KLS_Application::run(ENTER)");
			if (!m_WindowManager.ownsAllWindows()) { KLS_ERROR("KLS_Application::run() cannot drive externally owned windows; call tick(elapsedSeconds) from the host message loop"); return; }

			m_Timer->reset();

			while (m_Mode != KLS_MODE::KLSM_INIT && m_Mode != KLS_MODE::KLSM_QUIT)
			{
				m_Timer->tick();
				tick(m_Timer->getElapsedTime());
			}

			// log this activity
			KLS_TRACE("KLS_Application::run(EXIT)");
		}

		bool KLS_Application::tick(double elapsedSeconds)
		{
			if (m_Mode == KLS_MODE::KLSM_INIT || m_Mode == KLS_MODE::KLSM_QUIT)
			{
				return KLS_FAILURE;
			}
			if (!std::isfinite(elapsedSeconds) || elapsedSeconds < 0.0)
			{
				KLS_ERROR("KLS_Application::tick() received an invalid elapsed time");
				return KLS_FAILURE;
			}

			std::string systemError;

			// Keep platform event pumping, asset maintenance, level switching/update, and rendering in one shared order.
			if (!m_WindowManager.pumpMessages()) { requestQuit(); }
			// Apply queued runtime system and renderer changes between frames, never during iteration or rendering.
			m_SystemManager_Entities.applyPendingChanges();
			m_RenderPreparationGraph.applyPendingChanges();
			m_RenderPipeline.applyPendingChanges();
			if (m_AssetManager != nullptr) { m_AssetManager->update(); }
			if (m_DerivedAssets != nullptr) { m_DerivedAssets->update(); }
			if (!m_WindowManager.hasOpenWindows()) { requestQuit(); }

			if (m_HasPendingSimulationPause)
			{
				m_SimulationPaused = m_PendingSimulationPause;
				m_HasPendingSimulationPause = false;
				KLS_INFO("Simulation {}", m_SimulationPaused ? "paused" : "resumed");
			}

			const bool stepping = m_SimulationPaused && m_PendingSimulationSteps > 0;
			if (stepping) --m_PendingSimulationSteps;
			const bool advanceSimulation = !m_SimulationPaused || stepping;
			const double simulationDeltaSeconds = stepping ? (1.0 / 60.0) : elapsedSeconds;
			const KLS_SystemUpdateContext systemContext{ m_RenderFrameIndex + 1, simulationDeltaSeconds };

			if (m_LevelManager != nullptr && advanceSimulation && !m_LevelManager->frame(systemContext, systemError))
			{
				KLS_ERROR("Level manager frame update failed: {}", systemError);
				requestQuit();
			}
			else if (m_LevelManager != nullptr && !advanceSimulation)
			{
				// Keep queued level selection responsive while simulation systems are paused.
				m_LevelManager->applyPendingLevelChange();
			}

			if (advanceSimulation)
			{
				preFrame(simulationDeltaSeconds);
				ImGuiPreFrame(simulationDeltaSeconds);
				ImGuiFrame(simulationDeltaSeconds);
				frame(m_SimulationPaused ? 0.0 : elapsedSeconds);
				postFrame(simulationDeltaSeconds);
			}
			else
			{
				if (!m_SystemManager_Entities.updateWhileSimulationPaused(
					KLS_SystemUpdateContext{ m_RenderFrameIndex + 1, elapsedSeconds }, systemError))
				{
					KLS_ERROR("Paused system update failed: {}", systemError);
					requestQuit();
				}
				frame(0.0);
			}
			return m_Mode != KLS_MODE::KLSM_QUIT;
		}

	} // end core
} // end KLS





