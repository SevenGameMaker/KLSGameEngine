#include <KLS_Core/KLS_Renderer/_Include/KLS_TerrainSystem.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace KLS::core
{
    namespace
    {
        constexpr float k_MinimumTerrainExtent = 0.01f;
        constexpr std::size_t k_MaxTerrainPatchCount = 16384;

        float proceduralHeight(float x, float z) noexcept
        {
            return std::sin(x * 0.045f) * std::cos(z * 0.052f) * 4.0f +
                std::sin((x + z) * 0.025f) * 2.0f;
        }

        float sampleTexture(const KLS_Texture_CPU::KLS_Texture_CPU_Info& texture, float u, float v) noexcept
        {
            if (texture.m_Width <= 0 || texture.m_Height <= 0 || texture.m_Channels <= 0 ||
                texture.m_DataType != KLS_TEXTURE_DATA_TYPE::UNORM8 || texture.m_TextureData.empty()) return 0.5f;
            const float px = std::clamp(u, 0.0f, 1.0f) * static_cast<float>(texture.m_Width - 1);
            const float py = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(texture.m_Height - 1);
            const int x0 = static_cast<int>(px), y0 = static_cast<int>(py);
            const int x1 = (std::min)(x0 + 1, texture.m_Width - 1);
            const int y1 = (std::min)(y0 + 1, texture.m_Height - 1);
            const float fx = px - static_cast<float>(x0), fy = py - static_cast<float>(y0);
            const std::size_t channels = static_cast<std::size_t>(texture.m_Channels);
            const std::size_t rowPitch = texture.m_RowPitch != 0 ? texture.m_RowPitch :
                static_cast<std::size_t>(texture.m_Width) * channels;
            const auto value = [&](int x, int y)
            {
                const std::size_t offset = static_cast<std::size_t>(y) * rowPitch + static_cast<std::size_t>(x) * channels;
                return offset < texture.m_TextureData.size() ? static_cast<float>(texture.m_TextureData[offset]) / 255.0f : 0.5f;
            };
            const float a = value(x0, y0) * (1.0f - fx) + value(x1, y0) * fx;
            const float b = value(x0, y1) * (1.0f - fx) + value(x1, y1) * fx;
            return a * (1.0f - fy) + b * fy;
        }
    }

    bool KLS_TerrainInstanceSystem::prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output,
        std::string& error)
    {
        error.clear();
        auto* application = getApplication();
        auto* levels = application != nullptr ? application->getLevelManager() : nullptr;
        auto* level = levels != nullptr ? levels->getActiveLevel() : nullptr;
        auto* world = level != nullptr ? level->getECSWorld() : nullptr;
        if (world == nullptr) { error = "Terrain instance extraction has no active ECS world"; return false; }

        auto& scene = output.emplace<KLS_TerrainSceneData>();
        const bool collected = world->forEach<KLSC_Terrain, KLSC_Transform>(
            [&scene, application](KLS_Entity entity, const KLSC_Terrain& component, const KLSC_Transform& transform)
            {
                if (component.m_Enabled == 0 || !component.m_HeightmapAsset.isValid()) return;
                if (!std::isfinite(component.m_WorldSizeX) || !std::isfinite(component.m_WorldSizeZ) ||
                    !std::isfinite(component.m_HeightScale) || !std::isfinite(component.m_PatchWorldSize) ||
                    component.m_WorldSizeX < k_MinimumTerrainExtent || component.m_WorldSizeZ < k_MinimumTerrainExtent ||
                    component.m_PatchWorldSize < k_MinimumTerrainExtent) return;

                const double patchesX = std::ceil(static_cast<double>(component.m_WorldSizeX) / component.m_PatchWorldSize);
                const double patchesZ = std::ceil(static_cast<double>(component.m_WorldSizeZ) / component.m_PatchWorldSize);
                if (patchesX * patchesZ > static_cast<double>(k_MaxTerrainPatchCount))
                {
                    KLS_WARN("Terrain instance exceeds the per-instance patch limit; skipping it");
                    return;
                }

                KLS_TerrainInstanceFrameData instance;
                instance.m_Entity = entity;
                instance.m_HeightmapAsset = component.m_HeightmapAsset;
                instance.m_MaterialAsset = component.m_MaterialAsset;
                instance.m_Transform = transform;
                instance.m_WorldSizeX = component.m_WorldSizeX;
                instance.m_WorldSizeZ = component.m_WorldSizeZ;
                instance.m_HeightScale = component.m_HeightScale;
                instance.m_PatchWorldSize = component.m_PatchWorldSize;

                auto* assets = application->getAssetManager();
                auto texture = assets != nullptr ? assets->getTexture(component.m_HeightmapAsset) : nullptr;
                const auto snapshot = texture ? texture->getSnapshot() : nullptr;
                if (snapshot && snapshot->m_Width > 0 && snapshot->m_Height > 0 &&
                    snapshot->m_DataType == KLS_TEXTURE_DATA_TYPE::UNORM8)
                {
                    instance.m_UsesHeightmap = true;
                    for (std::uint32_t y = 0; y < KLS_TERRAIN_HEIGHT_SAMPLES; ++y)
                        for (std::uint32_t x = 0; x < KLS_TERRAIN_HEIGHT_SAMPLES; ++x)
                        {
                            const float u = static_cast<float>(x) / static_cast<float>(KLS_TERRAIN_HEIGHT_SAMPLES - 1);
                            const float v = static_cast<float>(y) / static_cast<float>(KLS_TERRAIN_HEIGHT_SAMPLES - 1);
                            instance.m_HeightSamples[static_cast<std::size_t>(y) * KLS_TERRAIN_HEIGHT_SAMPLES + x] =
                                sampleTexture(*snapshot, u, v);
                        }
                }
                scene.m_Instances.push_back(std::move(instance));
            });
        if (!collected) { error = "KLS ECS terrain query failed"; return false; }

        auto& patchSet = output.emplace<KLS_TerrainPatchSet>();
        for (const KLS_TerrainInstanceFrameData& instance : scene.m_Instances)
        {
            const auto countX = static_cast<std::uint32_t>(std::ceil(instance.m_WorldSizeX / instance.m_PatchWorldSize));
            const auto countZ = static_cast<std::uint32_t>(std::ceil(instance.m_WorldSizeZ / instance.m_PatchWorldSize));
            for (std::uint32_t z = 0; z < countZ; ++z)
                for (std::uint32_t x = 0; x < countX; ++x)
                {
                    const float localX = static_cast<float>(x) * instance.m_PatchWorldSize;
                    const float localZ = static_cast<float>(z) * instance.m_PatchWorldSize;
                    patchSet.m_Patches.push_back({ &instance, localX, localZ,
                        (std::min)(instance.m_PatchWorldSize, instance.m_WorldSizeX - localX),
                        (std::min)(instance.m_PatchWorldSize, instance.m_WorldSizeZ - localZ) });
                }
        }
        return true;
    }

    float KLS_TerrainVisibilityLodSystem::sampleHeight(const KLS_TerrainInstanceFrameData& instance,
        float localX, float localZ) noexcept
    {
        if (!instance.m_UsesHeightmap)
            return proceduralHeight(localX - instance.m_WorldSizeX * 0.5f, localZ - instance.m_WorldSizeZ * 0.5f) *
                (instance.m_HeightScale / 8.0f);
        const float fx = std::clamp(localX / instance.m_WorldSizeX, 0.0f, 1.0f) * (KLS_TERRAIN_HEIGHT_SAMPLES - 1);
        const float fz = std::clamp(localZ / instance.m_WorldSizeZ, 0.0f, 1.0f) * (KLS_TERRAIN_HEIGHT_SAMPLES - 1);
        const auto x0 = static_cast<std::uint32_t>(fx), z0 = static_cast<std::uint32_t>(fz);
        const auto x1 = (std::min)(x0 + 1, KLS_TERRAIN_HEIGHT_SAMPLES - 1);
        const auto z1 = (std::min)(z0 + 1, KLS_TERRAIN_HEIGHT_SAMPLES - 1);
        const float tx = fx - static_cast<float>(x0), tz = fz - static_cast<float>(z0);
        const auto at = [&instance](std::uint32_t x, std::uint32_t z)
        { return instance.m_HeightSamples[static_cast<std::size_t>(z) * KLS_TERRAIN_HEIGHT_SAMPLES + x]; };
        const float top = at(x0, z0) * (1.0f - tx) + at(x1, z0) * tx;
        const float bottom = at(x0, z1) * (1.0f - tx) + at(x1, z1) * tx;
        return ((top * (1.0f - tz) + bottom * tz) - 0.5f) * instance.m_HeightScale;
    }

    std::array<float, 3> KLS_TerrainVisibilityLodSystem::toWorld(
        const KLS_TerrainInstanceFrameData& instance, float x, float y, float z) noexcept
    {
        x *= instance.m_Transform.m_Scale[0];
        y *= instance.m_Transform.m_Scale[1];
        z *= instance.m_Transform.m_Scale[2];
        const auto& q = instance.m_Transform.m_Rotation;
        const float tx = 2.0f * (q[1] * z - q[2] * y);
        const float ty = 2.0f * (q[2] * x - q[0] * z);
        const float tz = 2.0f * (q[0] * y - q[1] * x);
        return {
            instance.m_Transform.m_Translation[0] + x + q[3] * tx + q[1] * tz - q[2] * ty,
            instance.m_Transform.m_Translation[1] + y + q[3] * ty + q[2] * tx - q[0] * tz,
            instance.m_Transform.m_Translation[2] + z + q[3] * tz + q[0] * ty - q[1] * tx
        };
    }

    bool KLS_TerrainVisibilityLodSystem::isVisible(const KLS_TerrainPatch& patch,
        const KLS_RenderViewContext& view) noexcept
    {
        std::array<float, 16> vp{};
        for (std::size_t c = 0; c < 4; ++c)
            for (std::size_t r = 0; r < 4; ++r)
                for (std::size_t k = 0; k < 4; ++k)
                    vp[c * 4 + r] += view.m_ProjectionMatrix[k * 4 + r] * view.m_ViewMatrix[c * 4 + k];

        bool left = true, right = true, bottom = true, top = true, nearPlane = true, farPlane = true;
        const float verticalExtent = std::abs(patch.m_Instance->m_HeightScale);
        for (std::uint32_t corner = 0; corner < 8; ++corner)
        {
            const float x = patch.m_LocalX + ((corner & 1u) ? patch.m_SizeX : 0.0f);
            const float z = patch.m_LocalZ + ((corner & 4u) ? patch.m_SizeZ : 0.0f);
            const float y = (corner & 2u) ? verticalExtent : -verticalExtent;
            auto world = toWorld(*patch.m_Instance, x, y, z);
            if ((corner & 2u) == 0) world[1] -= 8.0f; // Include the world-space edge skirt in the bounds.
            const float cx = vp[0] * world[0] + vp[4] * world[1] + vp[8] * world[2] + vp[12];
            const float cy = vp[1] * world[0] + vp[5] * world[1] + vp[9] * world[2] + vp[13];
            const float cz = vp[2] * world[0] + vp[6] * world[1] + vp[10] * world[2] + vp[14];
            const float cw = vp[3] * world[0] + vp[7] * world[1] + vp[11] * world[2] + vp[15];
            left &= cx < -cw; right &= cx > cw; bottom &= cy < -cw; top &= cy > cw;
            nearPlane &= cz < 0.0f; farPlane &= cz > cw;
        }
        return !(left || right || bottom || top || nearPlane || farPlane);
    }

    std::array<float, 4> KLS_TerrainVisibilityLodSystem::colorForHeight(float height) noexcept
    {
        if (height < -8.0f) return { 0.24f, 0.20f, 0.11f, 1.0f };
        if (height < 0.0f) return { 0.24f, 0.39f, 0.16f, 1.0f };
        if (height < 8.0f) return { 0.42f, 0.40f, 0.24f, 1.0f };
        return { 0.58f, 0.56f, 0.46f, 1.0f };
    }

    void KLS_TerrainVisibilityLodSystem::appendPatch(std::vector<KLS_TriangleVertex>& vertices,
        const KLS_TerrainPatch& patch, std::uint32_t segments)
    {
        const KLS_TerrainInstanceFrameData& instance = *patch.m_Instance;
        const std::size_t side = static_cast<std::size_t>(segments) + 1;
        std::vector<KLS_TriangleVertex> grid(side * side);
        for (std::uint32_t z = 0; z <= segments; ++z)
            for (std::uint32_t x = 0; x <= segments; ++x)
            {
                const float localX = patch.m_LocalX + patch.m_SizeX * static_cast<float>(x) / static_cast<float>(segments);
                const float localZ = patch.m_LocalZ + patch.m_SizeZ * static_cast<float>(z) / static_cast<float>(segments);
                const float localY = sampleHeight(instance, localX, localZ);
                grid[static_cast<std::size_t>(z) * side + x] = {
                    toWorld(instance, localX, localY, localZ), colorForHeight(localY) };
            }
        const auto emit = [&vertices](const KLS_TriangleVertex& a, const KLS_TriangleVertex& b, const KLS_TriangleVertex& c)
        { vertices.push_back(a); vertices.push_back(b); vertices.push_back(c); };
        for (std::uint32_t z = 0; z < segments; ++z)
            for (std::uint32_t x = 0; x < segments; ++x)
            {
                const auto& a = grid[static_cast<std::size_t>(z) * side + x];
                const auto& b = grid[static_cast<std::size_t>(z) * side + x + 1];
                const auto& c = grid[static_cast<std::size_t>(z + 1) * side + x];
                const auto& d = grid[static_cast<std::size_t>(z + 1) * side + x + 1];
                emit(a, c, b); emit(b, c, d);
            }
        constexpr float skirtDepth = 8.0f;
        const auto skirt = [&emit, skirtDepth](const KLS_TriangleVertex& a, const KLS_TriangleVertex& b)
        {
            auto lowA = a, lowB = b;
            lowA.m_Position[1] -= skirtDepth; lowB.m_Position[1] -= skirtDepth;
            emit(a, lowA, b); emit(b, lowA, lowB);
        };
        for (std::uint32_t i = 0; i < segments; ++i)
        {
            skirt(grid[i], grid[i + 1]);
            skirt(grid[static_cast<std::size_t>(segments) * side + i + 1], grid[static_cast<std::size_t>(segments) * side + i]);
            skirt(grid[static_cast<std::size_t>(i) * side], grid[static_cast<std::size_t>(i + 1) * side]);
            skirt(grid[static_cast<std::size_t>(i + 1) * side + segments], grid[static_cast<std::size_t>(i) * side + segments]);
        }
    }

    bool KLS_TerrainVisibilityLodSystem::prepareRender(const KLS_RenderFrameContext& frame,
        KLS_RenderData& output, std::string& error)
    {
        error.clear();
        auto& packet = output.emplace<KLS_TerrainViewPacket>();
        const auto patchSets = output.get<KLS_TerrainPatchSet>();
        if (patchSets.empty()) return true;
        const auto& patchSet = patchSets.front();
        std::unordered_map<const KLS_TerrainInstanceFrameData*, std::uint32_t> terrainIndices;
        for (const KLS_TerrainPatch& patch : patchSet.m_Patches)
        {
            if (!isVisible(patch, frame.m_View)) continue;
            const auto inserted = terrainIndices.emplace(patch.m_Instance, packet.m_TerrainCount);
            if (inserted.second) ++packet.m_TerrainCount;
            const auto& instance = *patch.m_Instance;
            const auto center = toWorld(instance, patch.m_LocalX + patch.m_SizeX * 0.5f,
                0.0f, patch.m_LocalZ + patch.m_SizeZ * 0.5f);
            const float dx = center[0] - frame.m_View.m_CameraPosition[0];
            const float dy = center[1] - frame.m_View.m_CameraPosition[1];
            const float dz = center[2] - frame.m_View.m_CameraPosition[2];
            const float distance = std::sqrt(dx*dx + dy*dy + dz*dz);
            const std::uint32_t lod = distance < 96.0f ? 0u : distance < 192.0f ? 1u : 2u;
            const std::uint32_t segments = lod == 0 ? 16u : lod == 1 ? 8u : 4u;
            ++packet.m_VisiblePatchCount;
            ++packet.m_PatchesByLod[lod];
            packet.m_Vertices.reserve(packet.m_Vertices.size() + static_cast<std::size_t>(segments) * segments * 6 + segments * 24);
            appendPatch(packet.m_Vertices, patch, segments);
        }
        const std::array<std::uint32_t, 4> counts{ packet.m_TerrainCount, packet.m_VisiblePatchCount,
            packet.m_PatchesByLod[0], packet.m_PatchesByLod[1] + packet.m_PatchesByLod[2] };
        const std::lock_guard lock(m_StatsMutex);
        auto& previous = m_LastViewCounts[frame.m_View.m_ViewId];
        if (previous != counts)
        {
            KLS_INFO("Terrain visibility view {}: {} terrains, {}/{} patches; LOD counts {}/{}/{}",
                frame.m_View.m_ViewId, packet.m_TerrainCount, packet.m_VisiblePatchCount, patchSet.m_Patches.size(),
                packet.m_PatchesByLod[0], packet.m_PatchesByLod[1], packet.m_PatchesByLod[2]);
            previous = counts;
        }
        return true;
    }
}
