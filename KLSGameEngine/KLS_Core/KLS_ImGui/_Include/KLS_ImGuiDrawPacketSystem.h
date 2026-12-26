#pragma once

#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiDrawPacket.h>
#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <utility>

namespace KLS::core
{
    class KLS_ImGuiDrawPacketSystem final : public KLS_RenderPreparationSystem
    {
    public:
        static constexpr const char* k_Name = "KLS ImGui Draw Packet System";
        KLS_ImGuiDrawPacketSystem() noexcept : KLS_RenderPreparationSystem(nullptr) {}
        const char* getName() const noexcept override { return k_Name; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            contract.produces<KLS_ImGuiDrawPacket>();
        }
        void setPacket(KLS_ImGuiDrawPacket packet) { m_Packet = std::move(packet); }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output, std::string&) override;
    private:
        KLS_ImGuiDrawPacket m_Packet;
    };
}
