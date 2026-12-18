#pragma once

#include <KLS_Core/_Include/KLS_Application.h>
#include <filesystem>
#include <array>
#include <vector>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_WindowCreationParameters.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_GPU.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/KLS_Systems/_Include/_KLS_Systems.h>

enum class MyAppWindowId : KLS::core::KLS_WindowId
{
    Main = 1,
};

class myApplication : public KLS::core::KLS_Application
{
private:
	bool m_IsInitialized = false;

protected:
    void onKeyDown(KLS::core::KLS_WindowId windowId, KLS::core::KLS_KEY_CODE keyCode) override;

public:

	virtual void initialize();
	virtual bool create(KLS::core::KLS_EngineCreationParameters& engineParams, void* hostWindow);
	virtual bool postCreate();
	virtual bool cleanup();
    void frame(const double& elapsedtime) override;
};


