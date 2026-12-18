#include <KLS_Core/KLS_AssetManager/_Include/KLS_MaterialGPUBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_GPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_GPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS::core
{
    std::unique_ptr<KLS_Asset> KLS_MaterialGPUBuilder::createDefault(const KLS_UUID& uuid)
    {
        auto material = std::make_unique<KLS_Material_GPU>(uuid);
        material->setName("Default GPU Material");
        material->setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        material->publishRevision();
        return material;
    }

    bool KLS_MaterialGPUBuilder::build(const KLS_UUID& derivedUuid,
        std::span<const KLS_Asset* const> sources, std::shared_ptr<KLS_Asset>& derived)
    {
        if (sources.size() < 2 || sources[0] == nullptr || sources[0]->getType() != KLS_ASSET_TYPE::KLSAT_MATERIAL ||
            sources[1] == nullptr || sources[1]->getType() != KLS_ASSET_TYPE::KLSAT_SHADER_GPU)
        {
            KLS_ERROR("A GPU material requires one CPU material, one GPU shader, and its GPU textures");
            return false;
        }
        const auto* sourceMaterial = dynamic_cast<const KLS_Material_CPU*>(sources[0]);
        const auto* sourceShader = dynamic_cast<const KLS_Shader_GPU*>(sources[1]);
        const auto materialSnapshot = sourceMaterial != nullptr ? sourceMaterial->getSnapshot() : nullptr;
        const auto shaderAsset = m_Assets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, sources[1]->getUUID());
        const auto shader = std::dynamic_pointer_cast<const KLS_Shader_GPU>(shaderAsset);
        if (materialSnapshot == nullptr || sourceShader == nullptr || shader == nullptr || !shader->isReady() ||
            sources.size() != materialSnapshot->m_Textures.size() + 2)
        {
            KLS_ERROR("GPU material sources do not match the CPU material dependency list");
            return false;
        }

        KLS_MaterialGPUInfo info;
        info.m_SourceMaterial = materialSnapshot;
        info.m_Shader = shader;
        info.m_SourceRevision = materialSnapshot->m_Revision;
        info.m_Textures.reserve(materialSnapshot->m_Textures.size());
        for (std::size_t index = 0; index < materialSnapshot->m_Textures.size(); ++index)
        {
            const KLS_Asset* source = sources[index + 2];
            if (source == nullptr || source->getType() != KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU)
            {
                KLS_ERROR("GPU material texture dependency {} is not a GPU texture", index);
                return false;
            }
            const auto textureAsset = m_Assets.find(KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, source->getUUID());
            const auto texture = std::dynamic_pointer_cast<const KLS_Texture_GPU>(textureAsset);
            if (texture == nullptr || !texture->isReady())
            {
                KLS_ERROR("GPU material texture dependency {} is not ready", index);
                return false;
            }
            info.m_Textures.push_back({ materialSnapshot->m_Textures[index], texture });
        }

        auto replacement = std::make_shared<KLS_Material_GPU>(derivedUuid);
        replacement->setName(sourceMaterial->getName());
        if (!replacement->createData(std::move(info)))
        {
            KLS_ERROR("Failed to create GPU material from CPU material '{}'", sourceMaterial->getName());
            return false;
        }
        derived = std::move(replacement);
        KLS_INFO("Published GPU material from CPU material '{}' revision {}", sourceMaterial->getName(), materialSnapshot->m_Revision);
        return true;
    }
}