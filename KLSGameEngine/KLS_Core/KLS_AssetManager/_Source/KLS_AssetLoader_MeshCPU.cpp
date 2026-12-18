
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_MeshCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetPathUtils.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/material.h>

#include <meshoptimizer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace KLS
{
    namespace core
    {
        namespace
        {
            constexpr uint32_t KLS_MESH_LOD_COUNT = 3;
            constexpr float KLS_MESH_LOD1_RATIO = 1;// 0.50f;
            constexpr float KLS_MESH_LOD2_RATIO = 1;// 0.25f;
            constexpr float KLS_MESH_LOD_SIMPLIFY_ERROR = 0.02f;
            constexpr size_t KLS_MAX_MESH_VERTICES = static_cast<size_t>(std::numeric_limits<uint32_t>::max());

            // Returns a normalized vector, or a safe fallback for invalid input.
            glm::vec3 SafeNormalize(const glm::vec3& m_Vector, const glm::vec3& m_Fallback)
            {
                const float m_LengthSquared = glm::dot(m_Vector, m_Vector);
                if (!std::isfinite(m_LengthSquared) || m_LengthSquared < 1.0e-12f) { return m_Fallback; }
                return m_Vector / std::sqrt(m_LengthSquared);
            }

            // Creates a tangent orthogonal to the supplied normal.
            glm::vec3 MakeFallbackTangent(const glm::vec3& m_Normal)
            {
                const glm::vec3 m_Axis = std::abs(m_Normal.y) < 0.999f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
                return SafeNormalize(glm::cross(m_Axis, m_Normal), glm::vec3(1.0f, 0.0f, 0.0f));
            }

            // Appends a local index range to the shared index buffer.
            // Converts local vertex indices into mesh-wide vertex indices.
            bool AppendIndices(KLS_Mesh_CPU::KLS_Mesh_CPU_Info& MeshInfo, const std::vector<uint32_t>& LocalIndices, uint32_t VertexOffset,KLS_MeshLOD& LOD)
            {
                if (LocalIndices.empty() || LocalIndices.size() > std::numeric_limits<uint32_t>::max()) { return KLS_FAILURE; }
                if (MeshInfo.m_Indices.size() > std::numeric_limits<uint32_t>::max() - LocalIndices.size()) { return KLS_FAILURE; }
                LOD.m_IndexOffset = static_cast<uint32_t>(MeshInfo.m_Indices.size());
                LOD.m_IndexCount = static_cast<uint32_t>(LocalIndices.size());
                for (const uint32_t m_Index : LocalIndices) { MeshInfo.m_Indices.push_back(VertexOffset + m_Index); }
                return KLS_SUCCESS;
            }

            // Appends another LOD using an existing index range.
            // No additional index data is allocated.
            void DuplicateLOD(const KLS_MeshLOD& SourceLOD, KLS_MeshLOD& DestinationLOD)
            {
                DestinationLOD.m_IndexOffset = SourceLOD.m_IndexOffset;
                DestinationLOD.m_IndexCount = SourceLOD.m_IndexCount;
            }

            // Generates three LODs for one imported Assimp mesh.
            bool GenerateLODs(KLS_Mesh_CPU::KLS_Mesh_CPU_Info& MeshInfo,const std::vector<uint32_t>& LocalIndices,uint32_t VertexOffset,uint32_t VertexCount,KLS_SubMesh& SubMesh)
            {
                if (LocalIndices.empty() || LocalIndices.size() % 3 != 0 || VertexCount == 0) { return KLS_FAILURE; }
                SubMesh.m_LODs.clear();
                SubMesh.m_LODs.reserve(KLS_MESH_LOD_COUNT);

                // LOD 0: original geometry.
                KLS_MeshLOD m_LOD0;

                if (!AppendIndices(MeshInfo, LocalIndices, VertexOffset, m_LOD0)) { return KLS_FAILURE; }

                SubMesh.m_LODs.push_back(m_LOD0);

                // Build LOD 1 and LOD 2 from the original local indices.
                const std::array<float, 2> m_Ratios =
                {
                    KLS_MESH_LOD1_RATIO,
                    KLS_MESH_LOD2_RATIO
                };

                for (const float m_Ratio : m_Ratios)
                {
                    const KLS_MeshLOD& m_PreviousLOD = SubMesh.m_LODs.back();

                    KLS_MeshLOD m_LOD;

                    const size_t m_OriginalTriangleCount = LocalIndices.size() / 3;

                    const size_t m_TargetTriangleCount = std::max<size_t>(1, static_cast<size_t>(static_cast<double>(m_OriginalTriangleCount) * m_Ratio));

                    const size_t m_TargetIndexCount = m_TargetTriangleCount * 3;

                    // A mesh containing only one triangle cannot be
                    // simplified further while retaining valid triangles.
                    if (m_TargetIndexCount >= LocalIndices.size())
                    {
                        DuplicateLOD(m_PreviousLOD, m_LOD);
                        SubMesh.m_LODs.push_back(m_LOD);
                        continue;
                    }

                    std::vector<uint32_t> m_SimplifiedIndices(m_TargetIndexCount);

                    const KLS_Vertex* m_Vertices = MeshInfo.m_Vertices.data() + VertexOffset;

                    // KLS_Vertex::m_Position is the first member.
                    const size_t m_SimplifiedIndexCount =
                        meshopt_simplify(
                            m_SimplifiedIndices.data(),
                            LocalIndices.data(),
                            LocalIndices.size(),
                            &m_Vertices[0].m_Position.x,
                            VertexCount,
                            sizeof(KLS_Vertex),
                            m_TargetIndexCount,
                            KLS_MESH_LOD_SIMPLIFY_ERROR);

                    // Reject invalid or ineffective simplification.
                    if (m_SimplifiedIndexCount < 3 || m_SimplifiedIndexCount % 3 != 0 || m_SimplifiedIndexCount >= m_PreviousLOD.m_IndexCount)
                    {
                        DuplicateLOD(m_PreviousLOD, m_LOD);
                        SubMesh.m_LODs.push_back(m_LOD);
                        continue;
                    }

                    m_SimplifiedIndices.resize(m_SimplifiedIndexCount);

                    if (!AppendIndices(MeshInfo, m_SimplifiedIndices, VertexOffset, m_LOD)) { return KLS_FAILURE; }

                    SubMesh.m_LODs.push_back(m_LOD);
                }

                return SubMesh.m_LODs.size() == KLS_MESH_LOD_COUNT ? KLS_SUCCESS : KLS_FAILURE;
            }

            // Imports one Assimp mesh into the shared CPU mesh data.
            bool ImportMesh(const aiMesh& SourceMesh, const aiScene& Scene, KLS_Mesh_CPU::KLS_Mesh_CPU_Info& MeshInfo)
            {
                if (SourceMesh.mNumVertices == 0 || SourceMesh.mVertices == nullptr)
                {
                    KLS_WARN("Assimp mesh contains no vertices");
                    return KLS_FAILURE;
                }

                if (SourceMesh.mNumVertices > KLS_MAX_MESH_VERTICES || MeshInfo.m_Vertices.size() >
                    KLS_MAX_MESH_VERTICES - SourceMesh.mNumVertices)
                {
                    KLS_WARN("Imported mesh exceeds the supported vertex count");
                    return KLS_FAILURE;
                }

                const uint32_t m_VertexOffset = static_cast<uint32_t>(MeshInfo.m_Vertices.size());

                const uint32_t m_VertexCount = SourceMesh.mNumVertices;

                // Convert Assimp vertices into the engine vertex format.
                for (uint32_t m_Index = 0; m_Index < SourceMesh.mNumVertices; ++m_Index)
                {
                    const aiVector3D& m_Position = SourceMesh.mVertices[m_Index];

                    glm::vec3 m_Normal(0.0f, 1.0f, 0.0f);

                    if (SourceMesh.HasNormals())
                    {
                        const aiVector3D& m_SourceNormal = SourceMesh.mNormals[m_Index];

                        m_Normal = SafeNormalize(glm::vec3(m_SourceNormal.x, m_SourceNormal.y, m_SourceNormal.z), glm::vec3(0.0f, 1.0f, 0.0f));
                    }

                    glm::vec2 m_UV(0.0f);

                    if (SourceMesh.HasTextureCoords(0))
                    {
                        m_UV = glm::vec2(SourceMesh.mTextureCoords[0][m_Index].x, SourceMesh.mTextureCoords[0][m_Index].y);
                    }

                    glm::vec3 m_Tangent = MakeFallbackTangent(m_Normal);

                    float m_Handedness = 1.0f;

                    if (SourceMesh.HasTangentsAndBitangents())
                    {
                        const aiVector3D& m_SourceTangent = SourceMesh.mTangents[m_Index];
                        const aiVector3D& m_SourceBitangent = SourceMesh.mBitangents[m_Index];

                        m_Tangent = SafeNormalize(glm::vec3(m_SourceTangent.x, m_SourceTangent.y, m_SourceTangent.z) - m_Normal * glm::dot(m_Normal,glm::vec3(m_SourceTangent.x,m_SourceTangent.y,m_SourceTangent.z)), MakeFallbackTangent(m_Normal));
                        const glm::vec3 m_Bitangent(m_SourceBitangent.x,m_SourceBitangent.y,m_SourceBitangent.z);
                        if (glm::dot(glm::cross(m_Normal, m_Tangent), m_Bitangent) < 0.0f) { m_Handedness = -1.0f; }
                    }

                    KLS_Vertex m_Vertex{};

                    m_Vertex.m_Position = glm::vec3(m_Position.x, m_Position.y, m_Position.z);
                    m_Vertex.m_Normal = m_Normal;
                    m_Vertex.m_UV = m_UV;
                    m_Vertex.m_Tangent = glm::vec4(m_Tangent,m_Handedness);

                    MeshInfo.m_Vertices.push_back(m_Vertex);
                }

                // Build the original local index list.
                std::vector<uint32_t> m_LocalIndices;

                for (uint32_t m_FaceIndex = 0; m_FaceIndex < SourceMesh.mNumFaces; ++m_FaceIndex)
                {
                    const aiFace& m_Face = SourceMesh.mFaces[m_FaceIndex];

                    // Triangulation is requested from Assimp.
                    if (m_Face.mNumIndices != 3 || m_Face.mIndices == nullptr)
                    {
                        KLS_WARN("Imported mesh contains a non-triangle face");
                        return KLS_FAILURE;
                    }

                    for (uint32_t m_Index = 0; m_Index < m_Face.mNumIndices; ++m_Index)
                    {
                        const uint32_t m_VertexIndex = m_Face.mIndices[m_Index];

                        if (m_VertexIndex >= m_VertexCount)
                        {
                            KLS_WARN("Imported mesh contains an invalid vertex index");
                            return KLS_FAILURE;
                        }

                        m_LocalIndices.push_back(m_VertexIndex);
                    }
                }

                if (m_LocalIndices.empty())
                {
                    KLS_WARN("Imported mesh contains no triangle indices");
                    return KLS_FAILURE;
                }

                // Create a submesh and generate all three LODs.
                KLS_SubMesh m_SubMesh;

                if (!GenerateLODs(MeshInfo, m_LocalIndices, m_VertexOffset, m_VertexCount, m_SubMesh))
                {
                    KLS_WARN("Unable to generate mesh LODs");
                    return KLS_FAILURE;
                }

                MeshInfo.m_SubMeshes.push_back(std::move(m_SubMesh));

                KLS_MeshSubMeshMaterialSource materialSource;
                if (SourceMesh.mMaterialIndex < Scene.mNumMaterials && Scene.mMaterials != nullptr &&
                    Scene.mMaterials[SourceMesh.mMaterialIndex] != nullptr)
                {
                    const aiMaterial* material = Scene.mMaterials[SourceMesh.mMaterialIndex];
                    aiString materialName;
                    if (material->Get(AI_MATKEY_NAME, materialName) == AI_SUCCESS)
                        materialSource.m_Name = materialName.C_Str();
                    aiString diffuseTexture;
                    if (material->GetTextureCount(aiTextureType_DIFFUSE) > 0 &&
                        material->GetTexture(aiTextureType_DIFFUSE, 0, &diffuseTexture) == AI_SUCCESS)
                        materialSource.m_DiffuseTexturePath = diffuseTexture.C_Str();
                }
                MeshInfo.m_SubMeshMaterialSources.push_back(std::move(materialSource));

                return KLS_SUCCESS;
            }
        }

        KLS_ASSET_TYPE KLS_AssetLoader_MeshCPU::getAssetType() const noexcept
        {
            return KLS_ASSET_TYPE::KLSAT_MESH_CPU;
        }

        bool KLS_AssetLoader_MeshCPU::supports(
            const std::filesystem::path& path) const
        {
            const std::wstring m_Extension = LowerExtension(path);

            return m_Extension == L".obj" ||
                m_Extension == L".fbx" ||
                m_Extension == L".gltf" ||
                m_Extension == L".glb" ||
                m_Extension == L".dae" ||
                m_Extension == L".3ds" ||
                m_Extension == L".ply" ||
                m_Extension == L".stl" ||
                m_Extension == L".blend" ||
                m_Extension == L".x" ||
                m_Extension == L".ase" ||
                m_Extension == L".ifc";
        }

        std::unique_ptr<KLS_Asset> KLS_AssetLoader_MeshCPU::createAsset(const KLS_UUID& uuid) const
        {
            return std::make_unique<KLS_Mesh_CPU>(uuid);
        }

        std::unique_ptr<KLS_Asset> KLS_AssetLoader_MeshCPU::createDefaultAsset() const
        {
            auto m_Mesh = std::make_unique<KLS_Mesh_CPU>(KLS_UUID());

            if (!m_Mesh->create(KLS_Mesh_CPU::makeDefaultInfo()))
            {
                KLS_WARN("Unable to create default CPU mesh asset");
                return nullptr;
            }

            m_Mesh->setName("Default Mesh");

            return m_Mesh;
        }

        bool KLS_AssetLoader_MeshCPU::load( const std::filesystem::path& path, KLS_Asset& asset) const
        {
            auto* m_Mesh = dynamic_cast<KLS_Mesh_CPU*>(&asset);

            if (m_Mesh == nullptr)
            {
                KLS_ERROR("Mesh loader received a non-CPU-mesh asset");
                return KLS_FAILURE;
            }

            Assimp::Importer m_Importer;

            const aiScene* m_Scene = m_Importer.ReadFile(
                path.string(),
                aiProcess_Triangulate |
                aiProcess_JoinIdenticalVertices |
                aiProcess_GenSmoothNormals |
                aiProcess_CalcTangentSpace |
                aiProcess_ImproveCacheLocality |
                aiProcess_ValidateDataStructure |
                aiProcess_PreTransformVertices);

            if (m_Scene == nullptr ||
                (m_Scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) != 0 ||
                m_Scene->mNumMeshes == 0 ||
                m_Scene->mMeshes == nullptr)
            {
                KLS_WARN("Unable to import mesh '{}': {}", path.string(), m_Importer.GetErrorString());
                return KLS_FAILURE;
            }

            KLS_Mesh_CPU::KLS_Mesh_CPU_Info m_Info;

            // Each imported Assimp mesh becomes one engine submesh.
            for (uint32_t m_Index = 0; m_Index < m_Scene->mNumMeshes; ++m_Index)
            {
                const aiMesh* m_SourceMesh = m_Scene->mMeshes[m_Index];

                if (m_SourceMesh == nullptr)
                {
                    KLS_WARN("Mesh '{}' contains a null imported mesh", path.string());
                    return KLS_FAILURE;
                }

                if (!ImportMesh(*m_SourceMesh, *m_Scene, m_Info))
                {
                    KLS_WARN("Unable to process imported mesh '{}'", path.string());
                    return KLS_FAILURE;
                }
                const auto& material = m_Info.m_SubMeshMaterialSources.back();
                KLS_INFO("Imported '{}' submesh {} material '{}' diffuse texture '{}'", path.filename().string(),
                    m_Info.m_SubMeshes.size() - 1, material.m_Name, material.m_DiffuseTexturePath);
            }

            if (m_Info.m_Vertices.empty() || m_Info.m_Indices.empty() || m_Info.m_SubMeshes.empty())
            {
                KLS_WARN("Imported mesh '{}' contains no usable geometry", path.string());
                return KLS_FAILURE;
            }

            // Publish the completed mesh as one immutable CPU snapshot.
            // createData() performs the final validation and revision update.
            return m_Mesh->createData(std::move(m_Info));
        }

    } // namespace core
} // namespace KLS
