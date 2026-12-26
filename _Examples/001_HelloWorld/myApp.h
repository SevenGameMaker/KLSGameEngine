#pragma once

#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/KLS_Systems/_Include/_KLS_Systems.h>

#include <cstdint>
#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>

namespace KLS::core { class myLevel; }

enum class MyAppWindowId : KLS::core::KLS_WindowId
{
    Main = 1,
    EscapeQuits,
    Auxiliary
};

class myApp : public KLS::core::KLS_Application
{
private:
    std::shared_ptr<class HelloWorldFrameCounterSystem> m_FrameCounter;
    bool m_FrameGraphValidationMode = false;
    bool m_MultiViewValidationMode = false;
    bool m_SplitViewValidationMode = false;
    std::array<KLS::core::KLS_ViewId, 3> m_ValidationViewIds{};
    KLS::core::myLevel* m_MultiViewValidationLevel = nullptr;
    std::uint32_t m_FrameGraphValidationFrame = 0;
    bool m_PerformanceProfileMode = false;
    bool m_CompletedFrameGraphValidation = false;
    bool m_BoundedLifecycleRepeat = false;
    bool m_PerformanceEntityChurn = false;
    std::uint32_t m_PerformanceProfileFrame = 0;
    std::uint32_t m_PerformanceProfileMeshGrid = 2;
    bool m_PerformanceProfileOverviewView = false;
    std::filesystem::path m_SaveLevelFile;
    std::filesystem::path m_LoadLevelFile;

public:
    myApp();
    virtual ~myApp();
    virtual void initialize();
    virtual bool create(KLS::core::KLS_EngineCreationParameters& params);
    bool registerSystems(KLS::core::KLS_SystemRegistrar& registrar, std::string& error) override;
    virtual bool postCreate();
    virtual bool cleanup();
    virtual void frame(const double& elapsedtime);
    virtual void postFrame(const double& elapsedtime) override;

    virtual void ImGuiPreFrame(const double& elapsedtime);

    bool completedFrameGraphValidation() const noexcept { return m_CompletedFrameGraphValidation; }
    void enableBoundedLifecycleRepeat() noexcept { m_BoundedLifecycleRepeat = true; }
    void enableFrameGraphValidationMode() noexcept { m_FrameGraphValidationMode = true; }
    void enableMultiViewValidationMode() noexcept { m_MultiViewValidationMode = true; m_FrameGraphValidationMode = true; }
    void enableSplitViewValidationMode() noexcept { m_MultiViewValidationMode = true; m_SplitViewValidationMode = true; m_FrameGraphValidationMode = true; }
    void enablePerformanceProfileMode(std::uint32_t meshGridSize, bool overviewView, bool entityChurn) noexcept
    {
        m_PerformanceProfileMode = true;
        setVerbose(true);
        m_PerformanceProfileMeshGrid = meshGridSize;
        m_PerformanceProfileOverviewView = overviewView;
        m_PerformanceEntityChurn = entityChurn;
    }
    void configureLevelPersistence(std::filesystem::path savePath, std::filesystem::path loadPath)
    {
        m_SaveLevelFile = std::move(savePath);
        m_LoadLevelFile = std::move(loadPath);
    }

protected:
    virtual bool onKeyDown(const KLS::core::KLS_Event& e) override;
};
