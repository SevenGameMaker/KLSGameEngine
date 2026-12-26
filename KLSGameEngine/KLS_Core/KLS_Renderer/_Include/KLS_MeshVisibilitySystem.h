#pragma once

#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace KLS::core
{
    enum class KLS_MeshVisibilityMode : std::uint8_t { NONE, DISTANCE, FRUSTUM, DISTANCE_AND_FRUSTUM };

    class KLS_MeshVisibilitySystem : public KLS_RenderPreparationSystem
    {
    public:
        static constexpr const char* kSystemName = "KLS Mesh Visibility System";
        explicit KLS_MeshVisibilitySystem(KLS_Application* app,
            KLS_MeshVisibilityMode mode = KLS_MeshVisibilityMode::FRUSTUM, float maxDistance = 2000.0f) noexcept
            : KLS_RenderPreparationSystem(app), m_Mode(mode), m_PendingMode(mode),
              m_MaxDistance(maxDistance), m_PendingMaxDistance(maxDistance) {}
        const char* getName() const noexcept override { return kSystemName; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_MeshCullCandidate>();
            contract.produces<KLS_VisibleMeshCullCandidate>();
        }
        bool prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output, std::string& error) override;
        bool requestMode(KLS_MeshVisibilityMode mode, float maxDistance = 2000.0f) noexcept;
        void requestFrustumCullingEnabled(bool enabled) noexcept
        {
            (void)requestMode(enabled ? KLS_MeshVisibilityMode::FRUSTUM : KLS_MeshVisibilityMode::NONE, m_MaxDistance);
        }
        void commitPendingConfiguration() noexcept override;
        KLS_MeshVisibilityMode getMode() const noexcept { return m_HasPendingMode ? m_PendingMode : m_Mode; }
        bool isFrustumCullingEnabled() const noexcept
        {
            const auto mode = getMode();
            return mode == KLS_MeshVisibilityMode::FRUSTUM || mode == KLS_MeshVisibilityMode::DISTANCE_AND_FRUSTUM;
        }

    private:
        KLS_MeshVisibilityMode m_Mode = KLS_MeshVisibilityMode::FRUSTUM;
        KLS_MeshVisibilityMode m_PendingMode = KLS_MeshVisibilityMode::FRUSTUM;
        float m_MaxDistance = 2000.0f;
        float m_PendingMaxDistance = 2000.0f;
        bool m_HasPendingMode = false;
        struct ViewCounts
        {
            std::size_t m_Candidates = 0;
            std::size_t m_Visible = 0;
            std::uint64_t m_LastSeenFrame = 0;
            KLS_MeshVisibilityMode m_Mode = KLS_MeshVisibilityMode::FRUSTUM;
            bool m_Reported = false;
        };
        std::unordered_map<KLS_ViewId, ViewCounts> m_LastCounts;
    };
    // Conservatively passes all candidates through when the selected culling system is unavailable.
    class KLS_MeshVisibilityFallbackSystem final : public KLS_MeshVisibilitySystem
    {
    public:
        explicit KLS_MeshVisibilityFallbackSystem(KLS_Application* app) noexcept
            : KLS_MeshVisibilitySystem(app, KLS_MeshVisibilityMode::NONE) {}
        const char* getName() const noexcept override { return "KLS Mesh Visibility Fallback"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_MeshCullCandidate>();
            contract.fallbackProduces<KLS_VisibleMeshCullCandidate>();
        }
    };
}
