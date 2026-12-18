#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_GPU.h>

namespace KLS::core
{
    KLS_Material_GPU::KLS_Material_GPU(const KLS_UUID& uuid)
        : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU) {}

    bool KLS_Material_GPU::createData(KLS_MaterialGPUInfo info)
    {
        const auto shaderSnapshot = info.m_Shader != nullptr ? info.m_Shader->getSnapshot() : nullptr;
        if (info.m_SourceMaterial == nullptr || shaderSnapshot == nullptr || shaderSnapshot->m_Stages.empty() ||
            info.m_SourceRevision != info.m_SourceMaterial->m_Revision ||
            info.m_Textures.size() != info.m_SourceMaterial->m_Textures.size()) return false;

        for (std::size_t index = 0; index < info.m_Textures.size(); ++index)
        {
            const auto& texture = info.m_Textures[index];
            const auto& source = info.m_SourceMaterial->m_Textures[index];
            if (texture.m_Source.m_Slot != source.m_Slot ||
                texture.m_Source.m_TextureAsset != source.m_TextureAsset ||
                texture.m_Source.m_Set != source.m_Set || texture.m_Source.m_Binding != source.m_Binding ||
                texture.m_Texture == nullptr || !texture.m_Texture->isReady()) return false;
        }

        m_Snapshot.store(std::make_shared<const KLS_MaterialGPUInfo>(std::move(info)), std::memory_order_release);
        setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        return true;
    }

    KLS_Material_GPU::Snapshot KLS_Material_GPU::getSnapshot() const noexcept
    {
        return m_Snapshot.load(std::memory_order_acquire);
    }
}