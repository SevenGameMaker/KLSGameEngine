#include "Level_MainMenu.h"
#include "KLS_AOE_IDs.h"

#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/KLS_Editor/_Include/KLS_Editor_IDs.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include <filesystem>
#include <array>

namespace KLS
{
    namespace core
    {
        bool Level_MainMenu::create(KLS_Application* app, int id, std::string name)
        {
            KLS_CHECK(KLS_Level::create(app, id, std::move(name)), "Failed to create base level class", KLS_FAILURE);
            if (!createEntities()) return false;
            return KLS_SUCCESS;
        }

        void Level_MainMenu::ImGuiPreFrame(const double& elapsedtime)
        {
            KLS_Level::ImGuiPreFrame(elapsedtime);

            ImGuiViewport* pViewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(pViewport->WorkPos);
            ImGui::SetNextWindowSize(pViewport->WorkSize);
            ImGui::SetNextWindowViewport(pViewport->ID);

            ImGuiWindowFlags windowFlags =
                ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
                ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
                ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;

            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

            std::string name = std::string(getName());
            std::string dockspaceName = name + std::string("MainDockSpace");
            ImGui::Begin(dockspaceName.c_str(), nullptr, windowFlags);
            ImGui::PopStyleVar(3);
            ImGuiID dockspaceId = ImGui::GetID(dockspaceName.c_str());
            ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);

            ImGui::Begin((name + " Main Menu").c_str());

            if (ImGui::Button("Game", ImVec2(200, 50)))
            {
                getApplication()->getLevelManager()->setNextLevelId(KLS_ID_GAME);
            }
            if (ImGui::Button("Editor", ImVec2(200, 50)))
            {
                getApplication()->getLevelManager()->setNextLevelId(KLS_ID_EDITOR);
            }

            ImGui::Separator();

            if (ImGui::Button("Run Foundation Tests", ImVec2(200, 50)))
            {
                KLS_INFO("Main Menu: Switching to Foundation Test Level...");
                getApplication()->getLevelManager()->setNextLevelId(KLS_ID_TEST_FOUNDATION);
            }

            ImGui::Separator();

            if (ImGui::Button("Quit Game", ImVec2(200, 50)))
            {
                getApplication()->requestQuit();
            }

            ImGui::End();
            ImGui::End();
        }

        bool Level_MainMenu::onEvent(const KLS_Event& event)        { return KLS::core::KLS_Level::onEvent(event); }
        bool Level_MainMenu::onLMousePressed(const KLS_Event& e)    { return KLS::core::KLS_Level::onLMousePressed(e); }
        bool Level_MainMenu::onMMousePressed(const KLS_Event& e)    { return KLS::core::KLS_Level::onMMousePressed(e); }
        bool Level_MainMenu::onRMousePressed(const KLS_Event& e)    { return KLS::core::KLS_Level::onRMousePressed(e); }
        bool Level_MainMenu::onLMouseReleased(const KLS_Event& e)   { return KLS::core::KLS_Level::onLMouseReleased(e); }
        bool Level_MainMenu::onMMouseReleased(const KLS_Event& e)   { return KLS::core::KLS_Level::onMMouseReleased(e); }
        bool Level_MainMenu::onRMouseReleased(const KLS_Event& e)   { return KLS::core::KLS_Level::onRMouseReleased(e); }
        bool Level_MainMenu::onMouseMoved(const KLS_Event& e)       { return KLS::core::KLS_Level::onMouseMoved(e); }
        bool Level_MainMenu::onMouseWheel(const KLS_Event& e)       { return KLS::core::KLS_Level::onMouseWheel(e); }
        bool Level_MainMenu::onEventKeyboard(const KLS_Event& e)    { return KLS::core::KLS_Level::onEventKeyboard(e); }
        bool Level_MainMenu::onKeyDown(const KLS_Event& e)          { return KLS::core::KLS_Level::onKeyDown(e); }
        bool Level_MainMenu::onKeyUp(const KLS_Event& e)            { return KLS::core::KLS_Level::onKeyUp(e); }

        bool Level_MainMenu::createEntities()
        {
            createStack(30);
            return true;
        }

        bool Level_MainMenu::createStack(int size)
        {
            if (size <= 0) { KLS_WARN("stack size '{}'", size); return false; }

            std::filesystem::path m_AssetDirectory = std::filesystem::current_path() / "Assets";
            KLS::core::KLS_AssetId sampleMaterialId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, m_AssetDirectory / "Materials" / "HelloWorld.kmat");
            KLS::core::KLS_AssetId alternateMaterialId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, m_AssetDirectory / "Materials" / "AlternateMaterial.kmat");
            KLS::core::KLS_AssetId hut5meshId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "hut5.obj");
            KLS::core::KLS_AssetId hut7meshId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "hut7.obj");
            KLS::core::KLS_AssetId coneMeshId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "cone.obj");
            KLS::core::KLS_AssetId sphereMeshId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "sphere.obj");
            const std::array<KLS::core::KLS_AssetId, 4> meshAssets = { hut5meshId, hut7meshId, coneMeshId, sphereMeshId };
            const std::array<float, 4> meshBaseScales = { 1.0f, 0.5f, 12.0f, 24.0f };

            KLS::core::KLSC_Mesh meshComponent;
            KLS::core::KLSC_Transform transform;

            const int count = static_cast<int>(size);
            for (auto x = 0; x < count; x++)
            {
                for (auto y = 0; y < count; y++)
                {
                    for (auto z = 0; z < count; z++)
                    {
                        meshComponent.m_MaterialAsset = ((x + y + z) % 2 == 0) ? sampleMaterialId : alternateMaterialId;
                        const std::size_t meshVariant = static_cast<std::size_t>((x + (2 * y) + (3 * z)) % meshAssets.size());
                        const bool fullScale = ((x + (2 * y) + (3 * z)) % 2) == 0;
                        const float scale = meshBaseScales[meshVariant] * (fullScale ? 1.0f : 0.5f);
                        std::string name = "profile_" + std::to_string(x) + "_" + std::to_string(y) + "_" + std::to_string(z);
                        auto* world = getECSWorld();
                        auto entity2 = world != nullptr ? world->createEntity(name) : KLS_Entity{};

                        meshComponent.m_MeshAsset = meshAssets[meshVariant];
                        transform.m_Translation = { static_cast<float>(x) * 70.0f, static_cast<float>(y) * 70.0f, static_cast<float>(z) * 70.0f };
                        transform.m_Scale = { scale, scale, scale };
                        world->setComponent(entity2, transform);
                        world->setComponent(entity2, meshComponent);
                    }
                }
            }

            return KLS_SUCCESS;
        }
    } // namespace core
} // namespace KLS