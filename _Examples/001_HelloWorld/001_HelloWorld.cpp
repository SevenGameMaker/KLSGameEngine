// 001_HelloWorld.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include "myApp.h"
#include <KLS_Core/_Include/KLS_EngineCreationParameters.h>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string_view>
#include <system_error>
#include <utility>

constexpr std::uint32_t k_MaxPerformanceMeshGrid = 20;
int main(int argc, char** argv)
{
	KLS::core::KLS_EngineCreationParameters params;
	params.m_AssetDirectory = std::filesystem::current_path() / "Assets";
	bool frameGraphValidationMode = false;
	bool multiViewValidationMode = false;
	bool splitViewValidationMode = false;
	bool performanceProfileMode = false;
	bool performanceProfileExplicitlyRequested = false;
	bool performanceEntityChurn = false;
	bool disableFrustumCulling = false;
	bool performanceProfileOverviewView = false;
	std::filesystem::path saveLevelFile;
	std::filesystem::path loadLevelFile;
	std::uint32_t framesInFlight = 3;
	std::uint32_t performanceMeshGrid = k_MaxPerformanceMeshGrid;
	std::uint32_t lifecycleRepeatCount = 1;
	for (int index = 1; index < argc; ++index)
	{
		if (std::string_view(argv[index]) == "--framegraph-validation") { frameGraphValidationMode = true; }
		else if (std::string_view(argv[index]) == "--multi-view-validation") { multiViewValidationMode = true; }
		else if (std::string_view(argv[index]) == "--split-view-validation") { splitViewValidationMode = true; }
		else if (std::string_view(argv[index]) == "--lifecycle-repeat")
		{
			if (index + 1 >= argc)
			{
				std::cerr << "--lifecycle-repeat requires an integer from 2 through 5\n";
				return 2;
			}
			const std::string_view value(argv[++index]);
			const auto parsed = std::from_chars(value.data(), value.data() + value.size(), lifecycleRepeatCount);
			if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || lifecycleRepeatCount < 2 || lifecycleRepeatCount > 5)
			{
				std::cerr << "--lifecycle-repeat requires an integer from 2 through 5\n";
				return 2;
			}
		}
		else if (std::string_view(argv[index]) == "--performance-profile") { performanceProfileMode = true; performanceProfileExplicitlyRequested = true; }
		else if (std::string_view(argv[index]) == "--no-culling") { disableFrustumCulling = true; }
		else if (std::string_view(argv[index]) == "--entity-churn") { performanceEntityChurn = true; performanceProfileMode = true; performanceProfileExplicitlyRequested = true; }
		else if (std::string_view(argv[index]) == "--profile-view")
		{
			if (index + 1 >= argc)
			{
				std::cerr << "--profile-view requires corner or overview\n";
				return 2;
			}
			const std::string_view value(argv[++index]);
			if (value == "corner") { performanceProfileOverviewView = false; }
			else if (value == "overview") { performanceProfileOverviewView = true; }
			else
			{
				std::cerr << "--profile-view requires corner or overview\n";
				return 2;
			}
			performanceProfileMode = true;
			performanceProfileExplicitlyRequested = true;
		}
		else if (std::string_view(argv[index]) == "--frames-in-flight")
		{
			if (index + 1 >= argc)
			{
				std::cerr << "--frames-in-flight requires an integer from 1 through 3\n";
				return 2;
			}
			const std::string_view value(argv[++index]);
			const auto parsed = std::from_chars(value.data(), value.data() + value.size(), framesInFlight);
			if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || framesInFlight == 0 || framesInFlight > 3)
			{
				std::cerr << "--frames-in-flight requires an integer from 1 through 3\n";
				return 2;
			}
		}
		else if (std::string_view(argv[index]) == "--present-mode")
		{
			if (index + 1 >= argc)
			{
				std::cerr << "--present-mode requires fifo, mailbox, or immediate\n";
				return 2;
			}
			const std::string_view value(argv[++index]);
			if (value == "fifo") { params.m_PresentMode = KLS::core::KLS_PRESENT_MODE::KLS_FIFO; }
			else if (value == "mailbox") { params.m_PresentMode = KLS::core::KLS_PRESENT_MODE::KLS_MAILBOX; }
			else if (value == "immediate") { params.m_PresentMode = KLS::core::KLS_PRESENT_MODE::KLS_IMMEDIATE; }
			else
			{
				std::cerr << "--present-mode requires fifo, mailbox, or immediate\n";
				return 2;
			}
		}
		else if (std::string_view(argv[index]) == "--project-file")
		{
			if (index + 1 >= argc || std::string_view(argv[index + 1]).starts_with("--"))
			{
				std::cerr << "--project-file requires a .klsproj path\n";
				return 2;
			}
			params.m_ProjectFile = std::filesystem::path(argv[++index]);
		}
		else if (std::string_view(argv[index]) == "--save-level")
		{
			if (index + 1 >= argc || std::string_view(argv[index + 1]).starts_with("--"))
			{
				std::cerr << "--save-level requires a .klslevel path\n";
				return 2;
			}
			saveLevelFile = std::filesystem::path(argv[++index]);
		}
		else if (std::string_view(argv[index]) == "--load-level")
		{
			if (index + 1 >= argc || std::string_view(argv[index + 1]).starts_with("--"))
			{
				std::cerr << "--load-level requires a .klslevel path\n";
				return 2;
			}
			loadLevelFile = std::filesystem::path(argv[++index]);
		}
		else if (std::string_view(argv[index]) == "--mesh-grid")
		{
			if (index + 1 >= argc)
			{
				std::cerr << "--mesh-grid requires an integer from 1 through " << k_MaxPerformanceMeshGrid << '\n';
				return 2;
			}
			const std::string_view value(argv[++index]);
			const auto parsed = std::from_chars(value.data(), value.data() + value.size(), performanceMeshGrid);
			if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || performanceMeshGrid == 0 || performanceMeshGrid > k_MaxPerformanceMeshGrid)
			{
				std::cerr << "--mesh-grid requires an integer from 1 through " << k_MaxPerformanceMeshGrid << '\n';
				return 2;
			}
			performanceProfileMode = true;
			performanceProfileExplicitlyRequested = true;
		}
	}
	if ((frameGraphValidationMode || multiViewValidationMode || splitViewValidationMode) && performanceProfileExplicitlyRequested)
	{
		std::cerr << "Choose a validation mode or --performance-profile, not both\n";
		return 2;
	}
	if (lifecycleRepeatCount > 1 && !multiViewValidationMode && !splitViewValidationMode)
	{
		std::cerr << "--lifecycle-repeat requires --multi-view-validation or --split-view-validation\n";
		return 2;
	}
	if ((!saveLevelFile.empty() || !loadLevelFile.empty()) && (frameGraphValidationMode || multiViewValidationMode || splitViewValidationMode))
	{
		std::cerr << "Level save/load options cannot be combined with validation modes\n";
		return 2;
	}
	if (frameGraphValidationMode || multiViewValidationMode || splitViewValidationMode) { performanceProfileMode = false; }
	if (disableFrustumCulling && !performanceProfileMode)
	{
		std::cerr << "--no-culling requires --performance-profile\n";
		return 2;
	}
	params.m_EnableFrustumCulling = !disableFrustumCulling;
	params.m_FramesInFlight = framesInFlight;

	for (std::uint32_t cycle = 0; cycle < lifecycleRepeatCount; ++cycle)
	{
		std::unique_ptr<myApp> app = std::make_unique<myApp>();
		app->initialize();
		if (!saveLevelFile.empty() || !loadLevelFile.empty())
			app->configureLevelPersistence(saveLevelFile, loadLevelFile);
		if (frameGraphValidationMode) { app->enableFrameGraphValidationMode(); }
		if (multiViewValidationMode) { app->enableMultiViewValidationMode(); }
		if (splitViewValidationMode) { app->enableSplitViewValidationMode(); }
		if (lifecycleRepeatCount > 1) { app->enableBoundedLifecycleRepeat(); }
		if (performanceProfileMode) { app->enablePerformanceProfileMode(performanceMeshGrid, performanceProfileOverviewView, performanceEntityChurn); }
		std::cout << "Application lifecycle validation cycle " << (cycle + 1) << "/" << lifecycleRepeatCount << " starting\n";
		const bool created = app->create(params);
		const bool started = created && app->postCreate();
		if (started) { app->run(); }
		const bool completed = started &&
			(!(frameGraphValidationMode || multiViewValidationMode || splitViewValidationMode) || app->completedFrameGraphValidation());
		app->cleanup();
		app.reset();
		if (!completed)
		{
			std::cerr << "Application lifecycle validation cycle " << (cycle + 1) << " did not complete successfully\n";
			return 1;
		}
		std::cout << "Application lifecycle validation cycle " << (cycle + 1) << "/" << lifecycleRepeatCount << " completed\n";
	}
	return 0;
}

