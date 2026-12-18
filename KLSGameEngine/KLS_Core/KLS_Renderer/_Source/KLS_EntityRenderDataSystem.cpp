#include <KLS_Core/KLS_Renderer/_Include/KLS_EntityRenderData.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <algorithm>
#include <cmath>

namespace KLS::core
{
    bool KLS_EntityRenderDataSystem::prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output, std::string& error)
    {
        auto level = getApplication()->getLevelManager()->getActiveLevel();
        KLS_CHECK(level, "No active level", false);
        auto world = level->getECSWorld();
        KLS_CHECK(world, "No ECS world in active level", false);

        const bool collected = world->forEach<KLSC_Mesh, KLSC_Transform>(
            [&output](KLS_Entity entity, const KLSC_Mesh& mesh, const KLSC_Transform& transform)
            {
                output.emplace<KLS_MeshRenderItem>(entity, mesh.m_MeshAsset, mesh.m_MaterialAsset, mesh.m_SubMeshMaterials,
                    transform,
                    mesh.m_SubMeshIndex, mesh.m_LOD);
            });
        if (!collected) { error = "KLS ECS mesh query failed"; return false; }
        if (!m_LoggedFirstCollection)
        {
            KLS_TRACE("KLS ECS extracted {} mesh entities into backend-neutral frame data", output.count<KLS_MeshRenderItem>());
            m_LoggedFirstCollection = true;
        }
        return true;
    }


    bool KLS_LightRenderDataSystem::prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output,
        std::string& error)
    {
        auto level = getApplication()->getLevelManager()->getActiveLevel();
        KLS_CHECK(level, "No active level", false);
        auto world = level->getECSWorld();
        KLS_CHECK(world, "No ECS world in active level", false);

        error.clear();
        const bool collected = world->forEach<KLSC_Light, KLSC_Transform>(
            [&output](KLS_Entity entity, const KLSC_Light& light, const KLSC_Transform& transform)
            {
                if (light.m_Enabled == 0) { return; }

                // Transform translation locates the source. The shader receives the
                // opposite of the source-to-target aim: a vector from the target to light.
                std::array<float, 3> toTarget{
                    light.m_Target[0] - transform.m_Translation[0],
                    light.m_Target[1] - transform.m_Translation[1],
                    light.m_Target[2] - transform.m_Translation[2]
                };
                const float length = std::sqrt(toTarget[0]*toTarget[0] + toTarget[1]*toTarget[1] + toTarget[2]*toTarget[2]);
                if (length <= 1.0e-8f) { return; }
                for (float& component : toTarget) { component /= length; }

                // cone.obj's local forward axis is +Y. Point it from the source at target.
                std::array<float, 4> markerRotation{ toTarget[2], 0.0f, -toTarget[0], 1.0f + toTarget[1] };
                const float rotationLength = std::sqrt(markerRotation[0]*markerRotation[0] +
                    markerRotation[1]*markerRotation[1] + markerRotation[2]*markerRotation[2] +
                    markerRotation[3]*markerRotation[3]);
                if (rotationLength <= 1.0e-8f)
                    markerRotation = { 1.0f, 0.0f, 0.0f, 0.0f };
                else
                    for (float& component : markerRotation) { component /= rotationLength; }

                output.emplace<KLS_LightRenderItem>(KLS_LightRenderItem{
                    entity, { -toTarget[0], -toTarget[1], -toTarget[2], std::max(light.m_Intensity, 0.0f) },
                    markerRotation });
            });
        if (!collected) { error = "KLS ECS light query failed"; return false; }
        if (!m_LoggedFirstCollection)
        {
            const auto lights = output.get<KLS_LightRenderItem>();
            KLS_TRACE("KLS ECS extracted {} light entities into backend-neutral frame data", lights.size());
            if (!lights.empty())
            {
                const auto& direction = lights.front().m_DirectionIntensity;
                KLS_INFO("Active directional light points toward source along ({}, {}, {}) with intensity {}",
                    direction[0], direction[1], direction[2], direction[3]);
            }
            m_LoggedFirstCollection = true;
        }
        return true;
    }
}
