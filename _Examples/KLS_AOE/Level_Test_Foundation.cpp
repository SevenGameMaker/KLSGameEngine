#include "Level_Test_Foundation.h"
#include "KLS_AOE_IDs.h"
#include "KLS_Level_Game_Types.h" 

#include "tests.h"

#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>

#include <cmath>
#include <filesystem>

namespace KLS
{
    namespace core
    {
        static constexpr KLS::core::KLS_ViewId k_TestViewId = 1;

        Level_Test_Foundation::Level_Test_Foundation() {}
        Level_Test_Foundation::~Level_Test_Foundation() { cleanup(); }

        bool Level_Test_Foundation::create(KLS_Application* app, int id, std::string name)
        {
            if (!KLS_Level::create(app, id, std::move(name))) return false;

            std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";
            m_TestMeshAsset = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "sphere.obj");
            m_TestMaterialAsset = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, assetDir / "Materials" / "HelloWorld.kmat");

            if (!m_TestMeshAsset.isValid() || !m_TestMaterialAsset.isValid())
            {
                KLS_ERROR("Level_Test_Foundation: failed to load test mesh or material");
                return KLS_FAILURE;
            }

            if (!createCamera()) return KLS_FAILURE;
            spawnDebugMarkers();

            // Register all tests
            RegisterTest("Foundation Test 1", KLS_AOE_Test::RunTest1, KLS_AOE_Test::CleanupTest1);
            RegisterTest("Foundation Test 2", KLS_AOE_Test::RunTest2, KLS_AOE_Test::CleanupTest2);
            RegisterTest("Foundation Test 3 (BVH)", KLS_AOE_Test::RunTest3, KLS_AOE_Test::CleanupTest3);
            RegisterTest("Foundation Test 4 (Mods)", KLS_AOE_Test::RunTest4, KLS_AOE_Test::CleanupTest4);
            RegisterTest("Foundation Test 5 (Stream)", KLS_AOE_Test::RunTest5, KLS_AOE_Test::CleanupTest5);
            RegisterTest("Phase 12: Performance", KLS_AOE_Test::RunTest_Performance, KLS_AOE_Test::CleanupTest_Performance);
            RegisterTest("Foundation Test 6 (Gameplay)", KLS_AOE_Test::RunTest6, KLS_AOE_Test::CleanupTest6);
            return true;
        }

        void Level_Test_Foundation::RegisterTest(const std::string& name, TestFunc runFunc, TestFunc cleanupFunc)
        {
            m_Tests.push_back({ name, runFunc, cleanupFunc });
        }

        void Level_Test_Foundation::CleanupActiveTest()
        {
            if (m_ActiveTestIndex != -1 && m_Tests[m_ActiveTestIndex].m_Cleanup)
            {
                m_Tests[m_ActiveTestIndex].m_Cleanup(this);
            }
            m_ActiveTestIndex = -1;
        }

        void Level_Test_Foundation::SwitchToTest(int newIndex)
        {
            if (newIndex < 0 || newIndex >= static_cast<int>(m_Tests.size()))
                return;

			// 0.  remember the current test index for cleanup
            int previousTestIndex = m_ActiveTestIndex;

            // 1. Clean up the currently active test if one exists
            CleanupActiveTest();

            // 2. Set the new active test
            m_ActiveTestIndex = newIndex;

            // 3. Clean up the new test before running (double safety for re-runs)
            if (previousTestIndex == m_ActiveTestIndex && m_Tests[m_ActiveTestIndex].m_Cleanup) { m_Tests[m_ActiveTestIndex].m_Cleanup(this); }

            // 4. Run the new test
            if (m_Tests[m_ActiveTestIndex].m_Run) { m_Tests[m_ActiveTestIndex].m_Run(this); }
        }

        void Level_Test_Foundation::load()
        {
            KLS_Level::load();
        }

        void Level_Test_Foundation::unload()
        {
            KLS_INFO("Level_Test_Foundation: Level unloading.");
            CleanupActiveTest();
            KLS_Level::unload();
        }

        bool Level_Test_Foundation::createCamera()
        {
            auto* world = getECSWorld();
            if (!world || !world->isInitialized()) return KLS_FAILURE;

            const std::string entityName = "test_camera_main";
            KLS_Entity entity = world->createEntity(entityName);
            if (!entity.isValid()) return KLS_FAILURE;

            KLSC_Transform transform;
            transform.m_Translation = { 100.0f, 50.0f, 150.0f };
            transform.m_Scale = { 1.0f, 1.0f, 1.0f };

            const float yaw = 0.0f;
            const float pitch = -0.6f;
            const float cy = std::cos(yaw * 0.5f), sy = std::sin(yaw * 0.5f);
            const float cp = std::cos(pitch * 0.5f), sp = std::sin(pitch * 0.5f);
            transform.m_Rotation = { cy * sp, -sy * cp, sy * sp, cy * cp };

            KLSC_Camera camera;
            camera.m_VerticalFovRadians = 0.785398163f;
            camera.m_NearPlane = 0.1f;
            camera.m_FarPlane = 2000.0f;
            camera.m_Enabled = 1;

            KLSC_CameraControl_FreeMove control;
            control.m_Enabled = 1;
            control.m_Yaw = yaw;
            control.m_Pitch = pitch;
            control.m_MouseSensitivity = 0.0025f;
            control.m_MoveSpeed = 40.0f;
            control.m_FastMoveSpeed = 160.0f;

            if (!world->setComponent(entity, transform) ||
                !world->setComponent(entity, camera) ||
                !world->setComponent(entity, control))
            {
                world->destroyEntity(entity);
                return KLS_FAILURE;
            }

            if (getApplication())
                getApplication()->setActiveCameraForView(k_TestViewId, entity);

            return true;
        }

        void Level_Test_Foundation::spawnDebugMarkers()
        {
            auto* world = getECSWorld();
            if (!world) return;

            for (int x = 90; x <= 110; x += 10)
            {
                for (int z = 90; z <= 110; z += 10)
                {
                    std::string markerName = "test_marker_" + std::to_string(x) + "_" + std::to_string(z);
                    KLS_Entity marker = world->createEntity(markerName);

                    if (marker.isValid())
                    {
                        KLSC_Transform transform;
                        transform.m_Translation = { static_cast<float>(x), 0.0f, static_cast<float>(z) };
                        transform.m_Scale = { 2.0f, 2.0f, 2.0f };

                        KLSC_Mesh mesh;
                        mesh.m_MeshAsset = m_TestMeshAsset;
                        mesh.m_MaterialAsset = m_TestMaterialAsset;

                        world->setComponent(marker, transform);
                        world->setComponent(marker, mesh);
                    }
                }
            }
        }

        void Level_Test_Foundation::ImGuiPreFrame(const double& elapsedtime)
        {
            KLS_Level::ImGuiPreFrame(elapsedtime);

            ImGui::Begin("Foundation Test Selector");

            if (ImGui::Button("Return to Main Menu"))
            {
                CleanupActiveTest();
                getApplication()->getLevelManager()->setNextLevelId(KLS_ID_MAINMENU);
            }
            ImGui::Separator();

            ImGui::Text("Available Tests:");

            for (int i = 0; i < static_cast<int>(m_Tests.size()); ++i)
            {
                bool isActive = (i == m_ActiveTestIndex);
                if (isActive) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.6f, 0.2f, 1.0f));

                if (ImGui::Button(m_Tests[i].m_Name.c_str()))
                {
                    SwitchToTest(i);
                }

                if (isActive) ImGui::PopStyleColor();
            }

            ImGui::End();
        }

        bool Level_Test_Foundation::onKeyDown(const KLS_Event& e)
        {
            if (e.Keyboard.Key == KLS::core::KLS_KEYCODE::KEY_ESCAPE)
            {
                CleanupActiveTest();
                getApplication()->getLevelManager()->setNextLevelId(KLS_ID_MAINMENU);
                return true;
            }
            return KLS_Level::onKeyDown(e);
        }
    }
}