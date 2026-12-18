#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Mesh_Vulkan_GPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <limits>
#include <span>
#include <utility>

namespace KLS
{
namespace core
{
	KLS_Mesh_Vulkan_GPU::KLS_Mesh_Vulkan_GPU(KLS_Driver_Vulkan& driver, const KLS_UUID& uuid)
		: KLS_Mesh_GPU(uuid), m_Driver(driver)
	{}

	KLS_Mesh_Vulkan_GPU::~KLS_Mesh_Vulkan_GPU()
	{
		cleanup();
	}

	bool KLS_Mesh_Vulkan_GPU::create(const KLS_MeshDescription& description,
		const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& source)
	{
		if (m_VertexBuffer != VK_NULL_HANDLE || m_IndexBuffer != VK_NULL_HANDLE)
		{
			KLS_ERROR("KLS_Mesh_Vulkan_GPU::create() cannot replace an existing Vulkan mesh");
			return KLS_FAILURE;
		}
		if (source.m_Vertices.empty() || source.m_Indices.empty() || source.m_SubMeshes.empty() ||
			source.m_Vertices.size() > std::numeric_limits<std::uint32_t>::max() ||
			source.m_Indices.size() > std::numeric_limits<std::uint32_t>::max() ||
			source.m_SubMeshes.size() > std::numeric_limits<std::uint32_t>::max())
		{
			KLS_ERROR("KLS_Mesh_Vulkan_GPU::create() received invalid mesh data");
			return KLS_FAILURE;
		}

		KLS_MeshDescription meshDescription = description;
		meshDescription.m_VertexCount = static_cast<std::uint32_t>(source.m_Vertices.size());
		meshDescription.m_IndexCount = static_cast<std::uint32_t>(source.m_Indices.size());
		meshDescription.m_SubMeshCount = static_cast<std::uint32_t>(source.m_SubMeshes.size());
		meshDescription.m_VertexStride = sizeof(KLS_Vertex);
		if (!m_Driver.createMesh(*this, meshDescription))
		{
			setStatus(KLS_ASSET_STATUS::KLSAS_FAILED);
			return KLS_FAILURE;
		}

		m_Description = meshDescription;
		if (!upload(source))
		{
			cleanup();
			setStatus(KLS_ASSET_STATUS::KLSAS_FAILED);
			return KLS_FAILURE;
		}
		setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
		return KLS_SUCCESS;
	}

	bool KLS_Mesh_Vulkan_GPU::upload(const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& source)
	{
		if (m_VertexBuffer == VK_NULL_HANDLE || m_IndexBuffer == VK_NULL_HANDLE ||
			source.m_Vertices.empty() || source.m_Indices.empty() || source.m_SubMeshes.empty() ||
			source.m_Vertices.size() > std::numeric_limits<std::uint32_t>::max() ||
			source.m_Indices.size() > std::numeric_limits<std::uint32_t>::max() ||
			source.m_SubMeshes.size() > std::numeric_limits<std::uint32_t>::max())
		{
			KLS_ERROR("KLS_Mesh_Vulkan_GPU::upload() received an invalid mesh or CPU mesh data");
			return KLS_FAILURE;
		}

		KLS_MeshUploadDescription uploadDescription{};
		uploadDescription.m_VertexCount = static_cast<std::uint32_t>(source.m_Vertices.size());
		uploadDescription.m_IndexCount = static_cast<std::uint32_t>(source.m_Indices.size());
		uploadDescription.m_SubMeshCount = static_cast<std::uint32_t>(source.m_SubMeshes.size());
		uploadDescription.m_VertexStride = static_cast<std::uint32_t>(sizeof(KLS_Vertex));

		// Copy metadata before submitting GPU work, then publish it only if the upload was accepted.
		auto subMeshes = source.m_SubMeshes;
		if (!m_Driver.writeMesh(*this, uploadDescription,
			std::span<const KLS_Vertex>(source.m_Vertices),
			std::span<const std::uint32_t>(source.m_Indices),
			std::span<const KLS_SubMesh>(subMeshes)))
		{
			KLS_ERROR("KLS_Mesh_Vulkan_GPU::upload() failed to upload mesh data");
			return KLS_FAILURE;
		}

		m_VertexCount = uploadDescription.m_VertexCount;
		m_IndexCount = uploadDescription.m_IndexCount;
		m_SubMeshCount = uploadDescription.m_SubMeshCount;
		m_SubMeshes = std::move(subMeshes);
		m_Revision = source.m_Revision;
		setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
		return KLS_SUCCESS;
	}

	bool KLS_Mesh_Vulkan_GPU::cleanup()
	{
		if (m_VertexBuffer == VK_NULL_HANDLE && m_IndexBuffer == VK_NULL_HANDLE)
		{
			return KLS_Mesh_GPU::cleanup();
		}
		if (!m_Driver.destroyMesh(*this))
		{
			KLS_ERROR("KLS_Mesh_Vulkan_GPU failed to destroy its Vulkan mesh");
			return KLS_Mesh_GPU::cleanup();
		}

		m_Description = {};
		m_VertexCount = 0;
		m_IndexCount = 0;
		m_SubMeshCount = 0;
		m_VertexBufferSize = 0;
		m_IndexBufferSize = 0;
		m_Revision = 0;
		setStatus(KLS_ASSET_STATUS::KLSAS_UNLOADED);
		return KLS_Mesh_GPU::cleanup();
	}
}
}
