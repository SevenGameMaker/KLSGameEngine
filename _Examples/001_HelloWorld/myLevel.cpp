#include "myLevel.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Script_CPU.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include <array>
#include <atomic>
#include <memory>
#include <utility>

namespace KLS
{
    namespace core
    {
		bool myLevel::createEntities()
		{
            if (!createStack())
            {
                KLS_ERROR("Failed to create sample scene entities and components");
                return false;
            }
			return true;
		}

        bool myLevel::createStack()
        {
            // temporary identifiers
            std::filesystem::path m_AssetDirectory = std::filesystem::current_path() / "Assets";
            KLS::core::KLS_AssetId sampleMaterialId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, m_AssetDirectory / "Materials" / "HelloWorld.kmat");
            KLS::core::KLS_AssetId alternateMaterialId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, m_AssetDirectory / "Materials" / "AlternateMaterial.kmat");
            KLS::core::KLS_AssetId hut5meshId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "hut5.obj");
            KLS::core::KLS_AssetId hut7meshId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "hut7.obj");
            KLS::core::KLS_AssetId coneMeshId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "cone.obj");
            KLS::core::KLS_AssetId sphereMeshId = getApplication()->getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "sphere.obj");
            const std::array<KLS::core::KLS_AssetId, 4> meshAssets = { hut5meshId, hut7meshId, coneMeshId, sphereMeshId };
            const std::array<float, 4> meshBaseScales = { 1.0f, 0.5f, 12.0f, 24.0f };
            if (!sampleMaterialId.isValid() || !alternateMaterialId.isValid() ||
                !hut5meshId.isValid() || !hut7meshId.isValid() || !coneMeshId.isValid() || !sphereMeshId.isValid())
            {
                KLS_ERROR("Performance scene is missing one or more mesh or material assets");
                return false;
            }
            m_EntityChurnMeshAssets = meshAssets;
            m_EntityChurnMaterial = sampleMaterialId;
            m_ActiveEntityChurnBatch.reserve(128);

            KLS::core::KLSC_Mesh meshComponent;
            KLS::core::KLSC_Transform transform;
            KLS::core::KLSC_Rotate rotateComponent;
            KLS::core::KLS_Entity scriptedEntity{};

            const int count = static_cast<int>(m_MeshGridSize);
            std::uint64_t createdMeshes = 0;
            std::array<std::uint64_t, 4> createdMeshVariants{};
            for (auto x = 0; x < count; x++)
            {
                for (auto y = 0; y < count; y++)
                {
                    for (auto z = 0; z < count; z++)
                    {
                        meshComponent.m_MaterialAsset = ((x + y + z) % 2 == 0) ? sampleMaterialId : alternateMaterialId;
                        const std::size_t meshVariant = static_cast<std::size_t>((x + (2 * y) + (3 * z)) % meshAssets.size());
                        ++createdMeshVariants[meshVariant];
                        const bool fullScale = ((x + (2 * y) + (3 * z)) % 2) == 0;
                        const float scale = meshBaseScales[meshVariant] * (fullScale ? 1.0f : 0.5f);
                        std::string name = "profile_" + std::to_string(x) + "_" + std::to_string(y) + "_" + std::to_string(z);
                        auto* world = getECSWorld();
                        auto entity2 = world != nullptr ? world->createEntity(name) : KLS_Entity{};
                        if (!entity2.isValid())
                        {
                            KLS_ERROR("Failed to create sample mesh entity '{}'", name);
                            return false;
                        }
                        ++createdMeshes;
                        if (x == 0 && y == 0 && z == 0) scriptedEntity = entity2;
                        meshComponent.m_MeshAsset = meshAssets[meshVariant];
                        transform.m_Translation = { static_cast<float>(x) * 70.0f, static_cast<float>(y) * 70.0f, static_cast<float>(z) * 70.0f };
                        transform.m_Scale = { scale, scale, scale };
                        if (!world->setComponent(entity2, transform) || !world->setComponent(entity2, meshComponent))
                        {
                            KLS_ERROR("Failed to assign transform or mesh component to sample entity '{}'", name);
                            return false;
                        }
                        if (x == 0 && y == 0 && z == 0 && !world->setComponent(entity2, KLSC_HelloWorldMetadata{}))
                        {
                            KLS_ERROR("Failed to assign reflected HelloWorld metadata to sample entity");
                            return false;
                        }
                        // Keep benchmark transforms fixed so repeated culling runs see identical bounds.
                        if (!m_PerformanceProfileMode && !world->setComponent(entity2, rotateComponent))
                        {
                            KLS_ERROR("Failed to assign rotation component to sample entity '{}'", name);
                            return false;
                        }
                    }
                }
            }

            const KLS_AssetId terrainHeightmapId = getApplication()->getAssetManager()->getPersistentAssetId(
                KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, m_AssetDirectory / "Textures" / "stone1.jpg");
            const KLS_Entity terrainEntity = getECSWorld()->createEntity("Sample Terrain");
            KLSC_Transform terrainTransform;
            terrainTransform.m_Translation = { -128.0f, 0.0f, -128.0f };
            KLSC_Terrain terrainComponent;
            terrainComponent.m_HeightmapAsset = terrainHeightmapId;
            terrainComponent.m_MaterialAsset = sampleMaterialId;
            terrainComponent.m_WorldSizeX = 256.0f;
            terrainComponent.m_WorldSizeZ = 256.0f;
            terrainComponent.m_HeightScale = 20.0f;
            terrainComponent.m_PatchWorldSize = 64.0f;
            if (!terrainHeightmapId.isValid() || !terrainEntity.isValid() ||
                !getECSWorld()->setComponent(terrainEntity, terrainTransform) ||
                !getECSWorld()->setComponent(terrainEntity, terrainComponent))
            {
                KLS_ERROR("Failed to create the sample terrain ECS entity");
                return false;
            }
            KLS_INFO("Created sample terrain entity with heightmap and material AssetIds");

            if (!m_EnableRuntimeScriptExample)
            {
                KLS_INFO("Performance profile scene created with {} entities ({}x{}x{} grid): hut5={}, hut7={}, cone={}, sphere={}, two material/shader variants",
                    createdMeshes, count, count, count, createdMeshVariants[0], createdMeshVariants[1], createdMeshVariants[2], createdMeshVariants[3]);
                return KLS_SUCCESS;
            }

            auto* assets = getApplication()->getAssetManager();
            auto script = std::make_shared<KLS::core::KLS_Script_CPU>(assets->allocateUuid());
            if (!script->createData({})) { KLS_ERROR("Failed to initialize runtime script asset"); return false; }
            script->setName("Sample Runtime Script");
            auto loggedFirstExecution = std::make_shared<std::atomic_bool>(false);
            script->setExecuteFunction([loggedFirstExecution](KLS::core::KLS_ECSWorld* world, KLS::core::KLS_Entity entity, float dt)
            {
                bool expected = false;
                if (loggedFirstExecution->compare_exchange_strong(expected, true))
                    KLS_INFO("Sample runtime script execute() called for the scripted model");
                KLS::core::KLSC_Transform transform;
                if (world == nullptr || !world->getComponent(entity, transform)) return KLS::core::KLS_SCRIPT_RESULT::KLSR_FAILURE;
                transform.m_Translation[0] += dt * 12.0f;
                return world->setComponent(entity, transform) ? KLS::core::KLS_SCRIPT_RESULT::KLSR_SUCCESS : KLS::core::KLS_SCRIPT_RESULT::KLSR_FAILURE;
            });
            m_RuntimeScriptAssetId = assets->registerRuntimeAsset(script);
            if (!m_RuntimeScriptAssetId.isValid()) { KLS_ERROR("Failed to register in-memory runtime script asset"); return false; }

            KLS::core::KLSC_EntityScript scriptComponent;
            scriptComponent.m_ScriptAsset = script->getUUID();
            if (!scriptedEntity.isValid() || !getECSWorld()->setComponent(scriptedEntity, scriptComponent))
            {
                assets->unregisterRuntimeAsset(m_RuntimeScriptAssetId);
                m_RuntimeScriptAssetId = {};
                KLS_ERROR("Failed to attach runtime script to sample entity");
                return false;
            }

            return KLS_SUCCESS;
        }

        bool myLevel::configureIndependentViews(KLS_ViewId mainView, KLS_ViewId firstView, KLS_ViewId secondView)
        {
            auto* world = getECSWorld();
            auto* app = getApplication();
            if (world == nullptr || app == nullptr || mainView == KLS_INVALID_VIEW_ID ||
                firstView == KLS_INVALID_VIEW_ID || secondView == KLS_INVALID_VIEW_ID ||
                mainView == firstView || mainView == secondView || firstView == secondView)
            {
                KLS_ERROR("Cannot configure independent cameras for invalid render views");
                return KLS_FAILURE;
            }

            const auto createValidationCamera = [world](const char* name, const std::array<float, 3>& position)
            {
                const auto entity = world->createEntity(name);
                KLSC_Transform transform;
                transform.m_Translation = position;
                KLSC_Camera camera;
                KLSC_CameraControl_FreeMove control;
                control.m_Enabled = 1;
                control.m_Yaw = 0.0f;
                control.m_Pitch = -0.6f;
                control.m_MouseSensitivity = 0.0025f;
                control.m_MoveSpeed = 40.0f;
                control.m_FastMoveSpeed = 160.0f;
                if (!entity.isValid() || !world->setComponent(entity, transform) ||
                    !world->setComponent(entity, camera) || !world->setComponent(entity, control))
                    return KLS_Entity{};
                return entity;
            };

            const auto firstCamera = createValidationCamera("Multi-view Camera A", { 110.0f, 45.0f, 180.0f });
            const auto secondCamera = createValidationCamera("Multi-view Camera B", { 210.0f, 70.0f, 240.0f });
            const auto mainCamera = app->getActiveCameraForView(mainView);
            if (!mainCamera.isValid() || !firstCamera.isValid() || !secondCamera.isValid() ||
                mainCamera == firstCamera || mainCamera == secondCamera || firstCamera == secondCamera ||
                !app->setActiveCameraForView(firstView, firstCamera) ||
                !app->setActiveCameraForView(secondView, secondCamera) ||
                app->getActiveCameraForView(firstView) != firstCamera ||
                app->getActiveCameraForView(secondView) != secondCamera)
            {
                KLS_ERROR("Independent view camera assignment or retrieval failed");
                return KLS_FAILURE;
            }

			m_ValidationViewIds = { mainView, firstView, secondView };
			m_ValidationCameras = { mainCamera, firstCamera, secondCamera };

            KLS_INFO("Multi-view validation assigned three distinct camera entities across views {}, {}, and {}",
                mainView, firstView, secondView);
            return KLS_SUCCESS;
        }

		bool myLevel::hasIndependentViewCameraAssignments() const
		{
			auto* app = getApplication();
			if (app == nullptr) return false;
			for (std::size_t index = 0; index < m_ValidationViewIds.size(); ++index)
				if (app->getActiveCameraForView(m_ValidationViewIds[index]) != m_ValidationCameras[index]) return false;
			return true;
		}

        myLevel::myLevel() : KLS_Level()
        {}

        myLevel::~myLevel()
        {
            cleanup();
        }

        void myLevel::initialize()
        {
            KLS_Level::initialize();
        }

		bool myLevel::create(KLS_Application* app, int id, std::string name)
		{
			KLS_CHECK(KLS_Level::create(app, id, std::move(name)), "Failed to create base level class", KLS_FAILURE);
			
/*
                KLS_TerrainData terrainData;
                terrainData.m_Width = 1000;
			    terrainData.m_Height = 1000;
			    terrainData.m_Size = { terrainData.m_Width, terrainData.m_Height };
			    terrainData.m_Origin = { 0.0f, 0.0f };
			    terrainData.m_Heights = std::vector<float>(terrainData.m_Width * terrainData.m_Height, 0.0f);

            m_Map = new KLS_Map2D();
			m_Map->initialize();
			if (!m_Map->create(terrainData, getApplication()->getJobSystem()))
			{
				KLS_ERROR("Failed to create sample map");
				return false;
			}
			std::uint32_t defaultLayerIndex = 0;
			std::uint32_t secondLayerIndex = 0;
			if (!m_Map->addLayer(KLS_Map2D_LayerConfig{ "Default Layer",{ 0.0f, 0.0f },{ 100.0f, 100.0f },{ 1.0f, 1.0f } }, defaultLayerIndex) ||
				!m_Map->addLayer(KLS_Map2D_LayerConfig{ "Second Layer",{ 0.0f, 0.0f },{ 100.0f, 100.0f },{ 1.0f, 1.0f } }, secondLayerIndex))
			{
				KLS_ERROR("Failed to create sample map layers");
				return false;
			}
*/

			auto world = getECSWorld();
            auto m_CameraEntity = world->createEntity("HelloWorld Camera");
            KLS::core::KLSC_Transform cameraTransform;
            KLS::core::KLSC_Camera cameraComponent;

            if (m_PerformanceProfileMode && m_PerformanceProfileOverviewView)
            {
                const float gridExtent = static_cast<float>(m_MeshGridSize > 0 ? m_MeshGridSize - 1 : 0) * 70.0f;
                const float gridCenter = gridExtent * 0.5f;
                float cameraDistance = gridExtent * 1.1f;
                if (cameraDistance < 1000.0f) cameraDistance = 1000.0f;
                cameraTransform.m_Translation = { gridCenter, gridCenter, gridCenter + cameraDistance };
                cameraComponent.m_FarPlane = cameraDistance + gridExtent + 500.0f;
            }
            else 
            { 
                cameraTransform.m_Translation = { 35.0f, 55.0f, 145.0f }; 
            }

            KLSC_CameraControl_FreeMove cameraControl;
            cameraControl.m_Yaw = 0.0f;
            cameraControl.m_Pitch = -0.6f;
            cameraControl.m_MouseSensitivity = 0.0025f;
            cameraControl.m_MoveSpeed = 40.0f;
            cameraControl.m_FastMoveSpeed = 160.0f;
            cameraControl.m_Enabled = 0; // Right-click enables interactive camera input.
            const bool cameraCreated = m_CameraEntity.isValid() && world->setComponent(m_CameraEntity, cameraTransform) &&
                world->setComponent(m_CameraEntity, cameraComponent) && world->setComponent(m_CameraEntity, cameraControl);
            if (!cameraCreated) { KLS_ERROR("Failed to create camera entity and components"); return false; }
            if (m_PerformanceProfileMode) KLS_INFO("Performance profile camera preset {} is fixed; mesh animation is disabled", m_PerformanceProfileOverviewView ? "overview" : "corner");
            else KLS_INFO("Created camera entity with Transform, Camera, and CameraControl components");
 
            if (!createEntities()) return false;

            
            return KLS_SUCCESS;
		}

        bool myLevel::cleanup()
        {
            m_ActiveEntityChurnBatch.clear();
            if (m_RuntimeScriptAssetId.isValid() && getApplication() != nullptr && getApplication()->getAssetManager() != nullptr)
            {
                getApplication()->getAssetManager()->unregisterRuntimeAsset(m_RuntimeScriptAssetId);
                m_RuntimeScriptAssetId = {};
            }
            return KLS_Level::cleanup();
        }

		bool myLevel::frame(const KLS_SystemUpdateContext& context, std::string& error)
		{
			KLS_CHECK(KLS_Level::frame(context, error), "Failed to frame base level class", KLS_FAILURE);
			if (m_EnableEntityChurn && !updateEntityChurn(error)) return false;
			return KLS_SUCCESS;
		}

        void myLevel::ImGuiPreFrame(const double& elapsedtime)
        {
            KLS_Level::ImGuiPreFrame(elapsedtime);

			ImGui::Begin("Level Debug Info");
            ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.2f, 1.0f), "Level: %s", getName().data());
            ImGui::End();
        }

        bool myLevel::updateEntityChurn(std::string& error)
        {
            constexpr std::uint32_t k_ChurnIntervalFrames = 60;
            constexpr std::size_t k_ChurnBatchSize = 128;
            constexpr std::array<float, 4> k_MeshBaseScales = { 1.0f, 0.5f, 12.0f, 24.0f };
            error.clear();
            ++m_EntityChurnFrame;
            if ((m_EntityChurnFrame % k_ChurnIntervalFrames) != 0) return true;

            auto* world = getECSWorld();
            if (world == nullptr) { error = "Runtime entity churn has no active ECS world"; return false; }
            if (m_ActiveEntityChurnBatch.empty())
            {
                std::vector<KLS_Entity> created;
                created.reserve(k_ChurnBatchSize);
                const float gridCenter = static_cast<float>(m_MeshGridSize > 0 ? m_MeshGridSize - 1 : 0) * 35.0f;
                for (std::size_t index = 0; index < k_ChurnBatchSize; ++index)
                {
                    const std::size_t meshIndex = index % m_EntityChurnMeshAssets.size();
                    const float xOffset = (static_cast<float>(index % 16) - 7.5f) * 18.0f;
                    const float yOffset = (static_cast<float>((index / 16) % 8) - 3.5f) * 18.0f;
                    const KLS_Entity entity = world->createEntity("runtime_churn_" + std::to_string(m_EntityChurnBatch) + "_" + std::to_string(index));
                    KLSC_Mesh mesh;
                    mesh.m_MeshAsset = m_EntityChurnMeshAssets[meshIndex];
                    mesh.m_MaterialAsset = m_EntityChurnMaterial;
                    KLSC_Transform transform;
                    transform.m_Translation = { gridCenter + xOffset, gridCenter + yOffset, gridCenter };
                    transform.m_Scale = { k_MeshBaseScales[meshIndex], k_MeshBaseScales[meshIndex], k_MeshBaseScales[meshIndex] };
                    const bool configured = entity.isValid() && world->setComponent(entity, transform) && world->setComponent(entity, mesh);
                    if (!configured)
                    {
                        if (entity.isValid()) world->destroyEntity(entity);
                        for (const KLS_Entity createdEntity : created) world->destroyEntity(createdEntity);
                        error = "Could not create the runtime mesh-entity churn batch";
                        return false;
                    }
                    created.push_back(entity);
                }
                m_ActiveEntityChurnBatch = std::move(created);
                ++m_EntityChurnBatch;
                ++m_EntityChurnAddCount;
                const std::uint64_t baseMeshCount = static_cast<std::uint64_t>(m_MeshGridSize) *
                    m_MeshGridSize * m_MeshGridSize;
                KLS_INFO("Runtime entity churn added {} mesh entities (batch {}); active mesh population is now {}",
                    k_ChurnBatchSize, m_EntityChurnBatch, baseMeshCount + m_ActiveEntityChurnBatch.size());
                return true;
            }

            bool destroyedAll = true;
            for (const KLS_Entity entity : m_ActiveEntityChurnBatch)
                destroyedAll = world->destroyEntity(entity) && destroyedAll;
            const std::size_t removed = m_ActiveEntityChurnBatch.size();
            m_ActiveEntityChurnBatch.clear();
            if (!destroyedAll) { error = "Could not remove the complete runtime mesh-entity churn batch"; return false; }
            ++m_EntityChurnRemoveCount;
            const std::uint64_t baseMeshCount = static_cast<std::uint64_t>(m_MeshGridSize) *
                m_MeshGridSize * m_MeshGridSize;
            KLS_INFO("Runtime entity churn removed {} mesh entities; active mesh population returned to {}",
                removed, baseMeshCount);
            return true;
        }

	} // namespace core
} // namespace KLS
