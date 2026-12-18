#include <KLS_Core/KLS_AssetManager/_Include/KLS_MeshGPUBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_GPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <limits>

namespace KLS
{
namespace core
{
	namespace
	{
		KLS_MeshDescription MakeDescription(const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& source)
		{
			KLS_MeshDescription description;
			if (source.m_Vertices.size() > std::numeric_limits<std::uint32_t>::max() ||
				source.m_Indices.size() > std::numeric_limits<std::uint32_t>::max() ||
				source.m_SubMeshes.size() > std::numeric_limits<std::uint32_t>::max())
			{
				return {};
			}
			description.m_VertexCount = static_cast<std::uint32_t>(source.m_Vertices.size());
			description.m_IndexCount = static_cast<std::uint32_t>(source.m_Indices.size());
			description.m_SubMeshCount = static_cast<std::uint32_t>(source.m_SubMeshes.size());
			description.m_VertexStride = sizeof(KLS_Vertex);
			return description;
		}

		bool IsValidDescription(const KLS_MeshDescription& description)
		{
			return description.m_VertexCount > 0 && description.m_IndexCount > 0 &&
				description.m_SubMeshCount > 0 && description.m_VertexStride == sizeof(KLS_Vertex);
		}
	}

	std::unique_ptr<KLS_Asset> KLS_MeshGPUBuilder::createDefault(const KLS_UUID& uuid)
	{
		const KLS_Mesh_CPU::KLS_Mesh_CPU_Info source = KLS_Mesh_CPU::makeDefaultInfo();
		const KLS_MeshDescription description = MakeDescription(source);
		auto mesh = m_Driver.createMeshResource(uuid);
		if (mesh == nullptr || !mesh->create(description, source))
		{
			KLS_ERROR("Failed to create the default GPU mesh");
			return nullptr;
		}
		mesh->setName("Default Mesh");
		mesh->publishRevision();
		return mesh;
	}

	bool KLS_MeshGPUBuilder::build(const KLS_UUID& derivedUuid,
		std::span<const KLS_Asset* const> sources, std::shared_ptr<KLS_Asset>& derived)
	{
		if (sources.size() != 1 || sources[0] == nullptr || sources[0]->getType() != KLS_ASSET_TYPE::KLSAT_MESH_CPU)
		{
			KLS_ERROR("A GPU mesh is built from exactly one CPU mesh");
			return KLS_FAILURE;
		}

		const auto* cpuMesh = dynamic_cast<const KLS_Mesh_CPU*>(sources[0]);
		if (cpuMesh == nullptr)
		{
			KLS_ERROR("GPU mesh source is not a CPU mesh");
			return KLS_FAILURE;
		}

		// Pin one immutable CPU revision for both the allocation decision and upload.
		const auto snapshot = cpuMesh->getSnapshot();
		if (snapshot == nullptr)
		{
			KLS_WARN("GPU mesh source CPU mesh '{}' has no published data", cpuMesh->getName());
			return KLS_FAILURE;
		}

		const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& source = *snapshot;
		const KLS_MeshDescription description = MakeDescription(source);
		if (!IsValidDescription(description))
		{
			KLS_ERROR("CPU mesh '{}' has counts that cannot be represented by a GPU mesh", cpuMesh->getName());
			return KLS_FAILURE;
		}

		// GPU mesh snapshots are immutable once published. A reload always constructs a
		// replacement, even when the buffer sizes match, so frame packets retaining the
		// previous shared asset never observe buffers being overwritten in place.
		auto replacement = m_Driver.createMeshResource(derivedUuid);
		if (replacement == nullptr || !replacement->create(description, source))
		{
			KLS_ERROR("Failed to create a replacement GPU mesh for CPU mesh '{}'", cpuMesh->getName());
			return KLS_FAILURE;
		}
		replacement->setName(cpuMesh->getName());
		derived = std::move(replacement);
		KLS_INFO("Published immutable GPU mesh revision {} from CPU mesh '{}'", source.m_Revision, cpuMesh->getName());
		return KLS_SUCCESS;
	}
}
}
