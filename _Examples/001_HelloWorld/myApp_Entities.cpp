#include "myApp.h"

#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <cmath>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

bool myApp::createSampleEntities()
{
    try
    {
        std::filesystem::path m_AssetDirectory = std::filesystem::current_path() / "Assets";
        const auto shaderPath = m_AssetDirectory / "Shaders" / "HelloWorld.kshader";
        m_ShaderAssetId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, shaderPath);
        const auto cpuShader = getAssetManager()->getAsset(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, shaderPath);
        m_ShaderGPUHandle = getDerivedAssets()->request(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU, { { KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, cpuShader } });
        KLS_INFO("Requested Vulkan GPU shader build for HelloWorld.kshader (derived UUID {})", m_ShaderGPUHandle);
    }
    catch (const std::exception& exception)
    {
        KLS_WARN("Skipping sample shader build: {}", exception.what());
    }

    KLS_CHECK(createCamera(), "Failed to create camera entity and components", KLS_FAILURE);
    KLS_CHECK(createLight(), "Failed to create light entity and components", KLS_FAILURE);
    KLS_CHECK(createStack(), "Failed to create stack entity and components", KLS_FAILURE);


    return true;
}

bool myApp::createCamera()
{
    auto activelevel = getLevelManager()->getActiveLevel();
    auto* world = activelevel != nullptr ? activelevel->getECSWorld() : nullptr;
    if (world == nullptr) { KLS_ERROR("Cannot create camera entity without an active ECS world"); return false; }
    auto cameraEntity = world->createEntity("HelloWorld Camera");
    KLS::core::KLSC_Transform cameraTransform;
    cameraTransform.m_Translation = { 35.0f, 55.0f, 145.0f };
    KLS::core::KLSC_Camera cameraComponent;
    KLS::core::KLSC_CameraControl cameraControl;
    const bool cameraCreated = cameraEntity.isValid() && world->setComponent(cameraEntity, cameraTransform) &&
        world->setComponent(cameraEntity, cameraComponent) && world->setComponent(cameraEntity, cameraControl);
    if (!cameraCreated) { KLS_ERROR("Failed to create camera entity and components"); return false; }
    KLS_INFO("Created camera entity with Transform, Camera, and CameraControl components");
    return KLS_SUCCESS;
}

bool myApp::createLight()
{
    // temporary identifiers
    std::filesystem::path m_AssetDirectory = std::filesystem::current_path() / "Assets";
    KLS::core::KLS_AssetId sampleMaterialId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, m_AssetDirectory / "Materials" / "HelloWorld.kmat");
    KLS::core::KLS_AssetId conemeshId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "cone.obj");
    auto activelevel = getLevelManager()->getActiveLevel();
    auto* world = activelevel != nullptr ? activelevel->getECSWorld() : nullptr;
    if (world == nullptr) { KLS_ERROR("Cannot create sample mesh entities without an active ECS world"); return false; }

    auto entity = world->createEntity("light");
        KLS::core::KLSC_Mesh meshComponent;
            meshComponent.m_MeshAsset = conemeshId;
            meshComponent.m_MaterialAsset = sampleMaterialId;
        KLS::core::KLSC_Transform transform;
            transform.m_Translation = { -32.0f, 57.0f, -25.0f };
            transform.m_Scale = { 10.0f, 10.0f, 10.0f };
        KLS::core::KLSC_Light lightComponent;
            lightComponent.m_Target = { 0.0f, 0.0f, 0.0f };
        KLS::core::KLSC_Orbit orbitComponent;
            orbitComponent.m_Center = { 150.0f, 0.0f, 150.0f };
            orbitComponent.m_RadiusX = 300.0f;
            orbitComponent.m_RadiusZ = 300.0f;
            orbitComponent.m_Height = 150.0f;
            orbitComponent.m_AngularVelocity = 0.35f;
            orbitComponent.m_PhaseRadians = std::atan2(-25.0f, -32.0f);
    KLS::core::KLSC_Rotate rotateComponent;
    world->setComponent(entity, transform);
    world->setComponent(entity, meshComponent);
    world->setComponent(entity, lightComponent);
    world->setComponent(entity, orbitComponent);

    return KLS_SUCCESS;
}

bool myApp::createStack()
{
    // temporary identifiers
    std::filesystem::path m_AssetDirectory = std::filesystem::current_path() / "Assets";
    KLS::core::KLS_AssetId sampleMaterialId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, m_AssetDirectory / "Materials" / "HelloWorld.kmat");
    KLS::core::KLS_AssetId hut5meshId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "hut5.obj");
    KLS::core::KLS_AssetId hut7meshId = getAssetManager()->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, m_AssetDirectory / "Meshes" / "hut7.obj");

    auto activelevel = getLevelManager()->getActiveLevel();
    auto* world = activelevel != nullptr ? activelevel->getECSWorld() : nullptr;
    if (world == nullptr) { KLS_ERROR("Cannot create sample mesh entities without an active ECS world"); return false; }

    KLS::core::KLSC_Mesh meshComponent;
    KLS::core::KLSC_Transform transform;
    KLS::core::KLSC_Rotate rotateComponent;

    int count = 5;
    for (auto x = 0; x < count; x++)
    {
        for (auto y = 0; y < count; y++)
        {
            for (auto z = 0; z < count; z++)
            {
                meshComponent.m_MaterialAsset = sampleMaterialId;
                bool r = rand() % 2 == 0;
                std::string name = "hut7_" + std::to_string(x) + "_" + std::to_string(y) + "_" + std::to_string(z);
                auto entity2 = world->createEntity(name);
                    meshComponent.m_MeshAsset = r ? hut5meshId : hut7meshId;
                    transform.m_Translation = { static_cast<float>(x) * 70.0f, static_cast<float>(y) * 70.0f, static_cast<float>(z) * 70.0f };
                    transform.m_Scale = r ? std::array<float, 3>{1.0f, 1.0f, 1.0f} : std::array<float, 3>{.5f, .5f, .5f};
                world->setComponent(entity2, transform);
                world->setComponent(entity2, meshComponent);
                world->setComponent(entity2, rotateComponent);
            }
        }
    }

    return KLS_SUCCESS;
}
