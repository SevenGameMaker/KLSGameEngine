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

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		int windowId = 0;

		bool KLS_Application::onEvent(const KLS_Event& event)
		{
			m_CameraViewService.handleInputEvent(*this, event);
			auto level = m_LevelManager ? m_LevelManager->getActiveLevel() : nullptr;
			if (level && level->onEvent(event)) return KLS_SUCCESS;

			return KLS_EventHandler::onEvent(event);
		}

		bool KLS_Application::onEventMouse(const KLS_Event& e)
		{
			if (getImGui()) getImGui()->feedInput(e);
			return KLS_EventHandler::onEventMouse(e);
		}

		bool KLS_Application::onLMousePressed(const KLS_Event& e)
		{
			return KLS_EventHandler::onLMousePressed(e);
		}

		bool KLS_Application::onMMousePressed(const KLS_Event& e)
		{
			return KLS_EventHandler::onMMousePressed(e);
		}

		bool KLS_Application::onRMousePressed(const KLS_Event& e)
		{
			return KLS_EventHandler::onRMousePressed(e);
		}

		bool KLS_Application::onLMouseReleased(const KLS_Event& e)
		{
			return KLS_EventHandler::onLMouseReleased(e);
		}

		bool KLS_Application::onMMouseReleased(const KLS_Event& e)
		{
			return KLS_EventHandler::onMMouseReleased(e);
		}

		bool KLS_Application::onRMouseReleased(const KLS_Event& e)
		{
			return KLS_EventHandler::onRMouseReleased(e);
		}

		bool KLS_Application::onMouseMoved(const KLS_Event& e)
		{
			return KLS_EventHandler::onMouseMoved(e);
		}

		bool KLS_Application::onMouseWheel(const KLS_Event& e)
		{
			return KLS_EventHandler::onMouseWheel(e);
		}

		bool KLS_Application::onEventKeyboard(const KLS_Event& e)
		{
			if (getImGui()) getImGui()->feedInput(e);
			return KLS_EventHandler::onEventKeyboard(e);
		}

		bool KLS_Application::onTextInput(const KLS_Event& e)
		{
			if (getImGui()) getImGui()->feedInput(e);
			return KLS_EventHandler::onTextInput(e);
		}

		bool KLS_Application::onKeyDown(const KLS_Event& e)
		{
			return KLS_EventHandler::onKeyDown(e);
		}

		bool KLS_Application::onKeyUp(const KLS_Event& e)
		{
			return KLS_EventHandler::onKeyUp(e);
		}

		bool KLS_Application::onSystemWindowSized(const KLS_Event& e)
		{
			return KLS_EventHandler::onSystemWindowSized(e);
		}

		bool KLS_Application::onSystemWindowFocused(const KLS_Event& e)
		{
			if (getImGui()) getImGui()->feedInput(e);
			return KLS_EventHandler::onSystemWindowFocused(e);
		}
		
		bool KLS_Application::onSystemClose(const KLS_Event& e)
		{
			return KLS_EventHandler::onSystemClose(e);
		}




	} // end core
} // end KLS





