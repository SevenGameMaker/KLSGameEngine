#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include "KLS_AOE_GameState.h"
#include "KLS_AOE_DataDefinitions.h"

#include <vector>

namespace KLS::core
{
    class KLS_AOE_PlayerManager
    {
    public:
        KLS_AOE_PlayerState* AddPlayer(uint8_t playerId, KLS_AOE_PlayerKind kind,
            int32_t gold = 0, int32_t wood = 0, int32_t food = 0);
        KLS_AOE_PlayerState* GetPlayer(uint8_t playerId);
        const KLS_AOE_PlayerState* GetPlayer(uint8_t playerId) const;

        bool CanAfford(uint8_t playerId, const KLS_CostDef& cost) const;
        bool Spend(uint8_t playerId, const KLS_CostDef& cost);   // check + deduct (atomic-ish)
        void Refund(uint8_t playerId, const KLS_CostDef& cost);
        void Clear();

    private:
        std::vector<KLS_AOE_PlayerState> m_Players;
    };
}