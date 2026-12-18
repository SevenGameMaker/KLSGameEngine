#pragma once

#include <KLS_Core/_Include/KLS_MeshTypes.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>

namespace KLS
{
	namespace core
	{
		// GPU representation of a Mesh asset. The GPU Mesh is created from the CPU Mesh data.
		class KLS_Mesh_GPU : public KLS_Asset
		{
		public:
			// class constructor and destructor. The default constructor is for the "missing asset" placeholder.
			~KLS_Mesh_GPU() override = default;
			KLS_Mesh_GPU(const KLS_Mesh_GPU&) = delete;
			KLS_Mesh_GPU& operator=(const KLS_Mesh_GPU&) = delete;

			// Creates a GPU Mesh from the given description and CPU Mesh data. Returns false if the description or data is invalid.
			virtual bool create(const KLS_MeshDescription& description, const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& source) = 0;

			// Uploads the given CPU Mesh data to the GPU Mesh. Returns false if the data is invalid or if the GPU Mesh has not been created yet.
			virtual bool upload(const KLS_Mesh_CPU::KLS_Mesh_CPU_Info& source) = 0;

			// Cleans up the GPU mesh and returns the base cleanup cascade sentinel.
			virtual bool cleanup() { return KLS_FAILURE; }

			// Returns the description of the GPU Mesh. Safe from any thread.
			const KLS_MeshDescription& getDescription() const noexcept { return m_Description; }

		protected:
			explicit KLS_Mesh_GPU(const KLS_UUID& uuid);
			KLS_MeshDescription m_Description{};
		};

	} // namespace core
} // namespace KLS
