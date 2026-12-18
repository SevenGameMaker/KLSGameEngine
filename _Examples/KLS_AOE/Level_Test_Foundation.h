#pragma once

#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <string>
#include <vector>
#include <functional>

namespace KLS
{
    namespace core
    {
        using TestFunc = std::function<void(KLS::core::KLS_Level*)>;

        struct TestEntry
        {
            std::string m_Name;
            TestFunc m_Run;
            TestFunc m_Cleanup;
        };

        class Level_Test_Foundation : public KLS_Level
        {
        public:
            Level_Test_Foundation();
            ~Level_Test_Foundation() override;

            bool create(KLS_Application* app, int id, std::string name) override;
            void load() override;
            void unload() override;
            void ImGuiPreFrame(const double& elapsedtime) override;

            bool onKeyDown(const KLS_Event& e) override;

            void RegisterTest(const std::string& name, TestFunc runFunc, TestFunc cleanupFunc);

        private:
            bool createCamera();
            void spawnDebugMarkers();

            void SwitchToTest(int newIndex);
            void CleanupActiveTest();

            KLS::core::KLS_AssetId m_TestMeshAsset;
            KLS::core::KLS_AssetId m_TestMaterialAsset;

            std::vector<TestEntry> m_Tests;
            int m_ActiveTestIndex = -1;
        };
    }
}