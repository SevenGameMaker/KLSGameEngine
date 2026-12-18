#pragma once

#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>

namespace KLS::core::default_passes
{
    // Registers the built-in screen clear as an ordinary callback pass.
    bool addClearPass(KLS_FrameGraph& graph, KLS_FrameGraph::ResourceHandle backbuffer, const KLS_ClearColor& color, std::string& error);
    // Refreshes per-frame clear color without rebuilding graph topology.
    bool updateClearPass(KLS_FrameGraph& graph, const KLS_ClearColor& color);
}