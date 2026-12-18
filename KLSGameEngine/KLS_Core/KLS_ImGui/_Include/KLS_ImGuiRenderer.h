#pragma once

#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiDrawPacket.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>

#include <utility>

namespace KLS
{
	namespace core
	{
		// Adds Dear ImGui's already-prepared indexed draw packet as an ordinary overlay frame-graph pass.
		class KLS_AOE_ImGuiRenderer final : public KLS::core::KLS_RendererModule
		{
		public:
			static constexpr const char* k_Name = "KLS AOE ImGui Overlay";
			const char* getName() const noexcept override { return k_Name; }
			KLS::core::KLS_RenderStage getStage() const noexcept override { return KLS::core::KLS_RenderStage::OVERLAY; }
			void setDrawPacket(KLS_AOE_ImGuiDrawPacket packet) { m_Packet = std::move(packet); }

			bool addPasses(const KLS::core::KLS_RenderFrameContext&, const KLS::core::KLS_RenderData&,
				KLS::core::KLS_FrameGraph& graph, std::string& error) override;
			bool updatePasses(const KLS::core::KLS_RenderFrameContext&, const KLS::core::KLS_RenderData&,
				KLS::core::KLS_FrameGraph& graph, bool& topologyChanged, std::string& error) override;

		private:
			KLS_AOE_ImGuiDrawPacket m_Packet;
		};

	} // namespace core
} // namespace KLS
