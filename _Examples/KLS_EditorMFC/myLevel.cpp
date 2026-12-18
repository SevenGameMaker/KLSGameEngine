#include "pch.h"
#include "myLevel.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Script_CPU.h>
#include <atomic>
#include <memory>

		bool myLevel::createEntities()
		{
            KLS_CHECK(createCamera(), "Failed to create camera entity and components", KLS_FAILURE);
            KLS_CHECK(createStack(), "Failed to create stack entity and components", KLS_FAILURE);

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

            KLS::core::KLSC_Mesh meshComponent;
            KLS::core::KLSC_Transform transform;
            KLS::core::KLSC_Rotate rotateComponent;
            KLS::core::KLS_Entity scriptedEntity{};

            int count = 2;
            for (auto x = 0; x < count; x++)
            {
                for (auto y = 0; y < count; y++)
                {
                    for (auto z = 0; z < count; z++)
                    {
                        meshComponent.m_MaterialAsset = ((x + y + z) % 2 == 0) ? sampleMaterialId : alternateMaterialId;
                        bool r = rand() % 2 == 0;
                        std::string name = (r ? "hut5_" : "hut7_") + std::to_string(x) + "_" + std::to_string(y) + "_" + std::to_string(z);
                        auto entity2 = getECSWorld()->createEntity(name);
                        if (x == 0 && y == 0 && z == 0) scriptedEntity = entity2;
                        meshComponent.m_MeshAsset = r ? hut5meshId : hut7meshId;
                        transform.m_Translation = { static_cast<float>(x) * 70.0f, static_cast<float>(y) * 70.0f, static_cast<float>(z) * 70.0f };
                        transform.m_Scale = r ? std::array<float, 3>{1.0f, 1.0f, 1.0f} : std::array<float, 3>{ .5f, .5f, .5f };
                        getECSWorld()->setComponent(entity2, transform);
                        getECSWorld()->setComponent(entity2, meshComponent);
                        getECSWorld()->setComponent(entity2, rotateComponent);
                    }
                }
            }

            const KLS::core::KLS_AssetId terrainHeightmapId = getApplication()->getAssetManager()->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, m_AssetDirectory / "Textures" / "stone1.jpg");
            const KLS::core::KLS_Entity terrainEntity = getECSWorld()->createEntity("Sample Terrain");
            KLS::core::KLSC_Transform terrainTransform;
            terrainTransform.m_Translation = { -128.0f, 0.0f, -128.0f };
            KLS::core::KLSC_Terrain terrainComponent;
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

        myLevel::myLevel() : KLS_Level()
        {}

        myLevel::~myLevel()
        {
            cleanup();
        }

        void myLevel::initialize()
        {
            KLS::core::KLS_Level::initialize();
        }

		bool myLevel::create(KLS::core::KLS_Application* app, int id, std::string name)
		{
			KLS_CHECK(KLS::core::KLS_Level::create(app, id, std::move(name)), "Failed to create base level class", KLS_FAILURE);
			
            KLS::core::KLS_TerrainData terrainData;
            terrainData.m_Width = 1000;
            terrainData.m_Height = 1000;
            terrainData.m_Size = { terrainData.m_Width, terrainData.m_Height };
            terrainData.m_Origin = { 0.0f, 0.0f };
            terrainData.m_Heights = std::vector<float>(terrainData.m_Width * terrainData.m_Height, 0.0f);

            m_Map = new KLS::core::KLS_Map2D();
            m_Map->initialize();
            if (!m_Map->create(terrainData, getApplication()->getJobSystem()))
            {
                KLS_ERROR("Failed to create sample map");
                return false;
            }
            std::uint32_t defaultLayerIndex = 0;
            std::uint32_t secondLayerIndex = 0;
            if (!m_Map->addLayer(KLS::core::KLS_Map2D_LayerConfig{ "Default Layer",{ 0.0f, 0.0f },{ 100.0f, 100.0f },{ 1.0f, 1.0f } }, defaultLayerIndex) ||
                !m_Map->addLayer(KLS::core::KLS_Map2D_LayerConfig{ "Second Layer",{ 0.0f, 0.0f },{ 100.0f, 100.0f },{ 1.0f, 1.0f } }, secondLayerIndex))
            {
                KLS_ERROR("Failed to create sample map layers");
                return false;
            }

					auto world = getECSWorld();
            auto m_CameraEntity = world->createEntity("HelloWorld Camera");
            KLS::core::KLSC_Transform cameraTransform;
            cameraTransform.m_Translation = { 35.0f, 55.0f, 145.0f };
            KLS::core::KLSC_Camera cameraComponent;
            KLS::core::KLSC_CameraControl cameraControl;
            const bool cameraCreated = m_CameraEntity.isValid() && world->setComponent(m_CameraEntity, cameraTransform) &&
                world->setComponent(m_CameraEntity, cameraComponent) && world->setComponent(m_CameraEntity, cameraControl);
            if (!cameraCreated) { KLS_ERROR("Failed to create camera entity and components"); return false; }
            KLS_INFO("Created camera entity with Transform, Camera, and CameraControl components");

            if (!createEntities()) return false;

            return KLS_SUCCESS;
		}

        bool myLevel::cleanup()
        {
            if (m_RuntimeScriptAssetId.isValid() && getApplication() != nullptr && getApplication()->getAssetManager() != nullptr)
            {
                getApplication()->getAssetManager()->unregisterRuntimeAsset(m_RuntimeScriptAssetId);
                m_RuntimeScriptAssetId = {};
            }
            if (m_Map != nullptr)
            {
                m_Map->cleanup();
                delete m_Map;
                m_Map = nullptr;
            }
            return KLS::core::KLS_Level::cleanup();
        }

		bool myLevel::frame(const KLS::core::KLS_SystemUpdateContext& context, std::string& error)
		{
			KLS_CHECK(KLS::core::KLS_Level::frame(context, error), "Failed to frame base level class", KLS_FAILURE);
			return KLS_SUCCESS;
		}

