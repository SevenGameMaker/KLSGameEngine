#include "KLS_AOEApp.h"
#include <KLS_Core/_Include/KLS_EngineCreationParameters.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <filesystem>
#include <memory>

int main()
{
	KLS::core::KLS_EngineCreationParameters params;
	params.m_AssetDirectory = std::filesystem::current_path() / "Assets";
	params.m_ThreadCount = 2;

	auto app = std::make_unique<KLS::aoe::KLS_AOEApp>();
	app->initialize();
	if (!app->create(params) || !app->postCreate()) { KLS_ERROR("Failed to create or post-create the KLS AOE application"); app->cleanup();	return 1; }
	app->run();
	app->cleanup();
	return 0;
}