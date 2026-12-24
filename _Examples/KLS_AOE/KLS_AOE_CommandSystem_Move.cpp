#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_Formation.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <cmath>

namespace KLS::core
{
    void KLS_CommandSystem::QueueMoveCommand(const std::vector<KLS_Entity>& entities,
        const KLS::KLS_WorldPos& target_pos, bool append)
    {
        KLS_Command cmd;
        cmd.m_Payload = KLS_CmdMove{ entities, target_pos, append };
        m_CommandQueue.push_back(std::move(cmd));
    }

    void KLS_CommandSystem::HandleCommand(const KLS_CmdMove& cmd)
    {
        KLS_INFO("HandleCommand(Move): {} entities, target=({}, {})",
            cmd.m_Entities.size(),
            static_cast<float>(cmd.m_TargetPos.m_x) / KLS::COORD_SCALE,
            static_cast<float>(cmd.m_TargetPos.m_z) / KLS::COORD_SCALE);

        auto positions = KLS_Formation::GenerateGridFormation(cmd.m_TargetPos, cmd.m_Entities.size(), 2.0f);

        for (size_t i = 0; i < cmd.m_Entities.size(); ++i)
        {
            const KLS_Entity e = cmd.m_Entities[i];
            KLS_UnitOrder order;
            order.m_Type = KLS_UnitOrder::Type::Move;
            order.m_TargetPos = positions[i];
            PushStack(e, order, !cmd.m_Append);
        }
    }

    bool KLS_CommandSystem::Enter_Move(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, const KLS_UnitOrder& order)
    {
        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform))
            return false;

        cmd.m_TargetEntity = {};
        if (!sys->PathTo(cmd, unit, transform, order.m_TargetPos))
        {
            cmd.m_Done = true;
            return true;
        }

        if (cmd.m_PathLength <= 1)
            cmd.m_Done = true;

        return true;
    }

    void KLS_CommandSystem::Update_Move(KLS_CommandSystem* sys, KLS_Entity e,
        KLSC_UnitCommand& cmd, float delta_time)
    {
        KLSC_Unit unit;
        KLSC_Transform transform;
        if (!sys->m_World->getComponent(e, unit) || !sys->m_World->getComponent(e, transform)) return;

        if (cmd.m_PathLength == 0 || cmd.m_CurrentPathIndex >= cmd.m_PathLength)
        {
            cmd.m_Done = true;
            return;
        }

        const KLS::KLS_WorldPos& wp = cmd.m_Path[cmd.m_CurrentPathIndex];
        const float tx = static_cast<float>(wp.m_x) / KLS::COORD_SCALE;
        const float tz = static_cast<float>(wp.m_z) / KLS::COORD_SCALE;

        float dx = tx - transform.m_Translation[0];
        float dz = tz - transform.m_Translation[2];
        const float dist = std::sqrt(dx * dx + dz * dz);
        const float step = unit.m_MoveSpeed * delta_time;

        if (dist <= step)
        {
            transform.m_Translation[0] = tx;
            transform.m_Translation[2] = tz;
            cmd.m_CurrentPathIndex++;
            if (cmd.m_CurrentPathIndex >= cmd.m_PathLength)
                cmd.m_Done = true;
        }
        else
        {
            const float ratio = step / dist;
            transform.m_Translation[0] += dx * ratio;
            transform.m_Translation[2] += dz * ratio;
        }

        transform.m_Translation[1] = sys->SampleTerrainHeight(transform.m_Translation[0], transform.m_Translation[2]);
        sys->m_World->setComponent(e, transform);
    }

    void KLS_CommandSystem::Exit_Move(KLS_CommandSystem*, KLS_Entity, KLSC_UnitCommand& cmd)
    {
        cmd.m_PathLength = 0;
        cmd.m_CurrentPathIndex = 0;
    }
}