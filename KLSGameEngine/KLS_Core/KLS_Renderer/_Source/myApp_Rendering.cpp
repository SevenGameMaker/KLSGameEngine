//#include "myApp.h"

#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph_ClearPass.h>

#include <cmath>

/*
    bool myApp::configureRenderView(KLS::core::KLS_Window& window, KLS::core::KLS_RenderViewContext& view, std::string& error)
    {
        error.clear();
        const auto* cameraSnapshot = getCameraSnapshot(static_cast<KLS::core::KLS_ViewId>(window.getId()));
        if (cameraSnapshot == nullptr || !cameraSnapshot->m_Valid) { error = "No active camera is assigned to this window"; return false; }
        const auto& snapshot = *cameraSnapshot;
        const auto& t = snapshot.m_Transform;
        const float width = static_cast<float>(view.m_ViewportWidth), height = static_cast<float>(view.m_ViewportHeight);
        if (width <= 0.0f || height <= 0.0f) return true;
        const auto& q = t.m_Rotation;
        const float forward[3] = { -2.0f * (q[0] * q[2] + q[3] * q[1]),-2.0f * (q[1] * q[2] - q[3] * q[0]),-(1.0f - 2.0f * (q[0] * q[0] + q[1] * q[1])) };
        const float worldUp[3] = { 0.0f,1.0f,0.0f };
        const auto normalize = [](float v[3]) { const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l > 1e-7f) for (int i = 0; i < 3; ++i)v[i] /= l; };
        float f[3] = { forward[0],forward[1],forward[2] }; normalize(f);
        float right[3] = { f[1] * worldUp[2] - f[2] * worldUp[1],f[2] * worldUp[0] - f[0] * worldUp[2],f[0] * worldUp[1] - f[1] * worldUp[0] }; normalize(right);
        float up[3] = { right[1] * f[2] - right[2] * f[1],right[2] * f[0] - right[0] * f[2],right[0] * f[1] - right[1] * f[0] };
        const auto& eye = t.m_Translation;
        auto& v = view.m_ViewMatrix;
        v = { right[0],up[0],-f[0],0,right[1],up[1],-f[1],0,right[2],up[2],-f[2],0,
            -(right[0] * eye[0] + right[1] * eye[1] + right[2] * eye[2]),-(up[0] * eye[0] + up[1] * eye[1] + up[2] * eye[2]),
            f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2],1 };
        const auto& camera = snapshot.m_Camera;
        const float focal = 1.0f / std::tan(camera.m_VerticalFovRadians * 0.5f), aspect = width / height;
        auto& projection = view.m_ProjectionMatrix; projection = {};
        projection[0] = focal / aspect; projection[5] = -focal;
        projection[10] = camera.m_FarPlane / (camera.m_NearPlane - camera.m_FarPlane); projection[11] = -1.0f;
        projection[14] = (camera.m_FarPlane * camera.m_NearPlane) / (camera.m_NearPlane - camera.m_FarPlane);
        view.m_CameraPosition = eye;
        return true;
    }
*/
 /*
    bool myApp::updateFrameGraph(const KLS::core::KLS_RenderFrameContext&, const KLS::core::KLS_RenderData&, KLS::core::KLS_FrameGraph& graph, std::string& error)
    {
        constexpr KLS::core::KLS_ClearColor color{ 0.0f, 0.0f, 0.0f, 1.0f };
        if (!KLS::core::default_passes::updateClearPass(graph, color)) { error = "HelloWorld could not update the clear pass color"; return false; }
        return true;
    }

    bool myApp::configureFrameGraph(const KLS::core::KLS_RenderFrameContext& frame, const KLS::core::KLS_RenderData& data, KLS::core::KLS_FrameGraph& graph, const KLS::core::KLS_ClearColor& defaultClearColor, std::string& error)
    {
        const auto backbuffer = graph.getBackbuffer();
        if (!backbuffer.isValid()) { error = "HelloWorld framegraph has no imported backbuffer"; return false; }
        if (!KLS::core::default_passes::addClearPass(graph, backbuffer, defaultClearColor, error)) { return false; }
        if (!getRenderPipeline().contribute(frame, data, graph, error)) { return false; }
        if (!graph.addPresentPass(backbuffer)) { error = "HelloWorld could not add the present pass"; return false; }
        return true;
    }
*/
