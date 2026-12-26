// include the needed header files
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_Project.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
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
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshBoundsResolveSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshDrawGroupingSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_ClearRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshVisibilitySystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshPipelineSystem.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph_ClearPass.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/KLS_Editor/_Include/KLS_Editor.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <system_error>
#include <vector>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		// dual creation allows for good error handling
		bool KLS_Application::create(KLS_EngineCreationParameters& params)
		{
			KLS_TRACE("KLS_Application::create()");
			if (!KLS_ECSWorld::registerReflectedComponentSchema<KLSC_Terrain>())
			{
				KLS_ERROR("Failed to register the built-in terrain component schema");
				return false;
			}
			if (m_Timer != nullptr || m_JobSystem != nullptr || m_Driver != nullptr || m_AssetManager != nullptr)
			{
				KLS_ERROR("KLS_Application::create() cannot be called while application resources are active");
				return KLS_FAILURE;
			}

			struct CreationRollback
			{
				KLS_Application& m_Application;
				bool m_Committed = false;
				~CreationRollback() { if (!m_Committed) { m_Application.cleanup(); } }
			} rollback{ *this };

			m_Params = params;
			if (!m_Params.m_ProjectFile.empty())
			{
				KLS_Project project;
				std::string projectError;
				if (!KLS_Project::load(m_Params.m_ProjectFile, project, projectError))
				{
					KLS_ERROR("Failed to load project '{}': {}", m_Params.m_ProjectFile.string(), projectError);
					return KLS_FAILURE;
				}
				m_Params.m_AssetDirectory = project.resolveAssetDirectory(m_Params.m_ProjectFile);
				KLS_INFO("Loaded project '{}' from '{}' with asset root '{}'", project.m_Name,
					m_Params.m_ProjectFile.string(), m_Params.m_AssetDirectory.string());
			}
			m_Params.dump();

			m_Timer = KLS_createTimer(params.m_Platform);
			KLS_CHECK(m_Timer, "Timer creation failed", KLS_FAILURE);

			m_WindowManager.initialize();

			m_JobSystem = KLS_createJobSystem(params);
			KLS_CHECK(m_JobSystem, "Job system creation failed", KLS_FAILURE);

			m_LevelManager = new KLS_LevelManager();
			m_LevelManager->initialize();
			KLS_CHECK(m_LevelManager->create(this), "Level manager creation failed", KLS_FAILURE);

			KLS_CHECK(createDefaultLevel(), "KLS_Application::createDefaultLevel() failed", false);

			KLS_INFO("KLS_Application requesting graphics driver '{}'", KLS_ENUM_TO_STRING(params.m_DriverType));

			m_Driver = KLS_createDriver(params.m_DriverType);

			KLS_CHECK(m_Driver, "Graphics driver creation failed", KLS_FAILURE);

			KLS_CHECK(m_Driver->initialize(params), "Graphics driver initialization failed", KLS_FAILURE);
			KLS_INFO("Graphics driver '{}' initialized successfully", KLS_ENUM_TO_STRING(params.m_DriverType));

			m_AssetManager = new KLS_AssetManager(*m_JobSystem);
			m_DerivedAssets = new KLS_DerivedAssetManager(*m_AssetManager);

			KLS_CHECK(buildDefaultBuilders(), "KLS_Application::buildDefaultBuilders() failed", false);
			KLS_CHECK(buildDefaultSystems(), "KLS_Application::buildDefaultSystems() failed", false);

			rollback.m_Committed = true;
			return KLS_SUCCESS;
		}

		// final creation method
		bool KLS_Application::postCreate()
		{
			// log this activity	
			KLS_TRACE("KLS_Application::postCreate()");
			const bool hasAnyGraphicsService = m_Driver != nullptr || m_AssetManager != nullptr || m_DerivedAssets != nullptr;
			const bool hasAllGraphicsServices = m_Driver != nullptr && m_AssetManager != nullptr && m_DerivedAssets != nullptr;
			if (hasAnyGraphicsService && !hasAllGraphicsServices)
			{
				KLS_ERROR("KLS_Application::postCreate() has a partially initialized graphics service set");
				return KLS_FAILURE;
			}
			if (hasAllGraphicsServices)
			{
				m_ImGui = new KLS_ImGui();
				m_ImGui->initalize();
				KLS_CHECK(m_ImGui->create(this), "KLS_Application::postCreate() failed to create ImGui", KLS_FAILURE);
				KLS_CHECK(m_ImGui->postCreate(), "KLS_Application::postCreate() failed to post-create ImGui", KLS_FAILURE);
			}
			else
			{
				KLS_INFO("KLS_Application::postCreate() running without graphics services; ImGui initialization skipped");
			}

			if (m_GameDatabase)
			{
				if (!m_GameDatabase->initialize(*this))
				{
					KLS_ERROR("KLS_Application::postCreate: game database initialization failed");
					return KLS_FAILURE;
				}
			}

            KLS_SystemRegistrar applicationSystems;
            std::string registrationError;
            if (!registerSystems(applicationSystems, registrationError) ||
                !std::move(applicationSystems).install(m_SystemManager_Entities, "KLS.Application", registrationError))
            {
                KLS_ERROR("Application system registration failed: {}", registrationError);
                return false;
            }

			// set the mode to running
			m_Mode = KLS_MODE::KLSM_RUNNING;

			return KLS_SUCCESS;
		}

		// Release all application services in dependency order, then return the root cleanup sentinel.
		bool KLS_Application::cleanup()
		{
			if (m_ImGui)
			{
				m_ImGui->cleanup();
				delete m_ImGui;
				m_ImGui = nullptr;
			}

			if (m_GameDatabase)
			{
				m_GameDatabase->shutdown();
				m_GameDatabase.reset();
			}

			m_CameraViewService.reset();

			// log this activity
			KLS_TRACE("KLS_Application::cleanup()");
			for (auto& [windowId, state] : m_WindowRenderStates)
			{
				reportFrameProfile(windowId, state.m_FrameGraphStats);
				const auto& stats = state.m_FrameGraphStats;
				KLS_INFO("Framegraph stats for window {}: {} compiles, {} successful executions", windowId, stats.m_CompileCount, stats.m_ExecutionCount);
			}

			// Graphs and view packets may retain GPU assets; release the window state before renderer and asset teardown.
			m_WindowRenderStates.clear();
			m_RenderPipeline.clear();
			m_RenderSceneData.clear();
			m_RenderSceneDataPrepared = false;
			m_PipelineVariants.clear();

			// Release owned services in dependency order. Cleanup results are cascade sentinels, not status values.
			auto cleanupAndDelete = [](auto*& resource)
			{
				if (resource == nullptr) { return; }
				resource->cleanup();
				delete resource;
				resource = nullptr;
			};
			cleanupAndDelete(m_LevelManager);
			m_SystemManager_Entities.clear();
			m_RenderPreparationGraph.clear();
			if (m_DerivedAssets != nullptr)
			{
				m_DerivedAssets->cleanup();
				delete m_DerivedAssets;
				m_DerivedAssets = nullptr;
			}
			cleanupAndDelete(m_AssetManager);
			cleanupAndDelete(m_JobSystem);
			cleanupAndDelete(m_Driver);
			m_WindowManager.cleanup();
			cleanupAndDelete(m_Timer);

			return KLS_FAILURE;
		}

		bool KLS_Application::createDefaultLevel()
		{
			std::unique_ptr<KLS_Level> level = std::make_unique<KLS_Level>();
			level->initialize();
			KLS_CHECK(level->create(this, KLS_ID_DEFAULTLEVEL, "Default Level"), "Level creation failed", KLS_FAILURE);
			KLS_CHECK(m_LevelManager != nullptr && m_LevelManager->addLevel(level.get(), true), "Default level registration failed", KLS_FAILURE);
			level.release();

 			std::unique_ptr<KLS_Editor> editor = std::make_unique<KLS_Editor>();
			editor->initialize();
			KLS_CHECK(editor->create(this, KLS_ID_EDITOR, "Editor"), "Level creation failed", KLS_FAILURE);
			KLS_CHECK(m_LevelManager != nullptr && m_LevelManager->addLevel(editor.get(), false), "Default level registration failed", KLS_FAILURE);
			editor.release();

			return KLS_SUCCESS;
		}

		KLS_Window* KLS_Application::createWindow(const KLS_WindowCreationParameters& params)
		{
			KLS_Window* window = m_WindowManager.createWindow(m_Params.m_Platform, params);
			if (window != nullptr) m_WindowRenderStates[window->getId()].m_Title = WindowTitleState{ params.m_Title, params.m_Title, true };
			return window;
		}

		bool KLS_Application::buildDefaultBuilders()
		{
			KLS_CHECK(m_DerivedAssets->registerBuilder(std::make_shared<KLS_TextureGPUBuilder>(*m_Driver)), "KLS_Application failed to register the GPU texture builder", KLS_FAILURE);
			KLS_CHECK(m_DerivedAssets->registerBuilder(std::make_shared<KLS_MeshGPUBuilder>(*m_Driver)), "KLS_Application failed to register the GPU mesh builder", KLS_FAILURE);
			KLS_CHECK(m_DerivedAssets->registerBuilder(std::make_shared<KLS_ShaderGPUBuilder>(*m_JobSystem, *m_Driver)), "KLS_Application failed to register the GPU shader builder", KLS_FAILURE);
			KLS_CHECK(m_DerivedAssets->registerBuilder(std::make_shared<KLS_MaterialGPUBuilder>(*m_DerivedAssets)), "KLS_Application failed to register the GPU material builder", KLS_FAILURE);
			return KLS_SUCCESS;
		}

		bool KLS_Application::buildDefaultSystems()
		{
			KLS_CHECK(buildDirectoryWatchers(m_Params.m_AssetDirectory), "KLS_Application::buildDirectoryWatchers() failed", false);
			KLS_CHECK(buildDefaultEntitySystems(), "KLS_Application::buildDefaultEntitySystems() failed", false);
			KLS_CHECK(buildDefaultRenderSystems(), "KLS_Application::buildDefaultRenderSystems() failed", false);
			return KLS_SUCCESS;
		}

		bool KLS_Application::buildDirectoryWatchers(std::filesystem::path AssetDirectory)
		{
			const std::vector<KLS::core::KLS_WatchedDirectory> m_AssetDirectories =
			{
				{ AssetDirectory / "Textures", true },
				{ AssetDirectory / "Meshes", true },
				{ AssetDirectory / "Animations", true },
				{ AssetDirectory / "Shaders", true },
				{ AssetDirectory / "Materials", true }
			};

			KLS_CHECK(getAssetManager()->watchDirectories(m_AssetDirectories), "Failed to create or watch asset directories", KLS_FAILURE);
			KLS_INFO("Drop or modify asset files in the watched directories under '{}' to test asset watching.", AssetDirectory.string());
			return KLS_SUCCESS;
		}

		bool KLS_Application::buildDefaultEntitySystems()
		{
			std::string updateSystemError;

			if (!m_SystemManager_Entities.addSystem(std::make_shared<KLS::core::KLS_System_EntityScripts>(this), KLS::core::KLS_SystemPhase::UPDATE, updateSystemError))
			{
				KLS_ERROR("Failed to register KLS_System_EntityScripts system: {}", updateSystemError); return false;
			}
			if (!m_SystemManager_Entities.addSystem(std::make_shared<KLS::core::KLS_System_EntityRotation>(this), KLS::core::KLS_SystemPhase::UPDATE, updateSystemError))
			{
				KLS_ERROR("Failed to register rotation system: {}", updateSystemError); return false;
			}
			if (!m_SystemManager_Entities.addSystem(std::make_shared<KLS::core::KLS_System_CameraControl_FreeMove>(this), KLS::core::KLS_SystemPhase::UPDATE, updateSystemError))
			{
				KLS_ERROR("Failed to register camera control system FreeMove: {}", updateSystemError); return false;
			}
			if (!m_SystemManager_Entities.addSystem(std::make_shared<KLS::core::KLS_System_CameraControl_RTS>(this), KLS::core::KLS_SystemPhase::UPDATE, updateSystemError))
			{
				KLS_ERROR("Failed to register camera control system RTS: {}", updateSystemError); return false;
			}
			if (!m_SystemManager_Entities.addSystem(std::make_shared<KLS::core::KLS_System_EntityOrbit>(this), KLS::core::KLS_SystemPhase::UPDATE, updateSystemError, { "HelloWorld Rotation System" }))
			{
				KLS_ERROR("Failed to register orbit system: {}", updateSystemError); return false;
			}
			if (!m_SystemManager_Entities.addSystem(std::make_shared<KLS::core::KLS_System_CameraView>(this, m_CameraViewService), KLS::core::KLS_SystemPhase::UPDATE, updateSystemError, { "HelloWorld Camera Control System" }))
			{
				KLS_ERROR("Failed to register camera view system: {}", updateSystemError); return false;
			}


			return KLS_SUCCESS;
		}

		bool KLS_Application::buildDefaultRenderSystems()
		{
			const std::filesystem::path assetDirectory = std::filesystem::current_path() / "Assets";
			KLS_CHECK(getRenderPipeline().addRenderer(std::make_shared<KLS::core::KLS_ClearRenderer>()), "Failed to register clear renderer", false);
			KLS_CHECK(getRenderPipeline().addRenderer(std::make_shared<KLS::core::KLS_MeshRenderer>(*getDerivedAssets(), *getDriver())), "Failed to register entity mesh renderer", false);

			std::string systemError;
			if (!m_RenderPreparationGraph.addSystem(std::make_shared<KLS::core::KLS_EntityRenderDataSystem>(this), KLS::core::KLS_RenderPreparationScope::SCENE, systemError))
			{
				KLS_ERROR("Failed to register ECS render preparation system: {}", systemError);
				return false;
			}

			if (!m_RenderPreparationGraph.addSystem(std::make_shared<KLS::core::KLS_LightRenderDataSystem>(this), KLS::core::KLS_RenderPreparationScope::SCENE, systemError, { "KLS Entity Render Data System" }))
			{
				KLS_ERROR("Failed to register ECS light extraction system: {}", systemError);
				return false;
			}

			if (!m_RenderPreparationGraph.addSystem(std::make_shared<KLS::core::KLS_MeshBoundsResolveSystem>(*getAssetManager()), KLS::core::KLS_RenderPreparationScope::SCENE, systemError, { "KLS Entity Render Data System" }))
			{
				KLS_ERROR("Failed to register CPU mesh bounds system: {}", systemError);
				return false;
			}

			auto meshVisibilitySystem = std::make_shared<KLS::core::KLS_MeshVisibilitySystem>(this, m_Params.m_EnableFrustumCulling ? KLS::core::KLS_MeshVisibilityMode::FRUSTUM : KLS::core::KLS_MeshVisibilityMode::NONE);
            if (!m_RenderPreparationGraph.addSystem(std::make_shared<KLS_MeshVisibilityFallbackSystem>(this),
                KLS_RenderPreparationScope::VIEW, systemError))
            {
                KLS_ERROR("Failed to register mesh visibility fallback: {}", systemError);
                return false;
            }
			if (!m_RenderPreparationGraph.addSystem(meshVisibilitySystem, KLS::core::KLS_RenderPreparationScope::VIEW, systemError))
			{
				KLS_ERROR("Failed to register mesh visibility system: {}", systemError);
				return false;
			}

			if (!m_RenderPreparationGraph.addSystem(std::make_shared<KLS::core::KLS_MeshAssetResolveSystem>(*getAssetManager(), *getDerivedAssets(), assetDirectory / "Textures"), KLS::core::KLS_RenderPreparationScope::VIEW, systemError, { "KLS Mesh Visibility System" }))
			{
				KLS_ERROR("Failed to register visible mesh GPU resolution system: {}", systemError);
				return false;
			}

			if (getAssetManager() == nullptr || !m_RenderPreparationGraph.addSystem(std::make_shared<KLS::core::KLS_MaterialAssetResolveSystem>(*getAssetManager()), KLS::core::KLS_RenderPreparationScope::VIEW, systemError, { "KLS Mesh Asset Resolve System" }))
			{
				KLS_ERROR("Failed to register material asset resolution system: {}", systemError);
				return false;
			}

			// add a custom rendering system for the sample application. this system will create a mesh pipeline and render a mesh using that pipeline.
			// TODO this seems out of place here, but it is needed for the sample application to work. we should probably move this to a better place in the future.
			// maybe the pipleine should take in a name or file path for the shader, and then the pipeline will request the shader from the derived asset manager. that way the application doesn't have to know about the shader handle?
			std::error_code shaderDirectoryError;
			const auto shaderDirectory = assetDirectory / "Shaders";
			std::vector<std::filesystem::path> shaderPaths;
			for (std::filesystem::directory_iterator it(shaderDirectory, shaderDirectoryError), end;
				!shaderDirectoryError && it != end; it.increment(shaderDirectoryError))
			{
				std::error_code typeError;
				if (it->is_regular_file(typeError) && !typeError && it->path().extension() == ".kshader") shaderPaths.push_back(it->path());
			}
			if (shaderDirectoryError)
			{
				KLS_ERROR("Failed to enumerate shader assets under '{}': {}", shaderDirectory.string(), shaderDirectoryError.message());
				return false;
			}
			std::sort(shaderPaths.begin(), shaderPaths.end());
			if (shaderPaths.empty())
			{
				KLS_ERROR("No .kshader programs were found under '{}'", shaderDirectory.string());
				return false;
			}

			std::vector<std::string> meshPipelineSystemNames;
			meshPipelineSystemNames.reserve(shaderPaths.size());
			for (const auto& shaderPath : shaderPaths)
			{
				const auto shaderAssetId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, shaderPath);
				const auto cpuShader = getAssetManager()->getAsset(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, shaderPath);
				if (!shaderAssetId.isValid() || cpuShader.m_UUID == 0)
				{
					KLS_ERROR("Could not load shader asset '{}'", shaderPath.string());
					return false;
				}
				const auto shaderGPUHandle = getDerivedAssets()->request(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU,
					{ { KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, cpuShader } });
				const auto shaderGPUAssetId = getDerivedAssets()->getAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU, shaderGPUHandle);
				if (shaderGPUHandle == 0 || !shaderGPUAssetId.isValid())
				{
					KLS_ERROR("Could not queue GPU build for shader '{}'", shaderPath.string());
					return false;
				}
				if (!m_ShaderAssetId.isValid())
				{
					m_ShaderAssetId = shaderAssetId;
					m_ShaderGPUAssetId = shaderGPUAssetId;
				}

				const std::string systemName = shaderPath.stem().string() + " Mesh Pipeline System";
				if (getDriver() == nullptr || getDerivedAssets() == nullptr || !m_RenderPreparationGraph.addSystem(
					KLS_CreateMeshPipelineSystem(systemName, *getAssetManager(), *getDerivedAssets(), *getDriver(),
						getPipelineVariantCache(), shaderGPUAssetId, shaderAssetId, m_ShaderAssetId),
					KLS::core::KLS_RenderPreparationScope::VIEW, systemError, { "KLS Material Asset Resolve System" }))
				{
					KLS_ERROR("Failed to register mesh pipeline system for '{}': {}", shaderPath.string(), systemError);
					return false;
				}
				meshPipelineSystemNames.push_back(systemName);
				KLS_INFO("Registered Vulkan mesh pipeline for '{}' (derived UUID {})", shaderPath.filename().string(), shaderGPUHandle);
			}

			if (getDriver() != nullptr && getDerivedAssets() != nullptr && !m_RenderPreparationGraph.addSystem(
				std::make_shared<KLS::core::KLS_MeshDrawGroupingSystem>(this),
				KLS::core::KLS_RenderPreparationScope::VIEW, systemError, std::move(meshPipelineSystemNames)))
			{
				KLS_ERROR("Failed to register mesh draw grouping system: {}", systemError);
				return false;
			}
			if (!m_RenderPreparationGraph.validate(systemError))
			{
				KLS_ERROR("Render-preparation graph is invalid: {}", systemError);
				return false;
			}

			return KLS_SUCCESS;
		}

	} // end core
} // end KLS





