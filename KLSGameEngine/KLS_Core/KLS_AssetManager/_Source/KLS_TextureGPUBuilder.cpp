#include <KLS_Core/KLS_AssetManager/_Include/KLS_TextureGPUBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_GPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS
{
	namespace core
	{
		namespace
		{
			KLS_TextureDescription MakeDescription(const KLS_Texture_CPU::KLS_Texture_CPU_Info& source)
			{
				KLS_TextureDescription description;
					description.m_Format = source.m_DataType == KLS_TEXTURE_DATA_TYPE::UNORM8 ? KLS_TEXTURE_FORMAT::RGBA : source.m_Format;
					description.m_DataType = source.m_DataType;
					description.m_ColorSpace = source.m_ColorSpace;
					description.m_Width = static_cast<std::uint32_t>(source.m_Width);
					description.m_Height = static_cast<std::uint32_t>(source.m_Height);
				return description;
			}
		}

		std::unique_ptr<KLS_Asset> KLS_TextureGPUBuilder::createDefault(const KLS_UUID& uuid)
		{
			const KLS_Texture_CPU::KLS_Texture_CPU_Info source = KLS_Texture_CPU::makeDefaultInfo();
			auto texture = m_Driver.createTextureResource(uuid);
			if (texture == nullptr || !texture->create(MakeDescription(source), source))
			{
				KLS_ERROR("Failed to create the default GPU texture");
				return nullptr;
			}
			texture->setName("Default Texture");
			texture->publishRevision();
			return texture;
		}

		bool KLS_TextureGPUBuilder::build(const KLS_UUID& derivedUuid, std::span<const KLS_Asset* const> sources, std::shared_ptr<KLS_Asset>& derived)
		{
			if (sources.size() != 1 || sources[0] == nullptr || sources[0]->getType() != KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU)
			{
				KLS_ERROR("A GPU texture is built from exactly one CPU texture");
				return KLS_FAILURE;
			}
			const auto* cpuTexture = dynamic_cast<const KLS_Texture_CPU*>(sources[0]);
			if (cpuTexture == nullptr)
			{
				KLS_ERROR("GPU texture source is not a CPU texture");
				return KLS_FAILURE;
			}

			// One snapshot serves the format choice and the upload, so a concurrent reload cannot tear them.
			const auto snapshot = cpuTexture->getSnapshot();
			if (snapshot == nullptr)
			{
				KLS_WARN("GPU texture source CPU texture '{}' has no published data", cpuTexture->getName()); 
				return KLS_FAILURE;
			}

			const KLS_Texture_CPU::KLS_Texture_CPU_Info& source = *snapshot;

			const KLS_TextureDescription description = MakeDescription(source);

			// Publish each content revision as a new GPU asset. Existing frame packets and
			// descriptors keep the previous texture alive until the backend retires it safely.
			auto replacement = m_Driver.createTextureResource(derivedUuid);
			if (replacement == nullptr || !replacement->create(description, source))
			{
				KLS_ERROR("Failed to create a replacement GPU texture for CPU texture '{}'", cpuTexture->getName());
				return KLS_FAILURE;
			}
			replacement->setName(cpuTexture->getName());
			derived = std::move(replacement);
			//KLS_INFO("Published immutable GPU texture revision {} from CPU texture '{}'", snapshot->m_Revision, cpuTexture->getName());
			return KLS_SUCCESS;
		}

	} // namespace core
} // namespace KLS
