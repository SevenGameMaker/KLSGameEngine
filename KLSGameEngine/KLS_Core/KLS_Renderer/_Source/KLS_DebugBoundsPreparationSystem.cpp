#include <KLS_Core/KLS_Renderer/_Include/KLS_DebugBoundsRenderer.h>

#include <unordered_set>

namespace KLS::core
{
    bool KLS_DebugBoundsPreparationSystem::prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output,
        std::string&)
    {
        auto& packet = output.emplace<KLS_DebugBoundsPacket>();
        const auto meshes = output.get<KLS_MeshCullCandidate>();
        packet.m_Vertices.reserve(meshes.size() * 24);
        std::unordered_set<KLS_Entity, KLS_EntityHash> processedEntities;
        processedEntities.reserve(meshes.size());
        for (const KLS_MeshCullCandidate& mesh : meshes)
        {
            if (!mesh.m_LocalBounds.m_IsValid || !processedEntities.insert(mesh.m_Source.m_Entity).second) continue;
            std::array<std::array<float, 3>, 8> corners{};
            const auto& bounds = mesh.m_LocalBounds;
            const auto& transform = mesh.m_Source.m_Transform;
            const float qx = transform.m_Rotation[0], qy = transform.m_Rotation[1];
            const float qz = transform.m_Rotation[2], qw = transform.m_Rotation[3];
            const float sx = transform.m_Scale[0], sy = transform.m_Scale[1], sz = transform.m_Scale[2];
            const float r00 = 1.0f - 2.0f * (qy*qy + qz*qz), r01 = 2.0f * (qx*qy - qz*qw), r02 = 2.0f * (qx*qz + qy*qw);
            const float r10 = 2.0f * (qx*qy + qz*qw), r11 = 1.0f - 2.0f * (qx*qx + qz*qz), r12 = 2.0f * (qy*qz - qx*qw);
            const float r20 = 2.0f * (qx*qz - qy*qw), r21 = 2.0f * (qy*qz + qx*qw), r22 = 1.0f - 2.0f * (qx*qx + qy*qy);
            for (unsigned index = 0; index < corners.size(); ++index)
            {
                const float x = (index & 1u) ? bounds.m_Max[0] : bounds.m_Min[0];
                const float y = (index & 2u) ? bounds.m_Max[1] : bounds.m_Min[1];
                const float z = (index & 4u) ? bounds.m_Max[2] : bounds.m_Min[2];
                corners[index] = {
                    r00 * sx * x + r01 * sy * y + r02 * sz * z + transform.m_Translation[0],
                    r10 * sx * x + r11 * sy * y + r12 * sz * z + transform.m_Translation[1],
                    r20 * sx * x + r21 * sy * y + r22 * sz * z + transform.m_Translation[2]
                };
            }
            constexpr unsigned edges[][2] = { {0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7} };
            for (const auto& edge : edges)
            {
                packet.m_Vertices.push_back({ corners[edge[0]], { 1.0f, 0.35f, 0.04f, 1.0f } });
                packet.m_Vertices.push_back({ corners[edge[1]], { 1.0f, 0.35f, 0.04f, 1.0f } });
            }
        }
        return true;
    }
}
