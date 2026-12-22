#include "KLS_AOE_PlayerManager.h"

namespace KLS::core
{
    KLS_AOE_PlayerState* KLS_AOE_PlayerManager::AddPlayer(uint8_t playerId, KLS_AOE_PlayerKind kind,
        int32_t gold, int32_t wood, int32_t food)
    {
        // Replace if the id already exists.
        for (auto& p : m_Players)
        {
            if (p.m_PlayerId == playerId)
            {
                p.m_Kind = kind;
                p.m_Resources = KLS_PlayerResources{ gold, wood, food };
                return &p;
            }
        }
        KLS_AOE_PlayerState state;
        state.m_PlayerId = playerId;
        state.m_Kind = kind;
        state.m_Resources = KLS_PlayerResources{ gold, wood, food };
        m_Players.push_back(state);
        return &m_Players.back();
    }

    KLS_AOE_PlayerState* KLS_AOE_PlayerManager::GetPlayer(uint8_t playerId)
    {
        for (auto& p : m_Players) if (p.m_PlayerId == playerId) return &p;
        return nullptr;
    }

    const KLS_AOE_PlayerState* KLS_AOE_PlayerManager::GetPlayer(uint8_t playerId) const
    {
        for (const auto& p : m_Players) if (p.m_PlayerId == playerId) return &p;
        return nullptr;
    }

    bool KLS_AOE_PlayerManager::CanAfford(uint8_t playerId, const KLS_CostDef& cost) const
    {
        const KLS_AOE_PlayerState* p = GetPlayer(playerId);
        if (!p) return false;
        return p->m_Resources.m_Gold >= cost.m_Gold
            && p->m_Resources.m_Wood >= cost.m_Wood
            && p->m_Resources.m_Food >= cost.m_Food;
    }

    bool KLS_AOE_PlayerManager::Spend(uint8_t playerId, const KLS_CostDef& cost)
    {
        KLS_AOE_PlayerState* p = GetPlayer(playerId);
        if (!p) return false;
        if (p->m_Resources.m_Gold < cost.m_Gold
            || p->m_Resources.m_Wood < cost.m_Wood
            || p->m_Resources.m_Food < cost.m_Food)
            return false;
        p->m_Resources.m_Gold -= cost.m_Gold;
        p->m_Resources.m_Wood -= cost.m_Wood;
        p->m_Resources.m_Food -= cost.m_Food;
        return true;
    }

    void KLS_AOE_PlayerManager::Refund(uint8_t playerId, const KLS_CostDef& cost)
    {
        KLS_AOE_PlayerState* p = GetPlayer(playerId);
        if (!p) return;
        p->m_Resources.m_Gold += cost.m_Gold;
        p->m_Resources.m_Wood += cost.m_Wood;
        p->m_Resources.m_Food += cost.m_Food;
    }

    void KLS_AOE_PlayerManager::Clear() { m_Players.clear(); }
}