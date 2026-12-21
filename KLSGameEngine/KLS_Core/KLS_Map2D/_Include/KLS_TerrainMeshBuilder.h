#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>

namespace KLS::core
{
    class KLS_TerrainMeshBuilder
    {
    public:
        static bool BuildTileInfo(const KLS::KLS_TerrainTile& tile, KLS_Mesh_CPU::KLS_Mesh_CPU_Info& out);

        static KLS_AssetId CreateRuntimeMeshAsset(
            KLS_AssetManager* assetManager,
            const KLS::KLS_TerrainTile& tile,
            const std::string& assetName);
    };
}