#pragma once

#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/KLS_SystemManager.h>

#include <array>
#include <utility>


namespace KLS::core
{
    struct KLS_Bounds3 final
    {
        std::array<float, 3> m_Min{ 0.0f, 0.0f, 0.0f };
        std::array<float, 3> m_Max{ 0.0f, 0.0f, 0.0f };
        bool m_IsValid = false;
    };

    // Scene-wide entity-derived mesh input. Asset IDs remain stable references in scene and view data;
    // the render callback resolves the current GPU mesh handle only when submitting draws.
    struct KLS_MeshRenderItem final
    {
        KLS_Entity m_Entity;
        KLS_AssetId m_MeshAsset;
        KLS_AssetId m_MaterialAsset;
        std::array<KLS_AssetId, KLS_MAX_SUBMESH_MATERIAL_OVERRIDES> m_SubMeshMaterials{};
        KLSC_Transform m_Transform;
        std::uint32_t m_SubMeshIndex = 0;
        std::uint32_t m_LOD = 0;
        // Persistent CPU texture identity from the imported mesh material. Invalid means no usable source asset.
        KLS_AssetId m_ImportedDiffuseTextureAsset;
        // Interned ID of the imported texture asset (0 = none) for cheap per-view keying.
        std::uint32_t m_ImportedDiffuseTextureId = 0;

        KLS_MeshRenderItem(KLS_Entity entity, KLS_AssetId meshAsset, KLS_AssetId materialAsset,
            const std::array<KLS_AssetId, KLS_MAX_SUBMESH_MATERIAL_OVERRIDES>& subMeshMaterials,
            const KLSC_Transform& transform, std::uint32_t subMeshIndex, std::uint32_t lod)
            : m_Entity(entity), m_MeshAsset(meshAsset), m_MaterialAsset(materialAsset),
              m_SubMeshMaterials(subMeshMaterials), m_Transform(transform),
              m_SubMeshIndex(subMeshIndex), m_LOD(lod) {}
    };

    // Frame-local, backend-neutral lighting state extracted from entities with KLSC_Light.
    struct KLS_LightRenderItem final
    {
        KLS_Entity m_Entity;
        // xyz is the normalized world-space direction from the target toward the light;
        // w is diffuse intensity. The marker rotation aims local +Y from source at target.
        std::array<float, 4> m_DirectionIntensity{ -0.45f, 0.8f, -0.35f, 0.95f };
        std::array<float, 4> m_MarkerRotation{ 0.0f, 0.0f, 0.0f, 1.0f };
    };

    // Extracts light components independently from mesh extraction so any renderer system
    // can consume lighting without knowing about the entity provider.
    class KLS_LightRenderDataSystem final : public KLS_RenderPreparationSystem
    {
    public:
        KLS_LightRenderDataSystem(KLS_Application* app) noexcept : KLS_RenderPreparationSystem(app) {}
        const char* getName() const noexcept override { return "KLS Light Render Data System"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override { contract.produces<KLS_LightRenderItem>(); }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output, std::string& error) override;

    private:
        bool m_LoggedFirstCollection = false;
    };

    // Collects scene mesh state through the KLS ECS API. It does not resolve GPU resources
    // or issue backend commands; mesh renderer modules consume this packet in a later phase.
    class KLS_EntityRenderDataSystem final : public KLS_RenderPreparationSystem
    {
    public:
        KLS_EntityRenderDataSystem(KLS_Application* app) noexcept : KLS_RenderPreparationSystem(app) {}
        const char* getName() const noexcept override { return "KLS Entity Render Data System"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override { contract.produces<KLS_MeshRenderItem>(); }
        bool prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output, std::string& error) override;

    private:
        bool m_LoggedFirstCollection = false;
    };
}
