#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshVisibilitySystem.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace KLS::core
{
    void KLS_MeshVisibilitySystem::commitPendingConfiguration() noexcept
    {
        if (!m_HasPendingCulling) return;
        m_EnableFrustumCulling = m_PendingFrustumCulling;
        m_HasPendingCulling = false;
        KLS_INFO("Frustum culling {} at frame boundary", m_EnableFrustumCulling ? "enabled" : "disabled");
    }

    namespace
    {
        using Matrix = std::array<float, 16>;
        using Plane = std::array<float, 4>;

        Matrix multiply(const Matrix& a, const Matrix& b)
        {
            Matrix result{};
            for (std::size_t c = 0; c < 4; ++c)
                for (std::size_t r = 0; r < 4; ++r)
                    for (std::size_t k = 0; k < 4; ++k)
                        result[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k];
            return result;
        }

        // Extracts normalized clip planes (inward-facing) from a column-major view-projection matrix using a
        // Vulkan/D3D-style clip volume: -w<=x,y<=w and 0<=z<=w. Returns false if the matrix is not usable.
        bool extractPlanes(const Matrix& m, std::array<Plane, 6>& planes)
        {
            const auto row = [&m](std::size_t r) { return Plane{ m[r], m[4 + r], m[8 + r], m[12 + r] }; };
            const Plane r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
            for (std::size_t i = 0; i < 4; ++i)
            {
                planes[0][i] = r3[i] + r0[i];
                planes[1][i] = r3[i] - r0[i];
                planes[2][i] = r3[i] + r1[i];
                planes[3][i] = r3[i] - r1[i];
                planes[4][i] = r2[i];
                planes[5][i] = r3[i] - r2[i];
            }
            for (Plane& plane : planes)
            {
                const float length = std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
                if (!std::isfinite(length) || length < 1.0e-12f) return false;
                for (float& value : plane) value /= length;
            }
            return true;
        }

        // Conservative test: a world-space bounding sphere of the local box. Spheres may keep a few objects the
        // exact box test would cull, but they never cull a visible object.
        bool outsideFrustum(const KLS_Bounds3& b, const KLSC_Transform& t, const std::array<Plane, 6>& planes)
        {
            if (!b.m_IsValid) return false;
            const float cx = (b.m_Min[0] + b.m_Max[0]) * 0.5f, cy = (b.m_Min[1] + b.m_Max[1]) * 0.5f, cz = (b.m_Min[2] + b.m_Max[2]) * 0.5f;
            const float hx = (b.m_Max[0] - b.m_Min[0]) * 0.5f, hy = (b.m_Max[1] - b.m_Min[1]) * 0.5f, hz = (b.m_Max[2] - b.m_Min[2]) * 0.5f;
            const float sx = cx * t.m_Scale[0], sy = cy * t.m_Scale[1], sz = cz * t.m_Scale[2];
            const float qx = t.m_Rotation[0], qy = t.m_Rotation[1], qz = t.m_Rotation[2], qw = t.m_Rotation[3];
            // v' = v + 2w(q x v) + 2 q x (q x v)
            const float tx = 2.0f * (qy * sz - qz * sy), ty = 2.0f * (qz * sx - qx * sz), tz = 2.0f * (qx * sy - qy * sx);
            const float wx = sx + qw * tx + (qy * tz - qz * ty);
            const float wy = sy + qw * ty + (qz * tx - qx * tz);
            const float wz = sz + qw * tz + (qx * ty - qy * tx);
            const float center[3] = { wx + t.m_Translation[0], wy + t.m_Translation[1], wz + t.m_Translation[2] };
            const float maxScale = (std::max)({ std::abs(t.m_Scale[0]), std::abs(t.m_Scale[1]), std::abs(t.m_Scale[2]) });
            const float radius = std::sqrt(hx * hx + hy * hy + hz * hz) * maxScale;
            if (!std::isfinite(center[0] + center[1] + center[2] + radius)) return false;
            for (const Plane& plane : planes)
            {
                if (plane[0] * center[0] + plane[1] * center[1] + plane[2] * center[2] + plane[3] < -radius) return true;
            }
            return false;
        }
    }

    bool KLS_MeshVisibilitySystem::prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output, std::string& error)
    {
        error.clear();
        const Matrix vp = multiply(frame.m_View.m_ProjectionMatrix, frame.m_View.m_ViewMatrix);
        std::array<Plane, 6> planes{};
        const bool hasPlanes = m_EnableFrustumCulling && extractPlanes(vp, planes);
        const auto candidates = output.get<KLS_MeshGPUFrameItem>();
        std::size_t visible = 0;
        for (const auto& item : candidates)
        {
            if (hasPlanes && outsideFrustum(item.m_LocalBounds, item.m_Source.m_Transform, planes)) continue;
            output.emplace<KLS_VisibleMeshFrameItem>(item);
            ++visible;
        }
        auto& previous = m_LastCounts[frame.m_View.m_ViewId];
        if (!previous.m_Reported || previous.m_Candidates != candidates.size() || previous.m_Visible != visible)
        {
            //KLS_INFO("Mesh visibility view {} (frustum culling {}) retained {}/{} candidates",
                //frame.m_View.m_ViewId, m_EnableFrustumCulling ? "enabled" : "disabled", visible, candidates.size());
            previous = { candidates.size(), visible, true };
        }
        return true;
    }
}
