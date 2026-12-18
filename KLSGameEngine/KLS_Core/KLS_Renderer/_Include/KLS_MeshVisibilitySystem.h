#pragma once

#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshAssetResolveSystem.h>

#include <unordered_map>
#include <cstddef>

namespace KLS::core
{
    // Performs conservative CPU frustum rejection after mesh resolution and before renderer packet creation.
    // Invalid bounds or a non-finite view-projection matrix fail open, preserving visible output.
    class KLS_MeshVisibilitySystem : public KLS_RenderPreparationSystem
    {
    public:
		static constexpr const char* kSystemName = "KLS Mesh Visibility System";
		KLS_MeshVisibilitySystem(KLS_Application* app, bool enableFrustumCulling = true)
			: KLS_RenderPreparationSystem(app), m_EnableFrustumCulling(enableFrustumCulling), m_PendingFrustumCulling(enableFrustumCulling) {}
		const char* getName() const noexcept override { return kSystemName; }
        bool prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output, std::string& error) override;
        void requestFrustumCullingEnabled(bool enabled) noexcept { m_PendingFrustumCulling = enabled; m_HasPendingCulling = true; }
		void commitPendingConfiguration() noexcept override;
        bool isFrustumCullingEnabled() const noexcept { return m_HasPendingCulling ? m_PendingFrustumCulling : m_EnableFrustumCulling; }

    private:
		bool m_EnableFrustumCulling = true;
		bool m_PendingFrustumCulling = true;
		bool m_HasPendingCulling = false;
		struct ViewCounts { std::size_t m_Candidates = 0; std::size_t m_Visible = 0; bool m_Reported = false; };
        std::unordered_map<KLS_ViewId, ViewCounts> m_LastCounts;
    };
}
