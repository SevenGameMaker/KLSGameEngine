#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_GPU.h>

#include <atomic>
#include <memory>
#include <vector>

namespace KLS::core
{
    struct KLS_MaterialTextureGPU final
    {
        KLS_MaterialTexture m_Source;
        std::shared_ptr<const KLS_Texture_GPU> m_Texture;
    };

    // Immutable material dependencies resolved to device-specific assets. Pipeline and descriptor
    // instances remain renderer/view resources because their compatibility depends on the pipeline variant.
    struct KLS_MaterialGPUInfo final
    {
        KLS_Material_CPU::Snapshot m_SourceMaterial;
        std::shared_ptr<const KLS_Shader_GPU> m_Shader;
        std::vector<KLS_MaterialTextureGPU> m_Textures;
        std::uint64_t m_SourceRevision = 0;
    };

    class KLS_Material_GPU final : public KLS_Asset
    {
    public:
        using Snapshot = std::shared_ptr<const KLS_MaterialGPUInfo>;
        explicit KLS_Material_GPU(const KLS_UUID& uuid);
        bool createData(KLS_MaterialGPUInfo info);
        Snapshot getSnapshot() const noexcept;
    private:
        std::atomic<Snapshot> m_Snapshot;
    };
}