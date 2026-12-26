#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshVisibilitySystem.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace KLS::core
{
    bool KLS_MeshVisibilitySystem::requestMode(KLS_MeshVisibilityMode mode, float maxDistance) noexcept
    {
        if (!std::isfinite(maxDistance) || maxDistance <= 0.0f) return false;
        m_PendingMode = mode;
        m_PendingMaxDistance = maxDistance;
        m_HasPendingMode = true;
        return true;
    }

    void KLS_MeshVisibilitySystem::commitPendingConfiguration() noexcept
    {
        if (!m_HasPendingMode) return;
        m_Mode = m_PendingMode;
        m_MaxDistance = m_PendingMaxDistance;
        m_HasPendingMode = false;
        KLS_INFO("Mesh visibility mode changed to {} at frame boundary", static_cast<unsigned>(m_Mode));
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

        struct WorldSphere
        {
            std::array<float, 3> m_Center{};
            float m_Radius = 0.0f;
        };

        // Transform the local bounds center as well as the extents. Imported meshes
        // need not be centered on the entity origin.
        bool worldBoundsSphere(const KLS_Bounds3& b, const KLSC_Transform& t, WorldSphere& sphere)
        {
            if (!b.m_IsValid) return false;
            for (std::size_t axis = 0; axis < 3; ++axis)
                if (!std::isfinite(b.m_Min[axis]) || !std::isfinite(b.m_Max[axis]) ||
                    b.m_Min[axis] > b.m_Max[axis]) return false;
            const float cx = (b.m_Min[0] + b.m_Max[0]) * 0.5f, cy = (b.m_Min[1] + b.m_Max[1]) * 0.5f, cz = (b.m_Min[2] + b.m_Max[2]) * 0.5f;
            const float hx = (b.m_Max[0] - b.m_Min[0]) * 0.5f, hy = (b.m_Max[1] - b.m_Min[1]) * 0.5f, hz = (b.m_Max[2] - b.m_Min[2]) * 0.5f;
            const float sx = cx * t.m_Scale[0], sy = cy * t.m_Scale[1], sz = cz * t.m_Scale[2];
            const float qx = t.m_Rotation[0], qy = t.m_Rotation[1], qz = t.m_Rotation[2], qw = t.m_Rotation[3];
            // v' = v + 2w(q x v) + 2 q x (q x v)
            const float tx = 2.0f * (qy * sz - qz * sy), ty = 2.0f * (qz * sx - qx * sz), tz = 2.0f * (qx * sy - qy * sx);
            const float wx = sx + qw * tx + (qy * tz - qz * ty);
            const float wy = sy + qw * ty + (qz * tx - qx * tz);
            const float wz = sz + qw * tz + (qx * ty - qy * tx);
            sphere.m_Center = { wx + t.m_Translation[0], wy + t.m_Translation[1], wz + t.m_Translation[2] };
            const float maxScale = (std::max)({ std::abs(t.m_Scale[0]), std::abs(t.m_Scale[1]), std::abs(t.m_Scale[2]) });
            sphere.m_Radius = std::sqrt(hx * hx + hy * hy + hz * hz) * maxScale;
            return std::isfinite(sphere.m_Center[0]) && std::isfinite(sphere.m_Center[1]) &&
                std::isfinite(sphere.m_Center[2]) && std::isfinite(sphere.m_Radius);
        }

        // A sphere enclosing the transformed box keeps the test conservative.
        bool outsideFrustum(const WorldSphere& sphere, const std::array<Plane, 6>& planes)
        {
            const auto& center = sphere.m_Center;
            for (const Plane& plane : planes)
            {
                if (plane[0] * center[0] + plane[1] * center[1] + plane[2] * center[2] + plane[3] < -sphere.m_Radius) return true;
            }
            return false;
        }

        const char* visibilityModeName(KLS_MeshVisibilityMode mode) noexcept
        {
            switch (mode)
            {
            case KLS_MeshVisibilityMode::NONE: return "none";
            case KLS_MeshVisibilityMode::DISTANCE: return "distance";
            case KLS_MeshVisibilityMode::FRUSTUM: return "frustum";
            case KLS_MeshVisibilityMode::DISTANCE_AND_FRUSTUM: return "distance+frustum";
            }
            return "unknown";
        }

    }

    bool KLS_MeshVisibilitySystem::prepareRender(const KLS_RenderFrameContext& frame, KLS_RenderData& output, std::string& error)
    {
        error.clear();
        const Matrix vp = multiply(frame.m_View.m_ProjectionMatrix, frame.m_View.m_ViewMatrix);
        std::array<Plane, 6> planes{};
        const bool useFrustum = m_Mode == KLS_MeshVisibilityMode::FRUSTUM || m_Mode == KLS_MeshVisibilityMode::DISTANCE_AND_FRUSTUM;
        const bool useDistance = m_Mode == KLS_MeshVisibilityMode::DISTANCE || m_Mode == KLS_MeshVisibilityMode::DISTANCE_AND_FRUSTUM;
        const bool hasPlanes = useFrustum && extractPlanes(vp, planes);
        const auto candidates = output.get<KLS_MeshCullCandidate>();
        std::size_t visible = 0;
        for (const auto& item : candidates)
        {
            WorldSphere sphere;
            const bool hasBounds = (hasPlanes || useDistance) &&
                worldBoundsSphere(item.m_LocalBounds, item.m_Source.m_Transform, sphere);
            if (hasPlanes && hasBounds && outsideFrustum(sphere, planes)) continue;
            if (useDistance && hasBounds)
            {
                const auto& p = sphere.m_Center;
                const float dx = p[0] - frame.m_View.m_CameraPosition[0];
                const float dy = p[1] - frame.m_View.m_CameraPosition[1];
                const float dz = p[2] - frame.m_View.m_CameraPosition[2];
                const float maxVisibleDistance = m_MaxDistance + sphere.m_Radius;
                if (std::isfinite(dx) && std::isfinite(dy) && std::isfinite(dz) &&
                    std::isfinite(maxVisibleDistance) &&
                    dx * dx + dy * dy + dz * dz > maxVisibleDistance * maxVisibleDistance) continue;
            }
            output.emplace<KLS_VisibleMeshCullCandidate>(item);
            ++visible;
        }
        auto& previous = m_LastCounts[frame.m_View.m_ViewId];
        if (!previous.m_Reported || previous.m_Candidates != candidates.size() || previous.m_Visible != visible || previous.m_Mode != m_Mode)
        {
            KLS_INFO("Mesh visibility view {} mode {} retained {}/{} candidates",
                frame.m_View.m_ViewId, visibilityModeName(m_Mode), visible, candidates.size());
        }
        previous.m_Candidates = candidates.size();
        previous.m_Visible = visible;
        previous.m_LastSeenFrame = frame.m_FrameIndex;
        previous.m_Mode = m_Mode;
        previous.m_Reported = true;
        constexpr std::uint64_t inactiveViewFrameLimit = 300;
        for (auto view = m_LastCounts.begin(); view != m_LastCounts.end();)
        {
            if (frame.m_FrameIndex > view->second.m_LastSeenFrame &&
                frame.m_FrameIndex - view->second.m_LastSeenFrame > inactiveViewFrameLimit)
                view = m_LastCounts.erase(view);
            else ++view;
        }
        return true;
    }
}
