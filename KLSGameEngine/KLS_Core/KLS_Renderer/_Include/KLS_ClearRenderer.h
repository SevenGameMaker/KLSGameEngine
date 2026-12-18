#pragma once

#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph_ClearPass.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>

namespace KLS::core
{
	// Clears the window backbuffer before any other module draws. It is an ordinary module in the
	// background stage, so applications no longer hard-code a clear pass ahead of the pipeline.
	class KLS_ClearRenderer final : public KLS_RendererModule
	{
	public:
		static constexpr const char* k_Name = "KLS Clear Renderer";

		explicit KLS_ClearRenderer(const KLS_ClearColor& color = KLS_ClearColor{ 0.0f, 0.0f, 0.0f, 1.0f }) : m_Color(color) {}

		const char* getName() const noexcept override { return k_Name; }
		KLS_RenderStage getStage() const noexcept override { return KLS_RenderStage::BACKGROUND; }
		void setColor(const KLS_ClearColor& color) noexcept { m_Color = color; }

		bool addPasses(const KLS_RenderFrameContext&, const KLS_RenderData&, KLS_FrameGraph& graph, std::string& error) override
		{
			const auto backbuffer = graph.getBackbuffer();
			if (!backbuffer.isValid()) { error = "Clear renderer has no imported backbuffer"; return false; }
			return default_passes::addClearPass(graph, backbuffer, m_Color, error);
		}

		bool updatePasses(const KLS_RenderFrameContext&, const KLS_RenderData&, KLS_FrameGraph& graph, bool& topologyChanged, std::string& error) override
		{
			topologyChanged = false;
			if (!default_passes::updateClearPass(graph, m_Color)) { error = "Clear renderer could not update the clear pass color"; return false; }
			return true;
		}

	private:
		KLS_ClearColor m_Color;
	};
}
