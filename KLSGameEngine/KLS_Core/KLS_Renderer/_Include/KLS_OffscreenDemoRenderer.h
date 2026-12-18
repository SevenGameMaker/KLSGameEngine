#pragma once

#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshRenderer.h>

namespace KLS::core
{
	// Opt-in geometry pass proving that mesh pipelines can render into graph-owned targets.
	class KLS_OffscreenDemoRenderer final : public KLS_RendererModule
	{
	public:
		static constexpr const char* k_Name = "KLS Offscreen Demo Renderer";
		KLS_OffscreenDemoRenderer(KLS_DerivedAssetManager& assets, KLS_Driver& driver) noexcept : m_Assets(assets), m_Driver(driver) {}

		const char* getName() const noexcept override { return k_Name; }
		KLS_RenderStage getStage() const noexcept override { return KLS_RenderStage::OVERLAY; }

		bool addPasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, std::string& error) override
		{
			const auto backbuffer = graph.getBackbuffer();
			if (!backbuffer.isValid()) { error = "Offscreen demo has no imported backbuffer"; return false; }
			const auto target = graph.createTransientColor("Offscreen Demo Target");
			if (!target.isValid()) { error = "Offscreen demo could not create its color target"; return false; }
			const auto depth = graph.createTransientDepth(target, "Offscreen Demo Depth");
			if (!depth.isValid()) { error = "Offscreen demo could not create its paired depth target"; return false; }

			if (!graph.addPass("Offscreen Demo Fill",
				[target, depth](KLS_FrameGraph::PassBuilder& builder, std::string& e)
				{ if (builder.write(target, KLS_FrameGraph::LoadOp::CLEAR) && builder.writeDepth(depth, KLS_FrameGraph::LoadOp::CLEAR)) return true; e = builder.error(); return false; },
				KLS_MakeClearedMeshDrawExecute(m_Assets, m_Driver, frame, data, KLS_ClearColor{ 0.9f, 0.2f, 0.6f, 1.0f }),
				error)) { return false; }

			return graph.addPass("Offscreen Demo Overlay",
				[target, backbuffer](KLS_FrameGraph::PassBuilder& builder, std::string& e)
				{ if (builder.read(target) && builder.write(backbuffer)) return true; e = builder.error(); return false; },
				[index = target.m_Index](KLS_RenderPassContext& context, std::string&) { return context.drawTargetQuad(index, 0.02f, 0.02f, 0.2f, 0.2f); },
				error);
		}

		bool updatePasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph,
			bool& topologyChanged, std::string& error) override
		{
			topologyChanged = false;
			error.clear();
			if (!graph.updateCustomPass("Offscreen Demo Fill",
				KLS_MakeClearedMeshDrawExecute(m_Assets, m_Driver, frame, data, KLS_ClearColor{ 0.9f, 0.2f, 0.6f, 1.0f })))
			{
				error = "Failed to update offscreen demo mesh draws";
				return false;
			}
			return true;
		}
	private:
		KLS_DerivedAssetManager& m_Assets;
		KLS_Driver& m_Driver;
	};
}

