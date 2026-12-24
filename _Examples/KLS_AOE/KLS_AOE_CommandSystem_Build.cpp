#include "KLS_AOE_CommandSystem.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <algorithm>
#include <cmath>

namespace KLS::core
{
    void KLS_CommandSystem::QueueBuildCommand(const std::vector<KLS_Entity>& entities,
        KLS_Entity building_entity, bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdBuild{ entities, building_entity, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdBuild& cmd)
    {
        if (!cmd.m_TargetBuildingEntity.isValid()) return;

        for (KLS_Entity e : cmd.m_Entities)
        {
            KLS_UnitOrder order;
            order.m_Type = KLS_UnitOrder::Type::Build;
            order.m_TargetEntity = cmd.m_TargetBuildingEntity;
            PushStack(e, order, !cmd.m_Append);
        }
    }

    bool KLS_CommandSystem::Enter_Build(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        if (!order.m_TargetEntity.isValid()) return false;

        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform)) return false;

        KLSC_Transform buildingT;
        KLSC_Building building;
        if (!sys->m_World->getComponent(order.m_TargetEntity, buildingT) ||
            !sys->m_World->getComponent(order.m_TargetEntity, building)) return false;

        const KLS_BuildingDef* bdef = sys->m_Db ? sys->m_Db->GetBuildingDef(building.m_DefId) : nullptr;
        if (!bdef) return false;

        cmd.m_TargetEntity = order.m_TargetEntity;

        const float half_extent = std::max(bdef->m_SizeX, bdef->m_SizeZ) * 0.5f;
        const float reach = half_extent + unit.m_Radius + 1.5f;

        if (sys->DistanceMeters(transform, buildingT) <= reach + 1.5f)
            return true;

        const KLS::KLS_WorldPos bPos(
            static_cast<int64_t>(buildingT.m_Translation[0] * KLS::COORD_SCALE), 0,
            static_cast<int64_t>(buildingT.m_Translation[2] * KLS::COORD_SCALE));
        const KLS::KLS_WorldPos desired = sys->ComputeApproachPoint(
            bPos, half_extent, transform, unit.m_Radius + 1.5f);
        const KLS::KLS_WorldPos approach = sys->FindNearestFreeApproach(desired, 8, e);

        KLS_UnitOrder self;
        self.m_Type = KLS_UnitOrder::Type::Build;
        self.m_TargetEntity = order.m_TargetEntity;
        sys->PushSubStack(e, self);

        KLS_UnitOrder moveOrder;
        moveOrder.m_Type = KLS_UnitOrder::Type::Move;
        moveOrder.m_TargetPos = approach;
        sys->PushSubStack(e, moveOrder);

        sys->SetState(e, cmd, KLS_UnitState::Move, moveOrder);
        return true;
    }

    void KLS_CommandSystem::Update_Build(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, float delta_time)
    {
        if (!cmd.m_TargetEntity.isValid()) { cmd.m_Done = true; return; }

        KLSC_Transform buildingT;
        KLSC_Building building;
        if (!sys->m_World->getComponent(cmd.m_TargetEntity, buildingT) ||
            !sys->m_World->getComponent(cmd.m_TargetEntity, building))
        {
            cmd.m_Done = true;
            return;
        }

        const KLS_BuildingDef* bdef = sys->m_Db ? sys->m_Db->GetBuildingDef(building.m_DefId) : nullptr;
        if (!bdef) { cmd.m_Done = true; return; }

        if (building.m_BuildState == KLS_BuildingState::Site)
            building.m_BuildState = KLS_BuildingState::UnderConstruction;

        if (building.m_BuildState == KLS_BuildingState::UnderConstruction)
        {
            const float build_time = std::max(building.m_BuildTime, 0.001f);
            building.m_BuildProgress += delta_time / build_time;

            if (building.m_BuildProgress >= 1.0f)
            {
                building.m_BuildProgress = 1.0f;
                building.m_BuildState = KLS_BuildingState::Constructed;
            }

            WriteBuildingVisualScale(building, buildingT, *bdef);
            sys->m_World->setComponent(cmd.m_TargetEntity, building);
            sys->m_World->setComponent(cmd.m_TargetEntity, buildingT);
        }

        if (building.m_BuildState == KLS_BuildingState::Constructed)
            cmd.m_Done = true;
    }

    void KLS_CommandSystem::Exit_Build(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand& cmd)
    {
        cmd.m_TargetEntity = {};
    }
}