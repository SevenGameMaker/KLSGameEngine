#pragma once

#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiDrawPacket.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>

namespace KLS::core
{
    class KLS_ImGuiRenderer final : public KLS_RendererModule
    {
    public:
        static constexpr const char* k_Name = "KLS ImGui Overlay Renderer";
        const char* getName() const noexcept override { return k_Name; }
        KLS_RenderStage getStage() const noexcept override { return KLS_RenderStage::OVERLAY; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.require<KLS_ImGuiDrawPacket>();
        }
        bool addPasses(const KLS_RenderFrameContext&, const KLS_RenderData&,
            KLS_FrameGraph& graph, std::string& error) override;
        bool updatePasses(const KLS_RenderFrameContext&, const KLS_RenderData&,
            KLS_FrameGraph& graph, bool& topologyChanged, std::string& error) override;
    };
}
