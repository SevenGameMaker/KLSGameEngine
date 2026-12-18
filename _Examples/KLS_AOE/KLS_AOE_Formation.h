#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <vector>
#include <cmath>

namespace KLS::core
{
    class KLS_Formation
    {
    public:
        // Calculates a grid of destination points centered around the target position.
        // Returns a vector of world positions, one for each unit.
        static std::vector<KLS::KLS_WorldPos> GenerateGridFormation(
            const KLS::KLS_WorldPos& center,
            size_t unit_count,
            float spacing_meters);
    };
}