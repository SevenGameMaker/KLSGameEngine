#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiRenderer.h>

#include <memory>
#include <vector>

namespace KLS::core
{
    namespace
    {
        KLS_FrameGraph::ExecuteCallback makeExecute(const KLS_RenderData& data)
        {
            const auto packets = data.get<KLS_ImGuiDrawPacket>();
            auto packet = packets.empty() ? std::make_shared<KLS_ImGuiDrawPacket>() :
                std::make_shared<KLS_ImGuiDrawPacket>(packets.front());
            return [packet = std::move(packet)](KLS_RenderPassContext& context, std::string&)
            {
                return packet->empty() || context.drawIndexedGeometry(packet->getCommand());
            };
        }
    }

    bool KLS_ImGuiRenderer::addPasses(const KLS_RenderFrameContext&, const KLS_RenderData& data,
        KLS_FrameGraph& graph, std::string& error)
    {
        const auto backbuffer = graph.getBackbuffer();
        if (!backbuffer.isValid()) { error = "ImGui overlay has no imported backbuffer"; return false; }
        return graph.addPass(k_Name,
            [backbuffer](KLS_FrameGraph::PassBuilder& builder, std::string&)
            {
                return builder.write(backbuffer, KLS_FrameGraph::LoadOp::LOAD,
                    KLS_FrameGraph::StoreOp::STORE);
            }, makeExecute(data), error);
    }

    bool KLS_ImGuiRenderer::updatePasses(const KLS_RenderFrameContext&, const KLS_RenderData& data,
        KLS_FrameGraph& graph, bool& topologyChanged, std::string& error)
    {
        topologyChanged = false;
        if (!graph.updateCustomPass(k_Name, makeExecute(data)))
        {
            error = "ImGui overlay frame-graph pass could not refresh its draw packet";
            return false;
        }
        return true;
    }
}
