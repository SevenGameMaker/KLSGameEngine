#pragma once

#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/_Include/KLS_SystemManager.h>

#include <memory>
#include <string>

namespace KLS::core
{
    class KLS_AssetManager;
    class KLS_DerivedAssetManager;
    class KLS_Driver;
    class KLS_PipelineVariantCache;

    std::shared_ptr<KLS_RenderPreparationSystem> KLS_CreateMeshPipelineSystem(std::string name,
        KLS_AssetManager& sourceAssets, KLS_DerivedAssetManager& assets, KLS_Driver& driver,
        KLS_PipelineVariantCache& cache, KLS_AssetId shaderGPUAssetId, KLS_AssetId shaderAssetId,
        KLS_AssetId defaultShaderAssetId = {});
}
