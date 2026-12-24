#include "KLS_AOE_GameDebugOverlay.h"
#include "KLS_AOE_ECS.h"

#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_PlacementQuery.h>

#include <algorithm>
#include <cmath>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>

namespace KLS::core
{
    KLS_AOE_GameDebugOverlay::KLS_AOE_GameDebugOverlay(
        KLS_ECSWorld* world,
        KLS_TerrainManager* terrain,
        KLS_NavigationManager* nav,
        KLS_OccupancyManager* occupancy,
        KLS_GameDatabase* db,
        KLS_Entity cameraEntity,
        const KLS_AOE_InputState* input,
        const KLS_AOE_BuildingPlacementState* placement,
        const std::vector<KLS_Entity>* selectedUnits,
        const KLS_AOE_PatrolPlacementState* patrolPlacement)
        : m_World(world)
        , m_TerrainMgr(terrain)
        , m_NavMgr(nav)
        , m_OccupancyMgr(occupancy)
        , m_Db(db)
        , m_CameraEntity(cameraEntity)
        , m_Input(input)
        , m_Placement(placement)
        , m_SelectedUnits(selectedUnits)
        , m_PatrolPlacement(patrolPlacement)   
    {}

    void KLS_AOE_GameDebugOverlay::Draw()
    {
        if (m_ShowEntityBounds)  DrawEntityBounds();
        if (m_ShowGhost)         DrawGhost();
        if (m_ShowRally)         DrawRally();
        if (m_ShowOccupancyGrid) DrawOccupancyGrid();
        if (m_ShowHoveredCell)   DrawHoveredCell();
        if (m_ShowPatrolRoute)   DrawPatrolRoute();
        DrawPatrolPlacementPreview();
        DrawCommandPings();
        if (m_ShowSelectionRect) DrawSelectionRect();
    }

    void KLS_AOE_GameDebugOverlay::DrawToggleWindow()
    {
        ImGui::Begin("Debug Overlays");

        if (ImGui::Checkbox("All", &m_ShowAll)) showAll();
        if (ImGui::Checkbox("None", &m_HideAll)) hideAll();
		ImGui::Separator();
        ImGui::Checkbox("Entity bounds", &m_ShowEntityBounds);
        ImGui::Checkbox("Ghost building", &m_ShowGhost);
        ImGui::Checkbox("Rally line", &m_ShowRally);
        ImGui::Checkbox("Occupancy / placement grid", &m_ShowOccupancyGrid);
        ImGui::Checkbox("Hovered cell", &m_ShowHoveredCell);
        ImGui::Checkbox("Selection rectangle", &m_ShowSelectionRect);
        ImGui::Checkbox("Patrol route", &m_ShowPatrolRoute);
        ImGui::End();
    }

    float KLS_AOE_GameDebugOverlay::SampleTerrainHeight(float x, float z) const
    {
        if (!m_TerrainMgr) return 0.0f;

        KLS::KLS_WorldPos wp(
            static_cast<int64_t>(x * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(z * KLS::COORD_SCALE));

        int32_t elevation_mm = 0;
        if (m_TerrainMgr->GetElevation(wp, elevation_mm) == KLS::KLS_TerrainQueryStatus::Available)
        {
            return static_cast<float>(elevation_mm) / 1000.0f;
        }
        return 0.0f;
    }

    bool KLS_AOE_GameDebugOverlay::BuildProjection(glm::mat4& out_vp, ImVec2& out_viewport_size) const
    {
        if (!m_World) return false;

        KLSC_Transform camT;
        KLSC_Camera camComp;
        if (!m_World->getComponent(m_CameraEntity, camT) || !m_World->getComponent(m_CameraEntity, camComp))
            return false;

        ImGuiViewport* vp = ImGui::GetMainViewport();
        glm::mat4 vp_mat = glm::perspective(camComp.m_VerticalFovRadians,
            vp->Size.x / vp->Size.y, camComp.m_NearPlane, camComp.m_FarPlane);
        glm::quat q(camT.m_Rotation[3], camT.m_Rotation[0], camT.m_Rotation[1], camT.m_Rotation[2]);
        glm::mat4 view = glm::mat4_cast(glm::inverse(q));
        view = glm::translate(view, -glm::vec3(camT.m_Translation[0], camT.m_Translation[1], camT.m_Translation[2]));
        out_vp = vp_mat * view;
        out_viewport_size = vp->Size;
        return true;
    }

    // -------------------------------------------------------------------------
    // Occupancy / placement grid. Colours per cell:
    //   red   = occupied
    //   grey  = no terrain
    //   orange = too steep to walk (reference unit profile)
    //   yellow = too steep to build (reference building footprint)
    //   green  = ok
    // -------------------------------------------------------------------------
    void KLS_AOE_GameDebugOverlay::DrawOccupancyGrid()
    {
        if (!m_World || !m_OccupancyMgr || !m_Input) return;

        float target_x = 0.0f, target_z = 0.0f;
        bool found_target = false;
        m_World->forEach<KLSC_CameraControl_RTS>([&](KLS_Entity, KLSC_CameraControl_RTS& c)
            {
                target_x = c.m_TargetX;
                target_z = c.m_TargetZ;
                found_target = true;
            });
        if (!found_target) return;

        glm::mat4 vp_mat;
        ImVec2 vp_size;
        if (!BuildProjection(vp_mat, vp_size)) return;

        auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
            {
                glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);
                if (clip.w <= 0.0f) return false;
                glm::vec3 ndc = glm::vec3(clip) / clip.w;
                out = ImVec2((ndc.x * 0.5f + 0.5f) * vp_size.x,
                    (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
                return true;
            };

        constexpr int32_t kHalf = 20;   // ±20 cells around the camera target

        // Reference unit profile: primary selected unit if any, else Worker.
        KLS_MovementProfile refProfile = { 1.05f, 5.0f, 1.0f, 5.0f };
        if (m_SelectedUnits && !m_SelectedUnits->empty())
        {
            KLSC_Unit u;
            if (m_World->getComponent(m_SelectedUnits->front(), u))
            {
                if (const KLS_UnitDef* udef = m_Db ? m_Db->GetUnitDef(u.m_DefId) : nullptr)
                    refProfile = udef->m_MoveProfile;
            }
        }

        // Reference building footprint for the "too steep to build" check:
        // the building currently being placed, else the Town Center.
        const KLS_BuildingDef* refBld = nullptr;
        if (m_Placement && m_Placement->m_IsActive)
            refBld = m_Db ? m_Db->GetBuildingDef(m_Placement->m_BuildingDefId) : nullptr;
        if (!refBld && m_Db)
            refBld = m_Db->GetBuildingDefByName("TownCenter");

        const int32_t tcx = static_cast<int32_t>(std::floor(target_x));
        const int32_t tcz = static_cast<int32_t>(std::floor(target_z));

        // Rebuild the cell cache only when the target cell changes.
        if (tcx != m_OccTargetCellX || tcz != m_OccTargetCellZ)
        {
            m_OccTargetCellX = tcx;
            m_OccTargetCellZ = tcz;
            m_OccCells.clear();
            m_OccCells.reserve((2 * kHalf + 1) * (2 * kHalf + 1));

            for (int32_t dz = -kHalf; dz <= kHalf; ++dz)
            {
                for (int32_t dx = -kHalf; dx <= kHalf; ++dx)
                {
                    const int32_t cx = tcx + dx;
                    const int32_t cz = tcz + dz;

                    KLS::KLS_AABB cell_bounds;
                    cell_bounds.m_min = KLS::KLS_WorldPos(
                        static_cast<int64_t>(cx) * KLS::COORD_SCALE, 0,
                        static_cast<int64_t>(cz) * KLS::COORD_SCALE);
                    cell_bounds.m_max = KLS::KLS_WorldPos(
                        static_cast<int64_t>(cx + 1) * KLS::COORD_SCALE, 0,
                        static_cast<int64_t>(cz + 1) * KLS::COORD_SCALE);

                    const bool occupied = m_OccupancyMgr->IsOccupied(
                        cell_bounds, KLS_OccupancyCategory::NavigationObstacle, true);

                    const float wx = static_cast<float>(cx) + 0.5f;
                    const float wz = static_cast<float>(cz) + 0.5f;
                    const float h0 = SampleTerrainHeight(wx, wz);
                    const float h1 = SampleTerrainHeight(wx + 1.0f, wz);
                    const float h2 = SampleTerrainHeight(wx, wz + 1.0f);
                    const float dh = std::max(std::abs(h1 - h0), std::abs(h2 - h0));
                    const bool walkable = dh < 2.0f;

                    m_OccCells.push_back({ cx, cz, occupied, walkable });
                }
            }
        }

        ImDrawList* draw = ImGui::GetForegroundDrawList();

        const KLS_PlacementQuery placement(m_TerrainMgr, m_OccupancyMgr);

        for (const auto& cell : m_OccCells)
        {
            ImU32 color = 0;
            bool haveColor = false;

            if (cell.m_occupied)
            {
                color = IM_COL32(220, 40, 40, 140);   // red = occupied
                haveColor = true;
            }

            if (!haveColor)
            {
                const KLS_NavBlock block = m_NavMgr
                    ? m_NavMgr->EvaluateCell(cell.m_x, cell.m_z, refProfile)
                    : KLS_NavBlock::TerrainUnavailable;

                switch (block)
                {
                case KLS_NavBlock::TerrainUnavailable:
                    color = IM_COL32(120, 120, 120, 90);  // grey = no terrain
                    haveColor = true;
                    break;
                case KLS_NavBlock::TooSteep:
                    color = IM_COL32(230, 140, 30, 140);  // orange = too steep to walk
                    haveColor = true;
                    break;
                case KLS_NavBlock::Occupied:
                    color = IM_COL32(220, 40, 40, 140);
                    haveColor = true;
                    break;
                default:
                    break;                                // walkable — fall through to build check
                }
            }

            if (!haveColor && refBld)
            {
                const KLS_WorldPos center(
                    static_cast<int64_t>(cell.m_x) * KLS::COORD_SCALE + KLS::COORD_SCALE / 2, 0,
                    static_cast<int64_t>(cell.m_z) * KLS::COORD_SCALE + KLS::COORD_SCALE / 2);

                const KLS_PlacementResult res = placement.TestFootprintAt(
                    center, refBld->m_SizeX * 0.5f, refBld->m_SizeZ * 0.5f);

                if (res.m_Block == KLS_PlaceBlock::TooSteep ||
                    res.m_Block == KLS_PlaceBlock::TerrainUnavailable)
                {
                    color = IM_COL32(240, 220, 40, 140);  // yellow = too steep to build
                    haveColor = true;
                }
            }

            if (!haveColor)
                color = IM_COL32(40, 200, 60, 110);       // green

            const float wx = static_cast<float>(cell.m_x) + 0.5f;
            const float wz = static_cast<float>(cell.m_z) + 0.5f;
            const float half = 0.45f;
            glm::vec3 corners[4] = {
                { wx - half, SampleTerrainHeight(wx - half, wz - half), wz - half },
                { wx + half, SampleTerrainHeight(wx + half, wz - half), wz - half },
                { wx + half, SampleTerrainHeight(wx + half, wz + half), wz + half },
                { wx - half, SampleTerrainHeight(wx - half, wz + half), wz + half }
            };

            ImVec2 s[4];
            bool ok = true;
            for (int i = 0; i < 4; ++i) { if (!project(corners[i], s[i])) { ok = false; break; } }
            if (!ok) continue;

            draw->AddQuadFilled(s[0], s[1], s[2], s[3], color);
            draw->AddQuad(s[0], s[1], s[2], s[3], color, 1.0f);
        }
    }

    // -------------------------------------------------------------------------
    // Hovered cell — white outline around the cell under the cursor.
    // -------------------------------------------------------------------------
    void KLS_AOE_GameDebugOverlay::DrawHoveredCell()
    {
        if (!m_Input || !m_Input->m_HasHoveredCell) return;

        glm::mat4 vp_mat;
        ImVec2 vp_size;
        if (!BuildProjection(vp_mat, vp_size)) return;

        auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
            {
                glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);
                if (clip.w <= 0.0f) return false;
                glm::vec3 ndc = glm::vec3(clip) / clip.w;
                out = ImVec2((ndc.x * 0.5f + 0.5f) * vp_size.x,
                    (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
                return true;
            };

        const float wx = static_cast<float>(m_Input->m_HoveredCellX) + 0.5f;
        const float wz = static_cast<float>(m_Input->m_HoveredCellZ) + 0.5f;
        const float half = 0.45f;
        glm::vec3 corners[4] = {
            { wx - half, SampleTerrainHeight(wx - half, wz - half), wz - half },
            { wx + half, SampleTerrainHeight(wx + half, wz - half), wz - half },
            { wx + half, SampleTerrainHeight(wx + half, wz + half), wz + half },
            { wx - half, SampleTerrainHeight(wx - half, wz + half), wz + half }
        };

        ImVec2 s[4];
        for (int i = 0; i < 4; ++i) { if (!project(corners[i], s[i])) return; }

        ImDrawList* draw = ImGui::GetForegroundDrawList();
        draw->AddQuad(s[0], s[1], s[2], s[3], IM_COL32(255, 255, 255, 255), 2.5f);
    }

    // -------------------------------------------------------------------------
    // Ghost building outline.
    // -------------------------------------------------------------------------
    void KLS_AOE_GameDebugOverlay::DrawGhost()
    {
        if (!m_World || !m_Db || !m_Placement ||
            !m_Placement->m_IsActive || !m_Placement->m_GhostEntity.isValid())
        {
            return;
        }

        KLSC_Transform ghostT;
        if (!m_World->getComponent(m_Placement->m_GhostEntity, ghostT)) return;

        const KLS_BuildingDef* bdef = m_Db->GetBuildingDef(m_Placement->m_BuildingDefId);
        if (!bdef) return;

        glm::mat4 vp_mat;
        ImVec2 vp_size;
        if (!BuildProjection(vp_mat, vp_size)) return;

        // Use the same canonical footprint bounds as placement validation and
        // occupancy reservation, so the green outline cannot drift from the
        // cells that will turn red after placement.
        if (!m_OccupancyMgr || !m_Placement->m_HasGhostPosition) return;
        const KLS_AABB bounds = m_OccupancyMgr->MakeFootprintBounds(
            m_Placement->m_GhostPosition, bdef->m_FootprintCellsX, bdef->m_FootprintCellsZ);
        const float min_x = static_cast<float>(bounds.m_min.m_x) / COORD_SCALE;
        const float max_x = static_cast<float>(bounds.m_max.m_x + 1) / COORD_SCALE;
        const float min_z = static_cast<float>(bounds.m_min.m_z) / COORD_SCALE;
        const float max_z = static_cast<float>(bounds.m_max.m_z + 1) / COORD_SCALE;

        glm::vec3 corners[4] = {
            { min_x, SampleTerrainHeight(min_x, min_z), min_z },
            { max_x, SampleTerrainHeight(max_x, min_z), min_z },
            { max_x, SampleTerrainHeight(max_x, max_z), max_z },
            { min_x, SampleTerrainHeight(min_x, max_z), max_z }
        };

        ImVec2 screen_corners[4];
        for (int i = 0; i < 4; ++i)
        {
            glm::vec4 clip = vp_mat * glm::vec4(corners[i], 1.0f);
            if (clip.w <= 0.0f) return;
            glm::vec3 ndc = glm::vec3(clip) / clip.w;
            screen_corners[i] = ImVec2(
                (ndc.x * 0.5f + 0.5f) * vp_size.x,
                (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
        }

        const ImU32 color = (m_Placement->m_GhostValidity > 0.5f)
            ? IM_COL32(0, 255, 0, 255)
            : IM_COL32(255, 0, 0, 255);

        ImDrawList* draw = ImGui::GetForegroundDrawList();
        draw->AddPolyline(screen_corners, 4, color, ImDrawFlags_Closed, 2.0f);
    }

    // -------------------------------------------------------------------------
    // Rally line — dashed line from the primary selected building to its rally.
    // -------------------------------------------------------------------------
    void KLS_AOE_GameDebugOverlay::DrawRally()
    {
        if (!m_World || !m_SelectedUnits || m_SelectedUnits->empty()) return;

        KLS_Entity primary = m_SelectedUnits->front();

        KLSC_ProductionQueue pq;
        if (!m_World->getComponent(primary, pq) || !pq.m_HasRallyPoint) return;

        KLSC_Transform buildingT;
        if (!m_World->getComponent(primary, buildingT)) return;

        glm::mat4 vp_mat;
        ImVec2 vp_size;
        if (!BuildProjection(vp_mat, vp_size)) return;

        auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
            {
                glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);
                if (clip.w <= 0.0f) return false;
                glm::vec3 ndc = glm::vec3(clip) / clip.w;
                out = ImVec2((ndc.x * 0.5f + 0.5f) * vp_size.x,
                    (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
                return true;
            };

        const float bx = buildingT.m_Translation[0];
        const float bz = buildingT.m_Translation[2];
        const float rx = static_cast<float>(pq.m_RallyPoint.m_x) / KLS::COORD_SCALE;
        const float rz = static_cast<float>(pq.m_RallyPoint.m_z) / KLS::COORD_SCALE;

        const float by = SampleTerrainHeight(bx, bz);
        const float ry = SampleTerrainHeight(rx, rz);

        glm::vec3 building_world(bx, by, bz);
        glm::vec3 rally_world(rx, ry, rz);

        ImVec2 sb, sr;
        const bool have_b = project(building_world, sb);
        const bool have_r = project(rally_world, sr);

        ImDrawList* draw = ImGui::GetForegroundDrawList();

        if (have_b && have_r)
        {
            const float dx = sr.x - sb.x;
            const float dz = sr.y - sb.y;
            const float len = std::sqrt(dx * dx + dz * dz);
            const float dash = 8.0f;
            const float gap = 4.0f;
            const float step = dash + gap;
            const int segments = static_cast<int>(len / step);
            for (int i = 0; i < segments; ++i)
            {
                const float t0 = (static_cast<float>(i) * step) / len;
                const float t1 = (static_cast<float>(i) * step + dash) / len;
                ImVec2 a(sb.x + dx * t0, sb.y + dz * t0);
                ImVec2 b(sb.x + dx * t1, sb.y + dz * t1);
                draw->AddLine(a, b, IM_COL32(255, 220, 0, 180), 2.0f);
            }
        }

        if (have_r)
        {
            draw->AddCircleFilled(sr, 6.0f, IM_COL32(255, 220, 0, 220));
            draw->AddCircle(sr, 10.0f, IM_COL32(255, 220, 0, 255), 16, 2.0f);
        }
    }

    // -------------------------------------------------------------------------
    // Entity bounds — AABB wireframe for every selectable entity.
    // -------------------------------------------------------------------------
    void KLS_AOE_GameDebugOverlay::DrawEntityBounds()
    {
        if (!m_World) return;

        glm::mat4 vp_mat;
        ImVec2 vp_size;
        if (!BuildProjection(vp_mat, vp_size)) return;

        ImDrawList* draw = ImGui::GetForegroundDrawList();

        m_World->forEach<KLSC_Transform, KLSC_Selectable>(
            [&](KLS_Entity entity, KLSC_Transform& t, KLSC_Selectable&)
            {
                float hx = 0.5f, hy = 1.0f, hz = 0.5f;
                ImU32 color = IM_COL32(255, 255, 255, 255);

                if (KLSC_Building b; m_World->getComponent(entity, b))
                {
                    hx = 3.0f; hy = 2.0f; hz = 3.0f;
                    color = IM_COL32(255, 60, 60, 255);
                }
                else if (KLSC_ResourceNode r; m_World->getComponent(entity, r))
                {
                    hx = 1.5f; hy = 1.0f; hz = 1.5f;
                    color = (r.m_Type == KLS_ResourceType::Gold)
                        ? IM_COL32(255, 220, 0, 255)
                        : IM_COL32(60, 200, 60, 255);
                }

                glm::vec3 corners[8];
                int idx = 0;
                for (int ix = 0; ix < 2; ++ix)
                    for (int iy = 0; iy < 2; ++iy)
                        for (int iz = 0; iz < 2; ++iz)
                        {
                            corners[idx++] = glm::vec3(
                                t.m_Translation[0] + (ix ? hx : -hx),
                                t.m_Translation[1] + (iy ? hy : -hy) + hy,
                                t.m_Translation[2] + (iz ? hz : -hz));
                        }

                glm::vec2 s[8];
                bool ok = true;
                for (int i = 0; i < 8; ++i)
                {
                    glm::vec4 clip = vp_mat * glm::vec4(corners[i], 1.0f);
                    if (clip.w <= 0.0f) { ok = false; break; }
                    glm::vec3 ndc = glm::vec3(clip) / clip.w;
                    s[i] = glm::vec2(
                        (ndc.x * 0.5f + 0.5f) * vp_size.x,
                        (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
                }
                if (!ok) return;

                const int edges[12][2] = {
                    { 0,1 },{ 1,3 },{ 3,2 },{ 2,0 },
                    { 4,5 },{ 5,7 },{ 7,6 },{ 6,4 },
                    { 0,4 },{ 1,5 },{ 2,6 },{ 3,7 }
                };
                for (const auto& e : edges)
                {
                    draw->AddLine(ImVec2(s[e[0]].x, s[e[0]].y),
                        ImVec2(s[e[1]].x, s[e[1]].y), color, 1.5f);
                }
            });
    }

    // -------------------------------------------------------------------------
    // Selection rectangle — the box-drag overlay. Drawn last (on top).
    // -------------------------------------------------------------------------
    void KLS_AOE_GameDebugOverlay::DrawSelectionRect()
    {
        if (!m_Input || !m_Input->m_IsDraggingBox) return;

        ImDrawList* draw_list = ImGui::GetForegroundDrawList();

        const ImVec2 p1(
            std::min(m_Input->m_DragStart.x, m_Input->m_DragCurrent.x),
            std::min(m_Input->m_DragStart.y, m_Input->m_DragCurrent.y));

        const ImVec2 p2(
            std::max(m_Input->m_DragStart.x, m_Input->m_DragCurrent.x),
            std::max(m_Input->m_DragStart.y, m_Input->m_DragCurrent.y));

        draw_list->AddRectFilled(p1, p2, IM_COL32(0, 255, 0, 40));
        draw_list->AddRect(p1, p2, IM_COL32(0, 255, 0, 255));
    }

    void KLS_AOE_GameDebugOverlay::DrawPatrolRoute()
    {
        if (!m_World || !m_SelectedUnits || m_SelectedUnits->empty()) return;

        glm::mat4 vp_mat;
        ImVec2 vp_size;
        if (!BuildProjection(vp_mat, vp_size)) return;

        auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
            {
                glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);
                if (clip.w <= 0.0f) return false;
                glm::vec3 ndc = glm::vec3(clip) / clip.w;
                out = ImVec2((ndc.x * 0.5f + 0.5f) * vp_size.x,
                    (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
                return true;
            };

        ImDrawList* draw = ImGui::GetForegroundDrawList();

        for (KLS_Entity entity : *m_SelectedUnits)
        {
            KLSC_UnitCommand command;
            KLSC_UnitCommandStack stack;
            if (!m_World->getComponent(entity, command) || !m_World->getComponent(entity, stack)) continue;

            const KLS_UnitOrder* patrol = nullptr;
            if (command.m_HasOrder && command.m_CurrentOrder.m_Type == KLS_UnitOrder::Type::Patrol)
                patrol = &command.m_CurrentOrder;
            for (uint8_t i = 0; !patrol && i < stack.m_Count; ++i)
            {
                if (stack.m_Pending[i].m_Type == KLS_UnitOrder::Type::Patrol)
                    patrol = &stack.m_Pending[i];
            }
            if (!patrol) continue;

            const float ax = static_cast<float>(patrol->m_TargetPos.m_x) / KLS::COORD_SCALE;
            const float az = static_cast<float>(patrol->m_TargetPos.m_z) / KLS::COORD_SCALE;
            const float bx = static_cast<float>(patrol->m_TargetPos2.m_x) / KLS::COORD_SCALE;
            const float bz = static_cast<float>(patrol->m_TargetPos2.m_z) / KLS::COORD_SCALE;

            const float ay = SampleTerrainHeight(ax, az);
            const float by = SampleTerrainHeight(bx, bz);

            ImVec2 sa, sb;
            const bool have_a = project(glm::vec3(ax, ay, az), sa);
            const bool have_b = project(glm::vec3(bx, by, bz), sb);

            if (have_a && have_b)
            {
                const float dx = sb.x - sa.x;
                const float dz = sb.y - sa.y;
                const float len = std::sqrt(dx * dx + dz * dz);
                const float dash = 8.0f;
                const float gap = 4.0f;
                const float step = dash + gap;
                const int segments = static_cast<int>(len / step);
                for (int i = 0; i < segments; ++i)
                {
                    const float t0 = (static_cast<float>(i) * step) / len;
                    const float t1 = (static_cast<float>(i) * step + dash) / len;
                    ImVec2 a(sa.x + dx * t0, sa.y + dz * t0);
                    ImVec2 b(sa.x + dx * t1, sa.y + dz * t1);
                    draw->AddLine(a, b, IM_COL32(0, 200, 255, 180), 2.0f);
                }
            }

            if (have_a)
            {
                const bool active = !patrol->m_PatrolHeadingToB;
                draw->AddCircleFilled(sa, 5.0f, active ? IM_COL32(0, 200, 255, 255) : IM_COL32(0, 200, 255, 140));
                draw->AddCircle(sa, 9.0f, IM_COL32(0, 200, 255, 255), 16, 2.0f);
            }
            if (have_b)
            {
                const bool active = patrol->m_PatrolHeadingToB;
                draw->AddCircleFilled(sb, 5.0f, active ? IM_COL32(0, 200, 255, 255) : IM_COL32(0, 200, 255, 140));
                draw->AddCircle(sb, 9.0f, IM_COL32(0, 200, 255, 255), 16, 2.0f);
            }
        }
    }

    void KLS_AOE_GameDebugOverlay::DrawPatrolPlacementPreview()
    {
        if (!m_PatrolPlacement || !m_PatrolPlacement->m_IsActive) return;

        glm::mat4 vp_mat;
        ImVec2 vp_size;
        if (!BuildProjection(vp_mat, vp_size)) return;

        auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
            {
                glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);
                if (clip.w <= 0.0f) return false;
                glm::vec3 ndc = glm::vec3(clip) / clip.w;
                out = ImVec2((ndc.x * 0.5f + 0.5f) * vp_size.x,
                    (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
                return true;
            };

        ImDrawList* draw = ImGui::GetForegroundDrawList();

        ImVec2 sa;
        bool have_a = false;
        if (m_PatrolPlacement->m_HasA)
        {
            const float ax = static_cast<float>(m_PatrolPlacement->m_A.m_x) / KLS::COORD_SCALE;
            const float az = static_cast<float>(m_PatrolPlacement->m_A.m_z) / KLS::COORD_SCALE;
            const float ay = SampleTerrainHeight(ax, az);
            have_a = project(glm::vec3(ax, ay, az), sa);
            if (have_a)
            {
                draw->AddCircleFilled(sa, 5.0f, IM_COL32(0, 200, 255, 255));
                draw->AddCircle(sa, 9.0f, IM_COL32(0, 200, 255, 255), 16, 2.0f);
            }
        }

        // Preview line from A to the cursor.
        if (have_a && m_PatrolPlacement->m_HasPreview)
        {
            const float px = static_cast<float>(m_PatrolPlacement->m_PreviewPos.m_x) / KLS::COORD_SCALE;
            const float pz = static_cast<float>(m_PatrolPlacement->m_PreviewPos.m_z) / KLS::COORD_SCALE;
            const float py = SampleTerrainHeight(px, pz);

            ImVec2 sp;
            if (project(glm::vec3(px, py, pz), sp))
            {
                const float dx = sp.x - sa.x;
                const float dz = sp.y - sa.y;
                const float len = std::sqrt(dx * dx + dz * dz);
                const float dash = 8.0f;
                const float gap = 4.0f;
                const float step = dash + gap;
                const int segments = static_cast<int>(len / step);
                for (int i = 0; i < segments; ++i)
                {
                    const float t0 = (static_cast<float>(i) * step) / len;
                    const float t1 = (static_cast<float>(i) * step + dash) / len;
                    ImVec2 a(sa.x + dx * t0, sa.y + dz * t0);
                    ImVec2 b(sa.x + dx * t1, sa.y + dz * t1);
                    draw->AddLine(a, b, IM_COL32(0, 200, 255, 120), 2.0f);
                }
            }
        }
    }

    void KLS_AOE_GameDebugOverlay::DrawCommandPings()
    {
        if (!m_Input || m_Input->m_CommandPings.empty()) return;

        glm::mat4 vp_mat;
        ImVec2 vp_size;
        if (!BuildProjection(vp_mat, vp_size)) return;

        auto project = [&](const glm::vec3& p, ImVec2& out) -> bool
            {
                glm::vec4 clip = vp_mat * glm::vec4(p, 1.0f);
                if (clip.w <= 0.0f) return false;
                glm::vec3 ndc = glm::vec3(clip) / clip.w;
                out = ImVec2((ndc.x * 0.5f + 0.5f) * vp_size.x,
                    (1.0f - (ndc.y * 0.5f + 0.5f)) * vp_size.y);
                return true;
            };

        ImDrawList* draw = ImGui::GetForegroundDrawList();

        constexpr int kSegments = 24;
        constexpr float kStartRadius = 0.5f;
        constexpr float kEndRadius = 3.0f;

        for (const auto& ping : m_Input->m_CommandPings)
        {
            const float t = (ping.m_Duration > 0.0f) ? (ping.m_Age / ping.m_Duration) : 1.0f;
            const float radius = kStartRadius + (kEndRadius - kStartRadius) * t;
            const float alpha = (1.0f - t);

            const ImU32 rgb = ping.m_Color & 0x00FFFFFFu;
            const ImU32 color = rgb | (static_cast<ImU32>(alpha * 255.0f) << 24);

            const float cx = static_cast<float>(ping.m_Pos.m_x) / KLS::COORD_SCALE;
            const float cz = static_cast<float>(ping.m_Pos.m_z) / KLS::COORD_SCALE;

            ImVec2 pts[kSegments];
            bool ok = true;
            for (int i = 0; i < kSegments; ++i)
            {
                const float angle = (static_cast<float>(i) / kSegments) * 6.2831853f;
                const float wx = cx + std::cos(angle) * radius;
                const float wz = cz + std::sin(angle) * radius;
                const float wy = SampleTerrainHeight(wx, wz);
                if (!project(glm::vec3(wx, wy, wz), pts[i])) { ok = false; break; }
            }
            if (!ok) continue;

            draw->AddPolyline(pts, kSegments, color, ImDrawFlags_Closed, 2.5f);
        }
    }

}
