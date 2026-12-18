#include "myApp.h"
#include <KLS_Core/_Include/KLS_Logger.h>

#include <KLS_Core/KLS_Renderer/_Include/KLS_OffscreenDemoRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_ClearRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_DebugBoundsRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_TerrainSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_TerrainRenderer.h>
#include "myLevel.h"
#include <Windows.h>

#include <array>
#include <cstdint>

namespace
{
    class OffscreenAttachmentLoadProbe final : public KLS::core::KLS_RendererModule
    {
    public:
        const char* getName() const noexcept override { return "Offscreen Attachment Load Probe"; }
        KLS::core::KLS_RenderStage getStage() const noexcept override { return KLS::core::KLS_RenderStage::OVERLAY; }

        bool addPasses(const KLS::core::KLS_RenderFrameContext&, const KLS::core::KLS_RenderData&,
            KLS::core::KLS_FrameGraph& graph, std::string& error) override
        {
            using Graph = KLS::core::KLS_FrameGraph;
            const auto sourceColor = graph.createTransientColor("Attachment Load Probe Source");
            const auto sourceDepth = graph.createTransientDepth(sourceColor, "Attachment Load Probe Source Depth");
            const auto targetColor = graph.createTransientColor("Attachment Load Probe Target");
            const auto targetDepth = graph.createTransientDepth(targetColor, "Attachment Load Probe Target Depth");
            if (!sourceColor.isValid() || !sourceDepth.isValid() || !targetColor.isValid() || !targetDepth.isValid())
            {
                error = "Could not create transient attachment load probe resources";
                return false;
            }

            const auto clearPass = [&graph, &error](const char* name, Graph::ResourceHandle color, Graph::ResourceHandle depth,
                const KLS::core::KLS_ClearColor& clear)
            {
                return graph.addPass(name,
                    [color, depth](Graph::PassBuilder& builder, std::string& describeError)
                    {
                        if (builder.write(color, Graph::LoadOp::CLEAR, Graph::StoreOp::STORE) &&
                            builder.writeDepth(depth, Graph::LoadOp::CLEAR, Graph::StoreOp::STORE)) { return true; }
                        describeError = builder.error();
                        return false;
                    },
                    [clear](KLS::core::KLS_RenderPassContext& context, std::string&)
                    {
                        return context.clearColor(clear);
                    }, error);
            };
            if (!clearPass("Offscreen Load Probe Source", sourceColor, sourceDepth,
                KLS::core::KLS_ClearColor{ 0.15f, 0.35f, 0.55f, 1.0f }) ||
                !clearPass("Offscreen Load Probe Target Initialize", targetColor, targetDepth,
                KLS::core::KLS_ClearColor{ 0.05f, 0.05f, 0.05f, 1.0f })) { return false; }

            if (!graph.addPass("Offscreen LOAD Attachment Probe",
                [sourceColor, targetColor, targetDepth](Graph::PassBuilder& builder, std::string& describeError)
                {
                    if (builder.write(targetColor, Graph::LoadOp::LOAD, Graph::StoreOp::STORE) &&
                        builder.writeDepth(targetDepth, Graph::LoadOp::LOAD, Graph::StoreOp::STORE) &&
                        builder.read(sourceColor)) { return true; }
                    describeError = builder.error();
                    return false;
                },
                [sourceColor](KLS::core::KLS_RenderPassContext& context, std::string&)
                {
                    return context.drawTargetQuad(sourceColor.m_Index, 0.1f, 0.1f, 0.8f, 0.8f);
                }, error)) { return false; }

            return graph.addPass("Offscreen DONT_CARE Load Probe",
                [sourceColor, targetColor, targetDepth](Graph::PassBuilder& builder, std::string& describeError)
                {
                    if (builder.write(targetColor, Graph::LoadOp::DONT_CARE, Graph::StoreOp::DONT_CARE) &&
                        builder.writeDepth(targetDepth, Graph::LoadOp::DONT_CARE, Graph::StoreOp::DONT_CARE) &&
                        builder.read(sourceColor)) { return true; }
                    describeError = builder.error();
                    return false;
                },
                [sourceColor](KLS::core::KLS_RenderPassContext& context, std::string&)
                {
                    return context.drawTargetQuad(sourceColor.m_Index, 0.2f, 0.2f, 0.6f, 0.6f);
                }, error);
        }
    };
}

// empty class constructor and destructor. use initialize(), create(), postCreate() and cleanup() for initialization and cleanup
myApp::myApp() 
{ 
	// log this activity
	KLS_TRACE("myApp()");
}

myApp::~myApp() 
{ 
	// log this activity
	KLS_TRACE("~myApp()");
}

// set all variables to a known value
void myApp::initialize()
{
	// log this activity
	KLS_TRACE("myApp::initialize()");

    m_FrameGraphValidationMode = false;
    m_MultiViewValidationMode = false;
    m_SplitViewValidationMode = false;
    m_ValidationViewIds = {};
    m_MultiViewValidationLevel = nullptr;
    m_FrameGraphValidationFrame = 0;
    m_CompletedFrameGraphValidation = false;
    m_BoundedLifecycleRepeat = false;
    m_PerformanceProfileMode = false;
    m_PerformanceEntityChurn = false;
    m_PerformanceProfileFrame = 0;
    m_PerformanceProfileMeshGrid = 2;
    m_PerformanceProfileOverviewView = false;
    m_SaveLevelFile.clear();
    m_LoadLevelFile.clear();

	// call the base class
	KLS::core::KLS_Application::initialize();
}

// dual creation allows for good error handling
bool myApp::create(KLS::core::KLS_EngineCreationParameters& params)
{
	// log this activity
	KLS_TRACE("myApp::create()");
	if (!KLS::core::KLS_ECSWorld::registerReflectedComponentSchema<KLS::core::KLSC_HelloWorldMetadata>())
	{
		KLS_ERROR("Failed to register HelloWorld reflected component schema");
		return false;
	}

	// attempt the base class
	KLS_CHECK(KLS::core::KLS_Application::create(params), "KLS_Application::create() failed", false);
    
 	KLS::core::KLS_WindowCreationParameters firstWindowParams;
    	firstWindowParams.m_WindowId = static_cast<KLS::core::KLS_WindowId>(MyAppWindowId::Main);
	    firstWindowParams.m_Title = m_SplitViewValidationMode ? L"KLS Engine - Split View Validation" : L"KLS Engine - Window 1";
	    firstWindowParams.m_Width = m_SplitViewValidationMode ? 1440 : 3440;
	    firstWindowParams.m_Height = m_SplitViewValidationMode ? 900 : 1440;
	KLS_CHECK(createWindow(firstWindowParams) != nullptr, "Failed to create the first window", false);
	if (m_SplitViewValidationMode)
	{
		m_ValidationViewIds = { 101, 102, 103 };
		const std::vector<KLS::core::KLS_ViewportRect> viewports{
			{ m_ValidationViewIds[0], 0.0f, 0.0f, 0.5f, 1.0f },
			{ m_ValidationViewIds[1], 0.5f, 0.0f, 0.5f, 0.5f },
			{ m_ValidationViewIds[2], 0.5f, 0.5f, 0.5f, 0.5f }
		};
		KLS_CHECK(setWindowViewports(firstWindowParams.m_WindowId, viewports), "Failed to create three split validation viewports", false);
	}
	else
		m_ValidationViewIds = { static_cast<KLS::core::KLS_ViewId>(MyAppWindowId::Main),
			static_cast<KLS::core::KLS_ViewId>(MyAppWindowId::EscapeQuits), static_cast<KLS::core::KLS_ViewId>(MyAppWindowId::Auxiliary) };

	if (m_MultiViewValidationMode && !m_SplitViewValidationMode)
	{
		KLS::core::KLS_WindowCreationParameters secondWindowParams;
		secondWindowParams.m_WindowId = static_cast<KLS::core::KLS_WindowId>(MyAppWindowId::EscapeQuits);
		secondWindowParams.m_Title = L"KLS Engine - Multi-view validation 2";
		KLS_CHECK(createWindow(secondWindowParams) != nullptr, "Failed to create the second validation window", false);

		KLS::core::KLS_WindowCreationParameters thirdWindowParams;
		thirdWindowParams.m_WindowId = static_cast<KLS::core::KLS_WindowId>(MyAppWindowId::Auxiliary);
		thirdWindowParams.m_Title = L"KLS Engine - Multi-view validation 3";
		KLS_CHECK(createWindow(thirdWindowParams) != nullptr, "Failed to create the third validation window", false);
	}


    KLS::core::myLevel* level = new KLS::core::myLevel();
    level->initialize();
    if (m_PerformanceProfileMode)
    {
        level->configurePerformanceProfile(m_PerformanceProfileMeshGrid, m_PerformanceProfileOverviewView, m_PerformanceEntityChurn);
        const std::uint64_t meshCount = static_cast<std::uint64_t>(m_PerformanceProfileMeshGrid) *
            m_PerformanceProfileMeshGrid * m_PerformanceProfileMeshGrid;
        KLS_INFO("Performance profile: fixed {} camera and mesh transforms, deterministic grid {} ({} mesh entities), runtime entity churn {}, 120 warmup frames then 600 measured frames",
            m_PerformanceProfileOverviewView ? "overview" : "corner", m_PerformanceProfileMeshGrid, meshCount,
            m_PerformanceEntityChurn ? "enabled" : "disabled");
    }
    if (m_MultiViewValidationMode) level->enableRuntimeEntityChurn();
    if (!level->create(this, 2, "myLevel"))
    {
        KLS_WARN("Failed to create the level");
        level->cleanup();
        delete(level);
        return false;
    }
	getLevelManager()->addLevel(level, true);
	std::string levelPersistenceError;
	if (!m_SaveLevelFile.empty() && !getLevelManager()->saveLevelToFile(2, m_SaveLevelFile, levelPersistenceError))
	{
		KLS_ERROR("Failed to save level '{}': {}", m_SaveLevelFile.string(), levelPersistenceError);
		return false;
	}
	if (!m_LoadLevelFile.empty() && !getLevelManager()->loadLevelFromFile(m_LoadLevelFile, 3, true, levelPersistenceError))
	{
		KLS_ERROR("Failed to load level '{}': {}", m_LoadLevelFile.string(), levelPersistenceError);
		return false;
	}
	if (m_MultiViewValidationMode &&
		!level->configureIndependentViews(m_ValidationViewIds[0], m_ValidationViewIds[1], m_ValidationViewIds[2]))
	{
		KLS_ERROR("Failed to configure the independent multi-view camera scenario");
		return false;
	}
	if (m_MultiViewValidationMode) m_MultiViewValidationLevel = level;

    return true;
}

// final creation method
bool myApp::postCreate()
{
	// log this activity
	KLS_TRACE("myApp::postCreate()");

	// attempt the base class
	KLS_CHECK(KLS::core::KLS_Application::postCreate(), "KLS_Application::postCreate() failed", false);
	if (getAssetManager() == nullptr || getDerivedAssets() == nullptr || getDriver() == nullptr)
	{
		KLS_ERROR("Debug bounds feature requires the asset manager, derived asset manager, and driver");
		return false;
	}
	const auto boundsShaderPath = std::filesystem::current_path() / "Assets" / "Shaders" / "DebugBounds" / "DebugBounds.kshader";
	const auto boundsShaderUuid = getAssetManager()->getAsset(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, boundsShaderPath);
	const auto boundsShaderAssetId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, boundsShaderPath);
	if (boundsShaderUuid == 0 || !boundsShaderAssetId.isValid())
	{
		KLS_ERROR("Could not register the debug bounds shader at '{}'", boundsShaderPath.string());
		return false;
	}
	const auto boundsShaderGpuHandle = getDerivedAssets()->request(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU,
		{ { KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, boundsShaderUuid } });
	const auto boundsShaderGpuAssetId = getDerivedAssets()->getAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU, boundsShaderGpuHandle);
	if (boundsShaderGpuHandle == 0 || !boundsShaderGpuAssetId.isValid())
	{
		KLS_ERROR("Could not queue the debug bounds GPU shader");
		return false;
	}
	std::string boundsSystemError;
	auto& preparationGraph = getRenderPreparationGraph();
	if (!preparationGraph.addSystem(std::make_shared<KLS::core::KLS_DebugBoundsPreparationSystem>(),
		KLS::core::KLS_RenderPreparationScope::SCENE, boundsSystemError, { "KLS Mesh Asset Resolve System" }))
	{
		KLS_ERROR("Could not register debug bounds preparation: {}", boundsSystemError);
		return false;
	}
	if (!preparationGraph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE,
		"KLS Debug Bounds Preparation", false, boundsSystemError))
	{
		KLS_ERROR("Could not disable debug bounds preparation by default: {}", boundsSystemError);
		return false;
	}
	KLS_CHECK(getRenderPipeline().addRenderer(std::make_shared<KLS::core::KLS_DebugBoundsRenderer>(
		*getDerivedAssets(), *getDriver(), boundsShaderGpuAssetId, boundsShaderAssetId)),
		"Failed to register debug bounds renderer", false);
	KLS_CHECK(getRenderPipeline().requestRendererEnabled(KLS::core::KLS_DebugBoundsRenderer::k_Name, false),
		"Failed to disable debug bounds renderer by default", false);
	if (!preparationGraph.validate(boundsSystemError))
	{
		KLS_ERROR("Render-preparation graph is invalid after adding debug bounds: {}", boundsSystemError);
		return false;
	}
	const auto terrainShaderPath = std::filesystem::current_path() / "Assets" / "Shaders" / "Terrain" / "Terrain.kshader";
	const auto terrainShaderUuid = getAssetManager()->getAsset(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, terrainShaderPath);
	const auto terrainShaderAssetId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, terrainShaderPath);
	if (terrainShaderUuid == 0 || !terrainShaderAssetId.isValid())
	{
		KLS_ERROR("Could not register the terrain shader at '{}'", terrainShaderPath.string());
		return false;
	}
	const auto terrainShaderGpuHandle = getDerivedAssets()->request(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU,
		{ { KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, terrainShaderUuid } });
	const auto terrainShaderGpuAssetId = getDerivedAssets()->getAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU, terrainShaderGpuHandle);
	if (terrainShaderGpuHandle == 0 || !terrainShaderGpuAssetId.isValid())
	{
		KLS_ERROR("Could not queue the terrain GPU shader");
		return false;
	}
	std::string terrainSystemError;
	if (!preparationGraph.addSystem(std::make_shared<KLS::core::KLS_TerrainInstanceSystem>(this),
		KLS::core::KLS_RenderPreparationScope::SCENE, terrainSystemError) ||
		!preparationGraph.addSystem(std::make_shared<KLS::core::KLS_TerrainVisibilityLodSystem>(),
		KLS::core::KLS_RenderPreparationScope::VIEW, terrainSystemError))
	{
		KLS_ERROR("Could not register terrain preparation: {}", terrainSystemError);
		return false;
	}
	if (!preparationGraph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE,
		"KLS Terrain Instance System", false, terrainSystemError) ||
		!preparationGraph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::VIEW,
		"KLS Terrain Visibility and LOD", false, terrainSystemError))
	{
		KLS_ERROR("Could not disable terrain preparation by default: {}", terrainSystemError);
		return false;
	}
	KLS_CHECK(getRenderPipeline().addRenderer(std::make_shared<KLS::core::KLS_TerrainRenderer>(
		*getDerivedAssets(), *getDriver(), terrainShaderGpuAssetId, terrainShaderAssetId)),
		"Failed to register terrain renderer", false);
	KLS_CHECK(getRenderPipeline().requestRendererEnabled(KLS::core::KLS_TerrainRenderer::k_Name, false),
		"Failed to disable terrain renderer by default", false);
	if (!preparationGraph.validate(terrainSystemError))
	{
		KLS_ERROR("Render-preparation graph is invalid after adding terrain: {}", terrainSystemError);
		return false;
	}
	KLS_INFO("Terrain ECS system registered (F4 preparation, F5 renderer; both disabled by default)");
	if (m_SplitViewValidationMode)
	{
		auto* level = getLevelManager()->getActiveLevel();
		auto* world = level != nullptr ? level->getECSWorld() : nullptr;
		const auto targetCamera = getActiveCameraForView(m_ValidationViewIds[1]);
		KLS::core::KLSC_CameraControl control;
		KLS_CHECK(world != nullptr && targetCamera.isValid(), "Split-view input validation has no target camera", false);

/*
        KLS::core::KLS_WindowEvent input;
		input.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_DOWN;
		input.m_WindowId = static_cast<KLS::core::KLS_WindowId>(MyAppWindowId::Main);
		input.m_MouseButton = KLS::core::KLS_MOUSE_BUTTON::RIGHT;
		input.m_MouseX = 1080;
		input.m_MouseY = 225;
		//KLS_CHECK(dispatchWindowEvent(input) && world->getComponent(targetCamera, control) && control.m_Enabled != 0,
		//	"Pointer input inside split view 102 did not enable its selected camera", false);

		input.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_MOVE;
        input.m_MouseX += 18;
		input.m_MouseY += 11;
		//KLS_CHECK(dispatchWindowEvent(input) && world->getComponent(targetCamera, control) &&
		//	control.m_MouseDeltaX == 18.0f && control.m_MouseDeltaY == 11.0f,
		//	"Pointer motion was not routed to split view 102's camera", false);

		input.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_DOWN;
		////KLS_CHECK(dispatchWindowEvent(input) && world->getComponent(targetCamera, control) && control.m_Enabled == 0,
		//	"Split-view camera capture did not release cleanly", false);
		KLS_INFO("Split-view validation routed pointer capture and motion to view {} camera", m_ValidationViewIds[1]);
*/
    }

    if (!m_PerformanceProfileMode)
    {
        KLS_CHECK(getRenderPipeline().addRenderer(std::make_shared<KLS::core::KLS_OffscreenDemoRenderer>(*getDerivedAssets(), *getDriver())), "Failed to register offscreen demo renderer", false);
        KLS_INFO("Runtime controls: F6 scripts, F7 offscreen renderer, F8 debug-bounds preparation, F9 debug-bounds renderer");
    }
    else { KLS_INFO("Performance profile disables the offscreen demo renderer to isolate the mesh workload"); }
    if (m_FrameGraphValidationMode)
    {
        KLS_CHECK(getRenderPipeline().addRenderer(std::make_shared<OffscreenAttachmentLoadProbe>()), "Failed to register offscreen attachment-load probe", false);
        KLS_INFO("Frame-graph validation mode enabled: offscreen CLEAR/LOAD/DONT_CARE attachment probe, discard-store probe, queued system/module toggles, dependency checks, resize, and bounded shutdown are active");
    }
    if (m_MultiViewValidationMode)
		KLS_INFO("Multi-view validation mode enabled: {} distinct camera views, independent viewport preparation, and Vulkan validation",
			m_SplitViewValidationMode ? "three split viewports in one window" : "three windows");
    return true;
}

// Release application-owned resources and return the base cleanup cascade sentinel.
bool myApp::cleanup()
{
	// log this activity
	KLS_TRACE("myApp::cleanup()");
	m_MultiViewValidationLevel = nullptr;

	// call the base class
	return KLS::core::KLS_Application::cleanup();
}

void myApp::frame(const double& elapsedtime)
{
    KLS::core::KLS_Application::frame(elapsedtime);
}

void myApp::postFrame(const double& elapsedtime)
{
    KLS::core::KLS_Application::postFrame(elapsedtime);
    if (m_PerformanceProfileMode)
    {
        ++m_PerformanceProfileFrame;
        if (m_PerformanceProfileFrame == 120)
        {
            resetFrameProfileStats();
            KLS_INFO("Performance profile warmup complete; collecting the next 600 frames");
        }
        if (m_PerformanceProfileFrame == 720)
        {
            KLS_INFO("Performance profile sample complete; requesting normal shutdown");
            if (AUTO_QUIT) requestQuit();
        }
        return;
    }
    if (!m_FrameGraphValidationMode) { return; }

    ++m_FrameGraphValidationFrame;
    struct TerrainFeatureState final { std::uint32_t m_Frame; bool m_Preparation; bool m_Renderer; };
    constexpr std::array<TerrainFeatureState, 10> terrainFeatureStates{{
        { 50, true, false },   // Preparation only.
        { 100, false, true },  // Empty renderer pass only.
        { 150, true, true },   // Preparation and rendering.
        { 200, true, false },
        { 250, false, true },
        { 300, false, false }, // Neither feature stage.
        { 350, true, false },
        { 400, true, true },
        { 450, false, true },
        { 520, false, false }
    }};
    auto& preparationGraph = getRenderPreparationGraph();
    const bool terrainScenePreparationEnabled =
        preparationGraph.isNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE, "KLS Terrain Instance System");
    const bool terrainViewPreparationEnabled =
        preparationGraph.isNodeEnabled(KLS::core::KLS_RenderPreparationScope::VIEW, "KLS Terrain Visibility and LOD");
    const bool terrainRendererEnabled = getRenderPipeline().isRendererEnabled(KLS::core::KLS_TerrainRenderer::k_Name);
    for (const TerrainFeatureState& state : terrainFeatureStates)
    {
        if (m_FrameGraphValidationFrame == state.m_Frame)
        {
            std::string error;
            if (!preparationGraph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE,
                    "KLS Terrain Instance System", state.m_Preparation, error) ||
                !preparationGraph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::VIEW,
                    "KLS Terrain Visibility and LOD", state.m_Preparation, error) ||
                !getRenderPipeline().requestRendererEnabled(KLS::core::KLS_TerrainRenderer::k_Name, state.m_Renderer))
            {
                KLS_ERROR("Render-feature validation could not queue terrain state at frame {}: {}",
                    m_FrameGraphValidationFrame, error.empty() ? "renderer state request failed" : error);
                requestQuit();
                return;
            }
            KLS_INFO("Render-feature validation queued terrain scene/view preparation={} / {} renderer={} at frame {}",
                state.m_Preparation, state.m_Preparation, state.m_Renderer, m_FrameGraphValidationFrame);
        }
        if (m_FrameGraphValidationFrame == state.m_Frame + 1)
        {
            const bool preparationMatches = terrainScenePreparationEnabled == state.m_Preparation &&
                terrainViewPreparationEnabled == state.m_Preparation;
            const bool rendererMatches = terrainRendererEnabled == state.m_Renderer;
            if (!preparationMatches || !rendererMatches)
            {
                KLS_ERROR("Render-feature validation failed at frame {}: terrain preparation scene/view={}/{} renderer={} (expected {} / {})",
                    m_FrameGraphValidationFrame, terrainScenePreparationEnabled, terrainViewPreparationEnabled, terrainRendererEnabled,
                    state.m_Preparation, state.m_Renderer);
                requestQuit();
                return;
            }
            KLS_INFO("Render-feature validation confirmed terrain scene/view preparation={} / {} renderer={} at frame {}",
                terrainScenePreparationEnabled, terrainViewPreparationEnabled, terrainRendererEnabled, m_FrameGraphValidationFrame);
        }
    }
    if (m_MultiViewValidationMode && m_FrameGraphValidationFrame == 100)
    {
        getLevelManager()->setNextLevelId(KLS_ID_DEFAULTLEVEL);
        KLS_INFO("Multi-view validation requested a switch to the default level");
    }
    if (m_MultiViewValidationMode && m_FrameGraphValidationFrame == 110)
    {
        auto* activeLevel = getLevelManager()->getActiveLevel();
        const auto mainCamera = getActiveCameraForView(m_ValidationViewIds[0]);
        const auto firstCamera = getActiveCameraForView(m_ValidationViewIds[1]);
        const auto secondCamera = getActiveCameraForView(m_ValidationViewIds[2]);
        if (activeLevel == nullptr || activeLevel->getId() != KLS_ID_DEFAULTLEVEL ||
            !mainCamera.isValid() || mainCamera != firstCamera || mainCamera != secondCamera)
        {
            KLS_ERROR("Multi-view validation failed to restore the default level camera for all three views");
            requestQuit();
            return;
        }
        KLS_INFO("Multi-view validation confirmed the default level camera is assigned to all three views");
        getLevelManager()->setNextLevelId(2);
    }
    if (m_MultiViewValidationMode && m_FrameGraphValidationFrame == 120)
    {
        auto* activeLevel = getLevelManager()->getActiveLevel();
        if (m_MultiViewValidationLevel == nullptr || activeLevel != m_MultiViewValidationLevel ||
            !m_MultiViewValidationLevel->hasIndependentViewCameraAssignments())
        {
            KLS_ERROR("Multi-view validation failed to restore the custom level's independent camera assignments");
            requestQuit();
            return;
        }
        KLS_INFO("Multi-view validation confirmed custom per-view camera assignments survived level deactivation and reactivation");
    }
    if (m_MultiViewValidationMode && m_FrameGraphValidationFrame == 130)
    {
        if (!getLevelManager()->removeLevel(KLS_ID_DEFAULTLEVEL) || m_MultiViewValidationLevel == nullptr ||
            getLevelManager()->getActiveLevel() != m_MultiViewValidationLevel ||
            !m_MultiViewValidationLevel->hasIndependentViewCameraAssignments())
        {
            KLS_ERROR("Multi-view validation failed to remove an inactive level without disturbing active camera assignments");
            requestQuit();
            return;
        }
        KLS_INFO("Multi-view validation removed the inactive default level and retained active per-view camera handles");
    }
    if (m_FrameGraphValidationFrame == 150 || m_FrameGraphValidationFrame == 350)
    {
        const bool enable = m_FrameGraphValidationFrame == 350;
        if (!getRenderPipeline().requestRendererEnabled(KLS::core::KLS_OffscreenDemoRenderer::k_Name, enable))
        {
            KLS_ERROR("Frame-graph validation could not {} the offscreen demo module", enable ? "enable" : "disable");
            requestQuit();
        }
        else { KLS_INFO("Frame-graph validation queued offscreen renderer {}", enable ? "enable" : "disable"); }
    }
    if (m_FrameGraphValidationFrame == 200 || m_FrameGraphValidationFrame == 400)
    {
        const bool enable = m_FrameGraphValidationFrame == 400;
        std::string error;
        if (!getSystemManager_Entities().requestSystemEnabled(KLS::core::KLS_SystemPhase::UPDATE,
            "HelloWorld Scripts System", enable, error))
        {
            KLS_ERROR("Frame-graph validation could not {} the script system: {}", enable ? "enable" : "disable", error);
            requestQuit();
        }
        else { KLS_INFO("Frame-graph validation queued script system {}", enable ? "enable" : "disable"); }
    }
    if (m_FrameGraphValidationFrame == 500)
    {
        std::string error;
        if (getSystemManager_Entities().requestSystemEnabled(KLS::core::KLS_SystemPhase::UPDATE,
            "HelloWorld Rotation System", false, error))
        {
            KLS_ERROR("Frame-graph validation unexpectedly allowed disabling a system with an active dependent");
            getSystemManager_Entities().requestSystemEnabled(KLS::core::KLS_SystemPhase::UPDATE,
                "HelloWorld Rotation System", true, error);
        }
        else { KLS_INFO("Frame-graph validation confirmed system dependencies block unsafe disable requests: {}", error); }

        if (getRenderPipeline().requestRendererEnabled(KLS::core::KLS_ClearRenderer::k_Name, false))
        {
            KLS_ERROR("Frame-graph validation unexpectedly allowed disabling a renderer with an active dependent");
            getRenderPipeline().requestRendererEnabled(KLS::core::KLS_ClearRenderer::k_Name, true);
        }
        else { KLS_INFO("Frame-graph validation confirmed renderer dependencies block unsafe disable requests"); }
    }
    if (m_FrameGraphValidationFrame == 250 || m_FrameGraphValidationFrame == 450)
    {
        KLS::core::KLS_Window* window = getWindowManager().getWindowById(static_cast<KLS::core::KLS_WindowId>(MyAppWindowId::Main));
        if (window == nullptr || window->getHandle() == nullptr)
        {
            KLS_ERROR("Frame-graph validation could not find the main window for resize");
            if (AUTO_QUIT) requestQuit();
        }
        else
        {
            const int width = m_FrameGraphValidationFrame == 250 ? 1280 : 1600;
            const int height = m_FrameGraphValidationFrame == 250 ? 720 : 900;
            if (!::SetWindowPos(static_cast<HWND>(window->getHandle()), nullptr, 0, 0, width, height,
                SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE))
            {
                KLS_ERROR("Frame-graph validation SetWindowPos failed with error {}", ::GetLastError());
                if (AUTO_QUIT) requestQuit();
            }
            else { KLS_INFO("Frame-graph validation requested window resize to {}x{}", width, height); }
        }
    }
    if (m_FrameGraphValidationFrame == 600)
    {
        if (preparationGraph.isNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE, "KLS Terrain Instance System") ||
            preparationGraph.isNodeEnabled(KLS::core::KLS_RenderPreparationScope::VIEW, "KLS Terrain Visibility and LOD") ||
            getRenderPipeline().isRendererEnabled(KLS::core::KLS_TerrainRenderer::k_Name))
        {
            KLS_ERROR("Render-feature validation ended with a terrain system or renderer still enabled");
            requestQuit();
            return;
        }
        if (m_MultiViewValidationMode && m_MultiViewValidationLevel != nullptr)
        {
            const std::uint32_t churnAdds = m_MultiViewValidationLevel->getEntityChurnAddCount();
            const std::uint32_t churnRemoves = m_MultiViewValidationLevel->getEntityChurnRemoveCount();
            if (churnAdds < 4 || churnRemoves < 4)
            {
                KLS_ERROR("Multi-view lifecycle validation observed only {} entity-batch adds and {} removals; expected at least four of each",
                    churnAdds, churnRemoves);
                requestQuit();
                return;
            }
            KLS_INFO("Multi-view lifecycle validation confirmed {} runtime mesh-entity batch adds and {} removals across feature and level transitions",
                churnAdds, churnRemoves);
        }
        KLS_INFO("Render-feature validation completed all terrain preparation/renderer combinations");
        KLS_INFO("Frame-graph validation run reached its frame limit; requesting normal shutdown");
        m_CompletedFrameGraphValidation = true;
        if (AUTO_QUIT || m_BoundedLifecycleRepeat) requestQuit();
    }
}

bool myApp::onKeyDown(const KLS::core::KLS_Event& e)
{
    switch (e.Keyboard.Key)
    {
    case KLS::core::KLS_KEYCODE::KEY_1:  KLS_INFO("1 pressed; requesting level #1"); getLevelManager()->setNextLevelId(1); break;
    case KLS::core::KLS_KEYCODE::KEY_2:  KLS_INFO("2 pressed; requesting level #2"); getLevelManager()->setNextLevelId(2); break;
    case KLS::core::KLS_KEYCODE::KEY_F6:
    {
        auto& systems = getSystemManager_Entities();
        const bool enable = !systems.isSystemEnabled(KLS::core::KLS_SystemPhase::UPDATE, "HelloWorld Scripts System");
        std::string error;
        if (!systems.requestSystemEnabled(KLS::core::KLS_SystemPhase::UPDATE, "HelloWorld Scripts System", enable, error))
            KLS_ERROR("Could not {} the entity script system: {}", enable ? "enable" : "disable", error);
        else { KLS_INFO("Queued entity script system {} for the next frame boundary", enable ? "enable" : "disable"); }
        break;
    }
    case KLS::core::KLS_KEYCODE::KEY_F7:
    {
        auto& pipeline = getRenderPipeline();
        const bool enable = !pipeline.isRendererEnabled(KLS::core::KLS_OffscreenDemoRenderer::k_Name);
        if (!pipeline.requestRendererEnabled(KLS::core::KLS_OffscreenDemoRenderer::k_Name, enable))
            KLS_WARN("Could not {} the offscreen renderer; it may not be registered or a dependency may be active", enable ? "enable" : "disable");
        else { KLS_INFO("Queued offscreen renderer {} for the next frame boundary", enable ? "enable" : "disable"); }
        break;
    }
    case KLS::core::KLS_KEYCODE::KEY_F8:
    {
        auto& graph = getRenderPreparationGraph();
        const bool enable = !graph.isNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE, "KLS Debug Bounds Preparation");
        std::string error;
        if (!graph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE, "KLS Debug Bounds Preparation", enable, error))
            KLS_ERROR("Could not {} debug-bounds preparation: {}", enable ? "enable" : "disable", error);
        else { KLS_INFO("Queued debug-bounds preparation {} for the next frame boundary", enable ? "enable" : "disable"); }
        break;
    }
    case KLS::core::KLS_KEYCODE::KEY_F9:
    {
        auto& pipeline = getRenderPipeline();
        const bool enable = !pipeline.isRendererEnabled(KLS::core::KLS_DebugBoundsRenderer::k_Name);
        if (!pipeline.requestRendererEnabled(KLS::core::KLS_DebugBoundsRenderer::k_Name, enable))
            KLS_WARN("Could not {} the debug-bounds renderer", enable ? "enable" : "disable");
        else { KLS_INFO("Queued debug-bounds renderer {} for the next frame boundary", enable ? "enable" : "disable"); }
        break;
    }
    case KLS::core::KLS_KEYCODE::KEY_F4:
    {
        auto& graph = getRenderPreparationGraph();
        const bool enable = !graph.isNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE, "KLS Terrain Instance System");
        std::string error;
        if (!graph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE, "KLS Terrain Instance System", enable, error) ||
            !graph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::VIEW, "KLS Terrain Visibility and LOD", enable, error))
            KLS_ERROR("Could not {} terrain preparation: {}", enable ? "enable" : "disable", error);
        else { KLS_INFO("Queued terrain preparation {} for the next frame boundary", enable ? "enable" : "disable"); }
        break;
    }
    case KLS::core::KLS_KEYCODE::KEY_F5:
    {
        auto& pipeline = getRenderPipeline();
        const bool enable = !pipeline.isRendererEnabled(KLS::core::KLS_TerrainRenderer::k_Name);
        if (!pipeline.requestRendererEnabled(KLS::core::KLS_TerrainRenderer::k_Name, enable))
            KLS_ERROR("Could not {} the terrain renderer", enable ? "enable" : "disable");
        else { KLS_INFO("Queued terrain renderer {} for the next frame boundary", enable ? "enable" : "disable"); }
        break;
    }
    }

/*
    switch (static_cast<MyAppWindowId>(e.WindowId))
	{
	case MyAppWindowId::EscapeQuits:
	case MyAppWindowId::Main:
	case MyAppWindowId::Auxiliary:
        switch (e.Keyboard.Key)
        {
        case KLS::core::KLS_KEYCODE::KEY_ESCAPE:
            KLS_INFO("Escape pressed in the EscapeQuits window; requesting application shutdown");
            requestQuit();
            break;
        default:
            break;
        }
        break;
    default:
		break;
    }
*/
	return KLS_Application::onKeyDown(e);
}

void myApp::ImGuiPreFrame(const double& elapsedtime)
{
    // call the base class to setup the imgui environment and prepare for the frame
    KLS_Application::ImGuiPreFrame(elapsedtime);

    static bool showDemo = false;

    // draw a few test imgui windows and controls
    ImGui::SetNextWindowPos(ImVec2(24.0f, 24.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(440.0f, 220.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("KLS AOE - Ease of Use");
    ImGui::TextUnformatted("KLS_AOE application host is running.");
    ImGui::TextUnformatted("This overlay uses KLS input events and the frame-graph renderer API.");
    ImGui::Separator();
    ImGui::Text("Frame time: %.2f ms", elapsedtime);
    ImGui::Checkbox("Show Dear ImGui demo", &showDemo);

    bool verbose = getVerbose();
    if (ImGui::Checkbox("Verbose", &verbose)) setVerbose(verbose);

    ImGui::End();
    if (showDemo) ImGui::ShowDemoWindow(&showDemo);
}
