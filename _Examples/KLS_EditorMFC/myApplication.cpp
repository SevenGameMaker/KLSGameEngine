#include "pch.h"
#include "myApplication.h"
#include "myLevel.h"
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_EntityRenderData.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshVisibilitySystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshDrawGroupingSystem.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshRenderer.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph_ClearPass.h>
//#include "myApplication_Entity_Systems.h"
//#include "myApplication_Rendering_Systems.h"
#include <KLS_Core/KLS_Renderer/_Include/KLS_OffscreenDemoRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_TerrainRenderer.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_TerrainSystem.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <span>
#include <exception>
#include <vector>
#include <string>

void myApplication::initialize()
{
	KLS::core::KLS_Application::initialize();
}

bool myApplication::create(KLS::core::KLS_EngineCreationParameters& params, void* hostWindow)
{
    // attempt the base class
    KLS_CHECK(KLS::core::KLS_Application::create(params), "KLS_Application::create() failed", false);

    KLS::core::KLS_WindowCreationParameters windowParams;
		windowParams.m_WindowId = 1;
		windowParams.m_Title = L"KLS Editor Host Window";
		windowParams.m_NativeHandle = hostWindow;
	if (createWindow(windowParams) == nullptr) { return false; }

    myLevel* level = new myLevel();
    level->initialize();
    if (!level->create(this, 2, "myLevel"))
    {
        KLS_WARN("Failed to create the level");
        level->cleanup();
        delete(level);
        return false;
    }
    getLevelManager()->addLevel(level, true);

    m_IsInitialized = true;

    return KLS_SUCCESS;
}

bool myApplication::postCreate()
{
    // attempt the base class
    KLS_CHECK(KLS::core::KLS_Application::postCreate(), "KLS_Application::postCreate() failed", false);

    KLS_CHECK(getRenderPipeline().addRenderer(std::make_shared<KLS::core::KLS_OffscreenDemoRenderer>(*getDerivedAssets(), *getDriver())), "Failed to register offscreen demo renderer", false);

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
    auto& preparationGraph = getRenderPreparationGraph();
    if (!preparationGraph.addSystem(std::make_shared<KLS::core::KLS_TerrainInstanceSystem>(this),
        KLS::core::KLS_RenderPreparationScope::SCENE, terrainSystemError) ||
        !preparationGraph.addSystem(std::make_shared<KLS::core::KLS_TerrainVisibilityLodSystem>(),
        KLS::core::KLS_RenderPreparationScope::VIEW, terrainSystemError))
    {
        KLS_ERROR("Could not register terrain preparation: {}", terrainSystemError);
        return false;
    }
    KLS_CHECK(getRenderPipeline().addRenderer(std::make_shared<KLS::core::KLS_TerrainRenderer>(
        *getDerivedAssets(), *getDriver(), terrainShaderGpuAssetId, terrainShaderAssetId)),
        "Failed to register terrain renderer", false);
    if (!preparationGraph.validate(terrainSystemError))
    {
        KLS_ERROR("Render-preparation graph is invalid after adding terrain: {}", terrainSystemError);
        return false;
    }

    return KLS_SUCCESS;
}

bool myApplication::cleanup()
{
    m_IsInitialized = false;
	return KLS::core::KLS_Application::cleanup();
}

void myApplication::frame(const double& elapsedtime)
{
    KLS::core::KLS_Application::frame(elapsedtime);
}

void myApplication::onKeyDown(KLS::core::KLS_WindowId windowId, KLS::core::KLS_KEY_CODE keyCode)
{
    switch (keyCode)
    {
    case KLS::core::KLS_KEY_CODE::KEY_1:  KLS_INFO("1 pressed; requesting level #1"); getLevelManager()->setNextLevelId(1); break;
    case KLS::core::KLS_KEY_CODE::KEY_2:  KLS_INFO("2 pressed; requesting level #2"); getLevelManager()->setNextLevelId(2); break;
    case KLS::core::KLS_KEY_CODE::F4:
    {
        auto& graph = getRenderPreparationGraph();
        const bool enable = !graph.isNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE, "KLS Terrain Instance System");
        std::string error;
        if (!graph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::SCENE, "KLS Terrain Instance System", enable, error) ||
            !graph.requestNodeEnabled(KLS::core::KLS_RenderPreparationScope::VIEW, "KLS Terrain Visibility and LOD", enable, error))
            KLS_ERROR("Could not {} terrain preparation: {}", enable ? "enable" : "disable", error);
        break;
    }
    case KLS::core::KLS_KEY_CODE::F5:
    {
        auto& pipeline = getRenderPipeline();
        const bool enable = !pipeline.isRendererEnabled(KLS::core::KLS_TerrainRenderer::k_Name);
        if (!pipeline.requestRendererEnabled(KLS::core::KLS_TerrainRenderer::k_Name, enable))
            KLS_ERROR("Could not {} terrain renderer", enable ? "enable" : "disable");
        break;
    }
    }

    switch (static_cast<MyAppWindowId>(windowId))
    {
    case MyAppWindowId::Main:
        switch (keyCode)
        {
        case KLS::core::KLS_KEY_CODE::ESCAPE:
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
}
