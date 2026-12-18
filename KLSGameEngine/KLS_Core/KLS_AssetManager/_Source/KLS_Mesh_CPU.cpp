#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>

namespace KLS
{
	namespace core
	{
		// the "missing asset" placeholder. The GPU default is built from this too.
        KLS_Mesh_CPU::KLS_Mesh_CPU_Info KLS_Mesh_CPU::makeDefaultInfo()
        {
            KLS_Mesh_CPU::KLS_Mesh_CPU_Info m_Info;

            constexpr float m_HalfSize = 0.5f;

            // Front face: +Z
            m_Info.m_Vertices.push_back({ { -m_HalfSize, -m_HalfSize,  m_HalfSize },{ 0.0f,  0.0f,  1.0f },{ 0.0f, 1.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize, -m_HalfSize,  m_HalfSize },{ 0.0f,  0.0f,  1.0f },{ 1.0f, 1.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize,  m_HalfSize,  m_HalfSize },{ 0.0f,  0.0f,  1.0f },{ 1.0f, 0.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { -m_HalfSize,  m_HalfSize,  m_HalfSize },{ 0.0f,  0.0f,  1.0f },{ 0.0f, 0.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });

            // Back face: -Z
            m_Info.m_Vertices.push_back({ { m_HalfSize, -m_HalfSize, -m_HalfSize },{ 0.0f,  0.0f, -1.0f },{ 0.0f, 1.0f },{ -1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { -m_HalfSize, -m_HalfSize, -m_HalfSize },{ 0.0f,  0.0f, -1.0f },{ 1.0f, 1.0f },{ -1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { -m_HalfSize,  m_HalfSize, -m_HalfSize },{ 0.0f,  0.0f, -1.0f },{ 1.0f, 0.0f },{ -1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize,  m_HalfSize, -m_HalfSize },{ 0.0f,  0.0f, -1.0f },{ 0.0f, 0.0f },{ -1.0f, 0.0f, 0.0f, 1.0f } });

            // Right face: +X
            m_Info.m_Vertices.push_back({ { m_HalfSize, -m_HalfSize,  m_HalfSize },{ 1.0f,  0.0f,  0.0f },{ 0.0f, 1.0f },{ 0.0f, 0.0f, -1.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize, -m_HalfSize, -m_HalfSize },{ 1.0f,  0.0f,  0.0f },{ 1.0f, 1.0f },{ 0.0f, 0.0f, -1.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize,  m_HalfSize, -m_HalfSize },{ 1.0f,  0.0f,  0.0f },{ 1.0f, 0.0f },{ 0.0f, 0.0f, -1.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize,  m_HalfSize,  m_HalfSize },{ 1.0f,  0.0f,  0.0f },{ 0.0f, 0.0f },{ 0.0f, 0.0f, -1.0f, 1.0f } });

            // Left face: -X
            m_Info.m_Vertices.push_back({ { -m_HalfSize, -m_HalfSize, -m_HalfSize },{ -1.0f,  0.0f,  0.0f },{ 0.0f, 1.0f },{ 0.0f, 0.0f, 1.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { -m_HalfSize, -m_HalfSize,  m_HalfSize },{ -1.0f,  0.0f,  0.0f },{ 1.0f, 1.0f },{ 0.0f, 0.0f, 1.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { -m_HalfSize,  m_HalfSize,  m_HalfSize },{ -1.0f,  0.0f,  0.0f },{ 1.0f, 0.0f },{ 0.0f, 0.0f, 1.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { -m_HalfSize,  m_HalfSize, -m_HalfSize },{ -1.0f,  0.0f,  0.0f },{ 0.0f, 0.0f },{ 0.0f, 0.0f, 1.0f, 1.0f } });

            // Top face: +Y
            m_Info.m_Vertices.push_back({ { -m_HalfSize,  m_HalfSize,  m_HalfSize },{ 0.0f,  1.0f,  0.0f },{ 0.0f, 1.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize,  m_HalfSize,  m_HalfSize },{ 0.0f,  1.0f,  0.0f },{ 1.0f, 1.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize,  m_HalfSize, -m_HalfSize },{ 0.0f,  1.0f,  0.0f },{ 1.0f, 0.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { -m_HalfSize,  m_HalfSize, -m_HalfSize },{ 0.0f,  1.0f,  0.0f },{ 0.0f, 0.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });

            // Bottom face: -Y
            m_Info.m_Vertices.push_back({ { -m_HalfSize, -m_HalfSize, -m_HalfSize },{ 0.0f, -1.0f,  0.0f },{ 0.0f, 1.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize, -m_HalfSize, -m_HalfSize },{ 0.0f, -1.0f,  0.0f },{ 1.0f, 1.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { m_HalfSize, -m_HalfSize,  m_HalfSize },{ 0.0f, -1.0f,  0.0f },{ 1.0f, 0.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });
            m_Info.m_Vertices.push_back({ { -m_HalfSize, -m_HalfSize,  m_HalfSize },{ 0.0f, -1.0f,  0.0f },{ 0.0f, 0.0f },{ 1.0f, 0.0f, 0.0f, 1.0f } });

            // CCW triangle indices when viewed from outside each face.
            constexpr uint32_t m_FaceIndices[] =
            {
                 0,  1,  2,   0,  2,  3,   // Front
                 4,  5,  6,   4,  6,  7,   // Back
                 8,  9, 10,   8, 10, 11,   // Right
                12, 13, 14,  12, 14, 15,   // Left
                16, 17, 18,  16, 18, 19,   // Top
                20, 21, 22,  20, 22, 23    // Bottom
            };

            m_Info.m_Indices.assign(std::begin(m_FaceIndices), std::end(m_FaceIndices));

            // All three LODs initially use identical geometry.
            KLS_SubMesh m_SubMesh;
            m_SubMesh.m_LODs.reserve(3);

            for (uint32_t m_LODIndex = 0; m_LODIndex < 3; ++m_LODIndex)
            {
                KLS_MeshLOD m_LOD;
                m_LOD.m_IndexOffset = 0;
                m_LOD.m_IndexCount = static_cast<uint32_t>(m_Info.m_Indices.size());

                m_SubMesh.m_LODs.push_back(m_LOD);
            }

            m_Info.m_SubMeshes.push_back(std::move(m_SubMesh));

            return m_Info;
        }

		KLS_Mesh_CPU::KLS_Mesh_CPU() : KLS_Asset(KLS_UUID(), KLS_ASSET_TYPE::KLSAT_MESH_CPU) {}
		KLS_Mesh_CPU::KLS_Mesh_CPU(const KLS_UUID& uuid) : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_MESH_CPU) {}
		KLS_Mesh_CPU::~KLS_Mesh_CPU() { KLS_TRACE("Destroying KLS_Mesh_CPU {} '{}'", getUUID(), getName()); }

		bool KLS_Mesh_CPU::create(KLS_Mesh_CPU_Info MeshInfo)
		{
			if (!createData(std::move(MeshInfo))) { setStatus(KLS_ASSET_STATUS::KLSAS_FAILED); return false; }
			setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
			return KLS_SUCCESS;
		}

        bool KLS_Mesh_CPU::createData(KLS_Mesh_CPU_Info MeshInfo)
        {
            // Validate that the mesh contains vertex and index data.
            if (MeshInfo.m_Vertices.empty() || MeshInfo.m_Indices.empty() || MeshInfo.m_SubMeshes.empty())
            {
                KLS_WARN("Mesh '{}' has empty vertex, index, or submesh data", getName());
                return KLS_FAILURE;
            }

            if (!MeshInfo.m_SubMeshMaterialSources.empty() &&
                MeshInfo.m_SubMeshMaterialSources.size() != MeshInfo.m_SubMeshes.size())
            {
                KLS_WARN("Mesh '{}' has material-source metadata that does not match its submesh count", getName());
                return KLS_FAILURE;
            }

            // Triangle-list meshes must have complete triangles.
            if (MeshInfo.m_Indices.size() % 3 != 0)
            {
                KLS_WARN("Mesh '{}' has an index count that is not divisible by 3", getName());
                return KLS_FAILURE;
            }

            // Validate that every index references an existing vertex.
            const std::size_t m_VertexCount = MeshInfo.m_Vertices.size();

            for (const uint32_t m_Index : MeshInfo.m_Indices)
            {
                if (static_cast<std::size_t>(m_Index) >= m_VertexCount)
                {
                    KLS_WARN("Mesh '{}' contains an index referencing an invalid vertex", getName());
                    return KLS_FAILURE;
                }
            }

            // Every submesh must contain exactly three LODs.
            for (const KLS_SubMesh& m_SubMesh : MeshInfo.m_SubMeshes)
            {
                if (m_SubMesh.m_LODs.size() != 3)
                {
                    KLS_WARN("Mesh '{}' has a submesh that does not contain exactly 3 LODs", getName());
                    return KLS_FAILURE;
                }

                // Validate every LOD's index range.
                for (const KLS_MeshLOD& m_LOD : m_SubMesh.m_LODs)
                {
                    const std::size_t m_IndexOffset = m_LOD.m_IndexOffset;
                    const std::size_t m_IndexCount = m_LOD.m_IndexCount;

                    if (m_IndexCount == 0 ||
                        m_IndexOffset > MeshInfo.m_Indices.size() ||
                        m_IndexCount > MeshInfo.m_Indices.size() - m_IndexOffset)
                    {
                        KLS_WARN("Mesh '{}' has an invalid LOD index range", getName());
                        return KLS_FAILURE;
                    }

                    // Each LOD must contain complete triangles.
                    if (m_IndexCount % 3 != 0)
                    {
                        KLS_WARN("Mesh '{}' has an LOD index count that is not divisible by 3", getName());
                        return KLS_FAILURE;
                    }
                }
            }

            // An asset has one loader at a time, so the next revision number stays valid until it is published.
            MeshInfo.m_Revision = getRevision() + 1;

            m_Snapshot.store(
                std::make_shared<const KLS_Mesh_CPU_Info>(std::move(MeshInfo)),
                std::memory_order_release);

            publishRevision();

            return KLS_SUCCESS;
        }

		// Returns the latest published data, or null if none has been published. Safe from any thread.
		KLS_Mesh_CPU::KLS_Mesh_CPU_Snapshot KLS_Mesh_CPU::getSnapshot() const noexcept { return m_Snapshot.load(std::memory_order_acquire); }

		void KLS_Mesh_CPU::dump(const std::string& prestring) const
		{
			const auto m_Data = getSnapshot();
			if (m_Data == nullptr)
			{
				KLS_WARN("{} {} '{}' has no data", getUUID(), prestring, getName());
				return;
			}
			KLS_INFO("{} {} '{}'", getUUID(), prestring, getName());
		}

	}
}
