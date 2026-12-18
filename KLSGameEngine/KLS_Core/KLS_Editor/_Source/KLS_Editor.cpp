#include <KLS_Core/KLS_Editor/_Include/KLS_Editor.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/KLS_Application.h>
namespace KLS
{
    namespace core
    {
        bool KLS_Editor::create(KLS_Application* app, int id, std::string name)
        {
            KLS_CHECK(KLS_Level::create(app, id, std::move(name)), "Failed to create base level class", KLS_FAILURE);
            return KLS_SUCCESS;
        }

        void KLS_Editor::ImGuiPreFrame(const double& elapsedtime)
        {
            KLS_Level::ImGuiPreFrame(elapsedtime);
            showMain();
        }

        std::vector<std::string> KLS_Editor::getComponentNamesFromEntity(KLS_Entity entity)
        {
            std::vector<std::string> componentNames;
            const auto components = getECSWorld()->getEntityComponents(entity);
            componentNames.reserve(components.size());
            for (const auto& component : components)
            {
                componentNames.push_back(component.m_Name);
            }
			return componentNames;
        }

        bool KLS_Editor::createEntities()
        {
            createStack(2);
            return true;
        }

        bool KLS_Editor::createStack(int size)
        {
            if (size <= 0) { KLS_WARN("stack size '{}'", size); return false; }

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
            if (!sampleMaterialId.isValid() || !alternateMaterialId.isValid() || !hut5meshId.isValid() || !hut7meshId.isValid() || !coneMeshId.isValid() || !sphereMeshId.isValid())
            {
                KLS_ERROR("Performance scene is missing one or more mesh or material assets"); return false;
            }

            KLS::core::KLSC_Mesh meshComponent;
            KLS::core::KLSC_Transform transform;
            KLS::core::KLSC_Rotate rotateComponent;

            const int count = static_cast<int>(size);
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
                        if (!entity2.isValid()) { KLS_ERROR("Failed to create sample mesh entity '{}'", name); return false; }
                        ++createdMeshes;
                        meshComponent.m_MeshAsset = meshAssets[meshVariant];
                        transform.m_Translation = { static_cast<float>(x) * 70.0f, static_cast<float>(y) * 70.0f, static_cast<float>(z) * 70.0f };
                        transform.m_Scale = { scale, scale, scale };
                        if (!world->setComponent(entity2, transform) || !world->setComponent(entity2, meshComponent) || (!world->setComponent(entity2, rotateComponent)))
                        {
                            KLS_ERROR("Failed to assign transform or mesh component to sample entity '{}'", name); return false;
                        }

                    }
                }
            }

            return KLS_SUCCESS;
        }
    } // namespace core
} // namespace KLS
