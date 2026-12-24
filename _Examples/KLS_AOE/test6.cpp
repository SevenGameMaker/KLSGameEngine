#include "tests.h"

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Navigation.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Modification.h>

#include "KLS_AOE_ECS.h"
#include "KLS_AOE_CommandSystem.h"
#include "KLS_AOE_PlayerManager.h"

#include <filesystem>

namespace KLS_AOE_Test
{
    static std::vector<KLS::core::KLS_Entity> g_units;
    static KLS::KLS_TerrainManager* g_terrain_mgr = nullptr;
    static KLS::KLS_ModificationManager* g_mod_mgr = nullptr;
    static KLS::KLS_NavigationManager* g_nav_mgr = nullptr;
    static KLS::core::KLS_CommandSystem* g_cmd_sys = nullptr;
    static KLS::core::KLS_AOE_PlayerManager* g_players = nullptr;
    static KLS::core::KLS_GameDatabase* g_db = nullptr;

    void RunTest6(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Starting KLS_AOE Foundation Test 6 (Gameplay) ---");

        if (!level || !level->getECSWorld()) return;
        auto* world = level->getECSWorld();

        g_mod_mgr = new KLS::KLS_ModificationManager();
        g_terrain_mgr = new KLS::KLS_TerrainManager();
        g_nav_mgr = new KLS::KLS_NavigationManager();
        g_cmd_sys = new KLS::core::KLS_CommandSystem();
        g_players = new KLS::core::KLS_AOE_PlayerManager();
        g_db = new KLS::core::KLS_GameDatabase();

        g_players->AddPlayer(0, KLS::core::KLS_AOE_PlayerKind::Human, 500, 500, 500);

        g_terrain_mgr->Initialize(g_mod_mgr);
        g_nav_mgr->Initialize(level->getApplication(), g_terrain_mgr, g_mod_mgr);

        auto spawnCb = [](const std::string&, float, float, uint8_t) -> KLS::core::KLS_Entity { return {}; };
        g_cmd_sys->Initialize(world, g_nav_mgr, g_terrain_mgr, g_db, g_players, spawnCb);

        for (int tx = 0; tx <= 1; ++tx)
            for (int tz = 0; tz <= 1; ++tz)
                g_terrain_mgr->GetOrGenerateTile(KLS::KLS_TerrainTileCoord(tx, tz), 12345);

        std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";
        KLS::core::KLS_AssetId mesh = level->getApplication()->getAssetManager()->getPersistentAssetId(
            KLS::core::KLS_ASSET_TYPE::KLSAT_MESH_CPU, assetDir / "Meshes" / "cone.obj");
        KLS::core::KLS_AssetId mat = level->getApplication()->getAssetManager()->getPersistentAssetId(
            KLS::core::KLS_ASSET_TYPE::KLSAT_MATERIAL, assetDir / "Materials" / "HelloWorld.kmat");

        KLS::KLS_MovementProfile profile;
        profile.m_max_slope_rad = 1.05f;
        profile.m_max_step_height_m = 5.0f;
        profile.m_cost_flat = 1.0f;
        profile.m_cost_slope = 5.0f;

        for (int i = 0; i < 5; ++i)
        {
            std::string name = "unit_" + std::to_string(i);
            KLS::core::KLS_Entity e = world->createEntity(name);
            if (e.isValid())
            {
                g_units.push_back(e);

                KLS::core::KLSC_Transform t;
                t.m_Translation[0] = 10.0f + (i * 2.0f);
                t.m_Translation[1] = 0.0f;
                t.m_Translation[2] = 10.0f;
                t.m_Scale[0] = 1.0f; t.m_Scale[1] = 1.0f; t.m_Scale[2] = 1.0f;

                KLS::core::KLSC_Mesh m;
                m.m_MeshAsset = mesh;
                m.m_MaterialAsset = mat;

                KLS::core::KLSC_Unit u;
                u.m_MoveSpeed = 10.0f;
                u.m_Radius = 0.5f;
                u.m_MoveProfile = profile;
                u.m_DefId = g_db->HashString("Soldier");

                KLS::core::KLSC_UnitCommand cmd;
                cmd.m_State = KLS::core::KLS_UnitState::Idle;
                cmd.m_PathLength = 0;
                cmd.m_CurrentPathIndex = 0;

                world->setComponent(e, t);
                world->setComponent(e, m);
                world->setComponent(e, u);
                world->setComponent(e, cmd);
                world->setComponent(e, KLS::core::KLSC_PlayerOwner{ 0 });
                world->setComponent(e, KLS::core::KLSC_UnitCommandStack{});
                world->setComponent(e, KLS::core::KLSC_Selectable{});
            }
        }

        KLS::KLS_WorldPos target(250 * KLS::COORD_SCALE, 0, 250 * KLS::COORD_SCALE);
        KLS_INFO("Issuing move command to (250, 250) for 5 units.");
        g_cmd_sys->QueueMoveCommand(g_units, target);

        g_cmd_sys->Tick(0.0f);

        KLS_INFO("Simulating 30 seconds of movement...");
        for (int i = 0; i < 300; ++i)
        {
            g_cmd_sys->Tick(0.1f);
        }
        KLS_INFO("Simulation finished. Units should be at (250, 250).");
        KLS_INFO("--- Finished KLS_AOE Foundation Test 6 Setup ---");
    }

    void CleanupTest6(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Cleaning up KLS_AOE Foundation Test 6 ---");
        if (level && level->getECSWorld())
        {
            auto* world = level->getECSWorld();
            for (auto& e : g_units) if (e.isValid()) world->destroyEntity(e);
        }
        g_units.clear();

        if (g_cmd_sys) { delete g_cmd_sys; g_cmd_sys = nullptr; }
        if (g_players) { delete g_players; g_players = nullptr; }
        if (g_db) { delete g_db; g_db = nullptr; }
        if (g_nav_mgr) { delete g_nav_mgr; g_nav_mgr = nullptr; }
        if (g_terrain_mgr) { delete g_terrain_mgr; g_terrain_mgr = nullptr; }
        if (g_mod_mgr) { delete g_mod_mgr; g_mod_mgr = nullptr; }
    }
}