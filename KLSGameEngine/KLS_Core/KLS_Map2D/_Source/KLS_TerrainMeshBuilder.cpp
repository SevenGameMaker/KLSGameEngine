#include <KLS_Core/KLS_Map2D/_Include/KLS_TerrainMeshBuilder.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>
#include <cmath>

namespace KLS::core
{
    bool KLS_TerrainMeshBuilder::BuildTileInfo(const KLS::KLS_TerrainTile& tile, KLS_Mesh_CPU::KLS_Mesh_CPU_Info& out)
    {
        out.m_Vertices.clear();
        out.m_Indices.clear();
        out.m_SubMeshes.clear();
        out.m_SubMeshMaterialSources.clear();

        const int32_t N = KLS::TERRAIN_SAMPLES_PER_TILE; // 129
        const float sample_spacing = static_cast<float>(KLS::TERRAIN_SAMPLE_SPACING_UNITS) / static_cast<float>(KLS::COORD_SCALE); // 1.0f

        const float origin_x = static_cast<float>(tile.m_coord.m_x) * KLS::TERRAIN_TILE_SIZE_METERS;
        const float origin_z = static_cast<float>(tile.m_coord.m_z) * KLS::TERRAIN_TILE_SIZE_METERS;

        out.m_Vertices.reserve(static_cast<size_t>(N) * N);

        // 1. Vertices
        for (int32_t z = 0; z < N; ++z)
        {
            for (int32_t x = 0; x < N; ++x)
            {
                const KLS::KLS_TerrainSample& sample = tile.GetSample(x, z);
                const float py = static_cast<float>(sample.m_elevation_mm) / 1000.0f;
                const float px = origin_x + static_cast<float>(x) * sample_spacing;
                const float pz = origin_z + static_cast<float>(z) * sample_spacing;

                const int32_t xL = (x > 0) ? x - 1 : 0;
                const int32_t xR = (x < N - 1) ? x + 1 : N - 1;
                const int32_t zD = (z > 0) ? z - 1 : 0;
                const int32_t zU = (z < N - 1) ? z + 1 : N - 1;

                const float hL = static_cast<float>(tile.GetSample(xL, z).m_elevation_mm) / 1000.0f;
                const float hR = static_cast<float>(tile.GetSample(xR, z).m_elevation_mm) / 1000.0f;
                const float hD = static_cast<float>(tile.GetSample(x, zD).m_elevation_mm) / 1000.0f;
                const float hU = static_cast<float>(tile.GetSample(x, zU).m_elevation_mm) / 1000.0f;

                const float dx = (hR - hL) / (2.0f * sample_spacing);
                const float dz = (hU - hD) / (2.0f * sample_spacing);

                float nx = -dx;
                float ny = 1.0f;
                float nz = -dz;
                const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
                if (len > 1e-6f) { nx /= len; ny /= len; nz /= len; }

                KLS_Vertex v;
                v.m_Position = glm::vec3(px, py, pz);
                v.m_Normal = glm::vec3(nx, ny, nz);
                v.m_UV = glm::vec2(static_cast<float>(x) / static_cast<float>(N - 1),
                    static_cast<float>(z) / static_cast<float>(N - 1));
                v.m_Tangent = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
                out.m_Vertices.push_back(v);
            }
        }

        // 2. Indices (2 triangles per quad)
        out.m_Indices.reserve(static_cast<size_t>(N - 1) * (N - 1) * 6);
        for (int32_t z = 0; z < N - 1; ++z)
        {
            for (int32_t x = 0; x < N - 1; ++x)
            {
                const uint32_t i0 = static_cast<uint32_t>(z * N + x);
                const uint32_t i1 = i0 + 1;
                const uint32_t i2 = i0 + N;
                const uint32_t i3 = i2 + 1;

                out.m_Indices.push_back(i0);
                out.m_Indices.push_back(i2);
                out.m_Indices.push_back(i1);

                out.m_Indices.push_back(i1);
                out.m_Indices.push_back(i2);
                out.m_Indices.push_back(i3);
            }
        }

        // 3. Single submesh, always 3 LODs (LOD1 and LOD2 currently reference the same range as LOD0)
        const uint32_t total_indices = static_cast<uint32_t>(out.m_Indices.size());
        KLS_SubMesh sub;
        sub.m_LODs.resize(3);
        for (uint32_t lod = 0; lod < 3; ++lod)
        {
            sub.m_LODs[lod].m_IndexOffset = 0;
            sub.m_LODs[lod].m_IndexCount = total_indices;
        }
        out.m_SubMeshes.push_back(sub);

        return true;
    }

    KLS_AssetId KLS_TerrainMeshBuilder::CreateRuntimeMeshAsset(
        KLS_AssetManager* assetManager,
        const KLS::KLS_TerrainTile& tile,
        const std::string& assetName)
    {
        if (!assetManager) return {};

        KLS_Mesh_CPU::KLS_Mesh_CPU_Info info;
        if (!BuildTileInfo(tile, info)) return {};

        KLS_UUID uuid = assetManager->allocateUuid();
        auto meshCpu = std::make_shared<KLS_Mesh_CPU>(uuid);
        meshCpu->setName(assetName);

        if (!meshCpu->createData(info))
        {
            KLS_ERROR("TerrainMeshBuilder: failed to create CPU mesh data for '{0}'", assetName);
            return {};
        }

        // Mark asset as loaded so registerRuntimeAsset accepts it
        meshCpu->setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);

        KLS_AssetId assetId = assetManager->registerRuntimeAsset(meshCpu);
        if (!assetId.isValid())
        {
            KLS_ERROR("TerrainMeshBuilder: failed to register runtime mesh asset '{0}'", assetName);
            return {};
        }

        return assetId;
    }
}