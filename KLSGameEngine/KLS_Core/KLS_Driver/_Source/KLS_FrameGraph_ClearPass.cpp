#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph_ClearPass.h>

#include <utility>

namespace KLS::core::default_passes
{
    namespace
    {
        constexpr char k_ClearPassName[] = "Clear Backbuffer";

        KLS_FrameGraph::ExecuteCallback makeClearCallback(const KLS_ClearColor& color)
        {
            return [color](KLS_RenderPassContext& context, std::string&)
            {
                return context.clearColor(color);
            };
        }
    }

    bool addClearPass(KLS_FrameGraph& graph, KLS_FrameGraph::ResourceHandle backbuffer, const KLS_ClearColor& color, std::string& error)
    {
        auto describe = [backbuffer](KLS_FrameGraph::PassBuilder& builder, std::string& describeError)
        {
            if (builder.write(backbuffer, KLS_FrameGraph::LoadOp::CLEAR)) { return true; }
            describeError = builder.error();
            return false;
        };
        return graph.addPass(k_ClearPassName, std::move(describe), makeClearCallback(color), error);
    }

    bool updateClearPass(KLS_FrameGraph& graph, const KLS_ClearColor& color)
    {
        return graph.updateCustomPass(k_ClearPassName, makeClearCallback(color));
    }
}