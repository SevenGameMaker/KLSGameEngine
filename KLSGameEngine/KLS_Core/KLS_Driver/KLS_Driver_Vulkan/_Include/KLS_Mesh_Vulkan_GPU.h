#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_GPU.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>

namespace KLS
{
	namespace core
	{
		// Vulkan implementation of a GPU mesh resource.
		class KLS_Mesh_Vulkan_GPU final : public KLS_Mesh_GPU
		{
		public:
			std::vector<KLS_SubMesh> m_SubMeshes;

		public:
			// Class constructor and destructor.
			KLS_Mesh_Vulkan_GPU(KLS_Driver_Vulkan& driver, const KLS_UUID& uuid);
			~KLS_Mesh_Vulkan_GPU() override;

			// KLS_Mesh_GPU interface implementation.
			bool create(const KLS_MeshDescription& description, const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& source) override;

			// Uploads the given CPU mesh data to the GPU mesh.
			// Returns false if the data is invalid or if the GPU mesh has not been created yet.
			bool upload(const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& source) override;

			// Cleans up the GPU mesh.
			// Returns false if the GPU mesh has not been created yet.
			bool cleanup() override;

		private:
			friend class KLS_Driver_Vulkan;

			KLS_Driver_Vulkan& m_Driver;

			VkBuffer m_VertexBuffer = VK_NULL_HANDLE;
			VkDeviceMemory m_VertexMemory = VK_NULL_HANDLE;

			VkBuffer m_IndexBuffer = VK_NULL_HANDLE;
			VkDeviceMemory m_IndexMemory = VK_NULL_HANDLE;

			VkDeviceSize m_VertexBufferSize = 0;
			VkDeviceSize m_IndexBufferSize = 0;

			uint32_t m_VertexCount = 0;
			uint32_t m_IndexCount = 0;
			uint32_t m_SubMeshCount = 0;

			uint64_t m_Revision = 0;
		};

	} // namespace core
} // namespace KLS
