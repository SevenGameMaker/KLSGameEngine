#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiRenderer.h>

namespace KLS
{
	namespace core
	{
		bool KLS_AOE_ImGuiRenderer::addPasses(const KLS::core::KLS_RenderFrameContext&,
			const KLS::core::KLS_RenderData&, KLS::core::KLS_FrameGraph& graph, std::string& error)
		{
			const auto backbuffer = graph.getBackbuffer();
			if (!backbuffer.isValid()) { error = "ImGui overlay has no imported backbuffer"; return false; }
			return graph.addPass(k_Name,
				[backbuffer](KLS::core::KLS_FrameGraph::PassBuilder& builder, std::string&)
				{
					return builder.write(backbuffer, KLS::core::KLS_FrameGraph::LoadOp::LOAD,
						KLS::core::KLS_FrameGraph::StoreOp::STORE);
				},
				[this](KLS::core::KLS_RenderPassContext& context, std::string&)
				{
					return m_Packet.empty() || context.drawIndexedGeometry(m_Packet.getCommand());
				}, error);
		}

		bool KLS_AOE_ImGuiRenderer::updatePasses(const KLS::core::KLS_RenderFrameContext&,
			const KLS::core::KLS_RenderData&, KLS::core::KLS_FrameGraph& graph,
			bool& topologyChanged, std::string& error)
		{
			topologyChanged = false;
			if (!graph.updateCustomPass(k_Name,
				[this](KLS::core::KLS_RenderPassContext& context, std::string&)
				{
					return m_Packet.empty() || context.drawIndexedGeometry(m_Packet.getCommand());
				}))
			{
				error = "ImGui overlay frame-graph pass could not refresh its draw packet";
				return false;
			}
			return true;
		}

	} // namespace core
} // namespace KLS
