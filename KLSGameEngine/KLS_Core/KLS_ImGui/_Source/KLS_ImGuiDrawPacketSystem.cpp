#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiDrawPacketSystem.h>

namespace KLS::core
{
    bool KLS_ImGuiDrawPacketSystem::prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output,
        std::string&)
    {
        output.emplace<KLS_ImGuiDrawPacket>(std::move(m_Packet));
        m_Packet = {};
        return true;
    }
}
