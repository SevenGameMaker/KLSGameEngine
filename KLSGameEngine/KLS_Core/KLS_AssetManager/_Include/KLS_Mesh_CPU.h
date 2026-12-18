// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_MeshTypes.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_Mesh_CPU class
		*
		*/
		struct KLS_MeshSubMeshMaterialSource final
		{
			std::string m_Name;
			std::string m_DiffuseTexturePath;
		};

		class KLS_Mesh_CPU : public KLS_Asset
		{
		public:
			struct KLS_Mesh_CPU_Info
			{
				std::vector<KLS_Vertex> m_Vertices;
				std::vector<uint32_t> m_Indices;
				std::vector<KLS_SubMesh> m_SubMeshes;
				// Optional imported source material metadata, indexed like m_SubMeshes.
				std::vector<KLS_MeshSubMeshMaterialSource> m_SubMeshMaterialSources;

				// assigned when the data is published; 0 means never published
				std::uint64_t m_Revision = 0; // the revision number of the Mesh data; incremented each time the data is published
			};

			// Published data is immutable. A reload swaps in a new snapshot; readers keep the one they hold.
			using KLS_Mesh_CPU_Snapshot = std::shared_ptr<const KLS_Mesh_CPU_Info>;

		private:
			// The latest published data, or null if none has been published. Safe from any thread.
			std::atomic<KLS_Mesh_CPU_Snapshot> m_Snapshot;

		public:
			// class constructor and destructor. The default constructor is for the "missing asset" placeholder.
			KLS_Mesh_CPU();
			explicit KLS_Mesh_CPU(const KLS_UUID& uuid);
			~KLS_Mesh_CPU() override;

			// the "missing asset" placeholder. The GPU default is built from this too.
			static KLS_Mesh_CPU_Info makeDefaultInfo();

			// Creates a Mesh from the given info.
			// Returns false if the info is invalid.
			bool create(KLS_Mesh_CPU_Info meshInfo);

			// Creates and publishes new CPU mesh data.
			// Returns false if the info is invalid.
			bool createData(KLS_Mesh_CPU_Info meshInfo);

			// Returns the latest published data, or null if none has been published. Safe from any thread.
			KLS_Mesh_CPU_Snapshot getSnapshot() const noexcept;

			// Dumps the Mesh info to the log for debugging. Safe from any thread.
			virtual void dump(const std::string& prestring) const;
		};


	} // end core
} // end KLS