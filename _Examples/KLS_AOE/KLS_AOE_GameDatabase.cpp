#include "KLS_AOE_GameDatabase.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>

#include <json.hpp>
#include <fstream>
#include <sstream>
#include <filesystem>

using json = nlohmann::json;

namespace KLS::core
{
    KLS_GameDatabase::KLS_GameDatabase()
    {
        InitializeDefaults();
    }

    KLS_GameDatabase::~KLS_GameDatabase() {}

    bool KLS_GameDatabase::initialize(KLS::core::KLS_Application& app)
    {
        std::filesystem::path dataPath = std::filesystem::current_path() / "Assets" / "Data" / "GameDefs.json";
        if (std::filesystem::exists(dataPath))
        {
            LoadFromFile(dataPath.string());
        }

        ResolveAssetPaths(app);
        return true;
    }

    void KLS_GameDatabase::shutdown()
    {
        // The registry's unique_ptrs own the definitions. Nothing to release here
        // unless definitions later hold GPU resources.
    }

    uint32_t KLS_GameDatabase::HashString(const std::string& str) const
    {
        return KLS_Registry::HashName(str);
    }

    void KLS_GameDatabase::InitializeDefaults()
    {
        // --- Town Center ---
        KLS_BuildingDef tc;
        tc.m_SizeX = 6;
        tc.m_SizeZ = 6;
        tc.m_MaxHealth = 1500;
        tc.m_MeshPath = "Meshes/hut7.obj";
        tc.m_ModelScale = 0.1f;
        tc.m_BuildTime = 15.0f;
        tc.m_AcceptsResources = 0b111;   // Gold | Wood | Food
        tc.m_Commands.push_back({ KLS_CommandType::Train, "Train Worker", "Train a worker", "",{}, "", "Worker" });
        m_Registry.Register<KLS_BuildingDef>("TownCenter", tc);

        // --- Barracks ---
        KLS_BuildingDef barracks;
        barracks.m_SizeX = 4;
        barracks.m_SizeZ = 4;
        barracks.m_MaxHealth = 1000;
        barracks.m_MeshPath = "Meshes/hut5.obj";
        barracks.m_ModelScale = 0.1f;
        barracks.m_BuildTime = 10.0f;
        barracks.m_AcceptsResources = 0;   // Not a drop-off
        barracks.m_Commands.push_back({ KLS_CommandType::Train, "Train Soldier", "Train a soldier", "",{}, "", "Soldier" });
        m_Registry.Register<KLS_BuildingDef>("Barracks", barracks);

        // --- Worker ---
        KLS_UnitDef worker;
        worker.m_MaxHealth = 50;
        worker.m_MoveSpeed = 8.0f;
        worker.m_Radius = 0.4f;
        worker.m_SightRadius = 8.0f;
        worker.m_MeshPath = "Meshes/sphere.obj";
        worker.m_ModelScale = 1.0f;
        worker.m_GatherRate = 1.0f;
        worker.m_CarryCapacity = 3.0f;
        worker.m_MoveProfile = { 1.05f, 5.0f, 1.0f, 5.0f };
        worker.m_BuildTime = 1.0f;
        worker.m_Commands.push_back({ KLS_CommandType::Move, "Move", "Move to location", "Textures/aoe/move.png",{}, "", "" });
        worker.m_Commands.push_back({ KLS_CommandType::Stop, "Stop", "Stop all actions", "",{}, "", "" });
        worker.m_Commands.push_back({ KLS_CommandType::Gather, "Gather", "Gather resources", "",{}, "", "" });
        worker.m_Commands.push_back({ KLS_CommandType::Build, "Build TC", "Construct a Town Center", "",{}, "TownCenter", "" });
        worker.m_Commands.push_back({ KLS_CommandType::Build, "Build Barracks", "Construct a Barracks", "",{}, "Barracks", "" });
        worker.m_Commands.push_back({ KLS_CommandType::Patrol, "Patrol", "Patrol between two points", "",{}, "", "" });
        m_Registry.Register<KLS_UnitDef>("Worker", worker);

        // --- Soldier ---
        KLS_UnitDef soldier;
        soldier.m_MaxHealth = 100;
        soldier.m_MoveSpeed = 10.0f;
        soldier.m_Radius = 0.5f;
        soldier.m_SightRadius = 12.0f;
        soldier.m_MeshPath = "Meshes/cone.obj";
        soldier.m_ModelScale = 1.0f;
        soldier.m_GatherRate = 0.0f;        // soldiers do not gather
        soldier.m_CarryCapacity = 0.0f;
        soldier.m_MoveProfile = { 1.05f, 5.0f, 1.0f, 5.0f };
        soldier.m_BuildTime = 3.0f;
        soldier.m_Commands.push_back({ KLS_CommandType::Move, "Move", "Move to location", "Textures/aoe/move.png",{}, "", "" });
        soldier.m_Commands.push_back({ KLS_CommandType::Stop, "Stop", "Stop all actions", "",{}, "", "" });
        soldier.m_Commands.push_back({ KLS_CommandType::Attack, "Attack", "Attack target", "",{}, "", "" });
        soldier.m_Commands.push_back({ KLS_CommandType::Patrol, "Patrol", "Patrol between two points", "",{}, "", "" });
        m_Registry.Register<KLS_UnitDef>("Soldier", soldier);

        // --- Tree ---
        KLS_ResourceDef tree;
        tree.m_ResourceType = KLS_ResourceType::Wood;
        tree.m_MaxAmount = 200;
        tree.m_MeshPath = "Meshes/hut7.obj";
        tree.m_ModelScale = 0.1f;
        tree.m_SizeX = 1;
        tree.m_SizeZ = 1;
        m_Registry.Register<KLS_ResourceDef>("Tree", tree);

        // --- Gold Mine ---
        KLS_ResourceDef gold;
        gold.m_ResourceType = KLS_ResourceType::Gold;
        gold.m_MaxAmount = 1000;
        gold.m_MeshPath = "Meshes/hut5.obj";
        gold.m_ModelScale = 0.1f;
        gold.m_SizeX = 3;
        gold.m_SizeZ = 3;
        m_Registry.Register<KLS_ResourceDef>("GoldMine", gold);
    }

    void KLS_GameDatabase::ResolveCommandIcons(KLS::core::KLS_Application& app, std::vector<KLS_CommandDef>& commands)
    {
        auto* assetMgr = app.getAssetManager();
        auto* derived = app.getDerivedAssets();
        if (!assetMgr) return;

        std::filesystem::path assetDir = std::filesystem::current_path() / "Assets";

        for (auto& cmd : commands)
        {
            if (cmd.m_IconAssetPath.empty()) continue;

            cmd.m_IconAsset = assetMgr->getPersistentAssetId(
                KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU,
                assetDir / cmd.m_IconAssetPath);

            if (!cmd.m_IconAsset.isValid()) continue;

            // Kick the load so we can get the runtime UUID.
            KLS_UUID cpuUuid = assetMgr->getAssetById(cmd.m_IconAsset);
            if (cpuUuid == 0) continue;

            // Request the derived GPU texture. Returns the derived record's UUID — NOT the same as cpuUuid.
            if (derived)
            {
                cmd.m_IconDerivedUuid = derived->request(
                    KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU,
                    { { KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, cpuUuid } });
            }
        }
    }

    void KLS_GameDatabase::ResolveAssetPaths(KLS::core::KLS_Application& app)
    {
        m_Registry.ForEachOfTypeMutable<KLS_UnitDef>([&](KLS_UnitDef& def)
            {
                ResolveCommandIcons(app, def.m_Commands);
            });

        m_Registry.ForEachOfTypeMutable<KLS_BuildingDef>([&](KLS_BuildingDef& def)
            {
                ResolveCommandIcons(app, def.m_Commands);
            });
    }

    void KLS_GameDatabase::LoadFromFile(const std::string& filepath)
    {
        std::ifstream file(filepath);
        if (!file.is_open())
        {
            KLS_WARN("GameDatabase: Could not open '{0}'. Using defaults.", filepath);
            return;
        }

        std::stringstream buffer;
        buffer << file.rdbuf();
        std::string jsonStr = buffer.str();

        json j = json::parse(jsonStr, nullptr, false);
        if (j.is_discarded())
        {
            KLS_ERROR("GameDatabase: JSON parse error in '{0}'. Using defaults.", filepath);
            return;
        }

        if (j.contains("units"))
        {
            for (auto& [key, val] : j["units"].items())
            {
                KLS_UnitDef unit;
                if (const KLS_UnitDef* existing = m_Registry.FindByName<KLS_UnitDef>(key))
                    unit = *existing;

                if (val.contains("model_scale")) unit.m_ModelScale = val["model_scale"];
                if (val.contains("offset_x")) unit.m_ModelOffsetX = val["offset_x"];
                if (val.contains("offset_y")) unit.m_ModelOffsetY = val["offset_y"];
                if (val.contains("offset_z")) unit.m_ModelOffsetZ = val["offset_z"];
                if (val.contains("max_health")) unit.m_MaxHealth = val["max_health"];
                if (val.contains("move_speed")) unit.m_MoveSpeed = val["move_speed"];
                if (val.contains("radius")) unit.m_Radius = val["radius"];
                if (val.contains("sight")) unit.m_SightRadius = val["sight"];
                if (val.contains("gather_rate")) unit.m_GatherRate = val["gather_rate"];
                if (val.contains("carry_capacity")) unit.m_CarryCapacity = val["carry_capacity"];
                if (val.contains("mesh_path")) unit.m_MeshPath = val["mesh_path"].get<std::string>();
                if (val.contains("build_time")) unit.m_BuildTime = val["build_time"];

                m_Registry.Register<KLS_UnitDef>(key, unit);
            }
        }
    
        if (j.contains("buildings"))
        {
            for (auto& [key, val] : j["buildings"].items())
            {
                KLS_BuildingDef bld;
                if (const KLS_BuildingDef* existing = m_Registry.FindByName<KLS_BuildingDef>(key))
                    bld = *existing;

                if (val.contains("model_scale")) bld.m_ModelScale = val["model_scale"];
                if (val.contains("offset_x")) bld.m_ModelOffsetX = val["offset_x"];
                if (val.contains("offset_y")) bld.m_ModelOffsetY = val["offset_y"];
                if (val.contains("offset_z")) bld.m_ModelOffsetZ = val["offset_z"];
                if (val.contains("size_x")) bld.m_SizeX = val["size_x"];
                if (val.contains("size_z")) bld.m_SizeZ = val["size_z"];
                if (val.contains("max_health")) bld.m_MaxHealth = val["max_health"];
                if (val.contains("mesh_path")) bld.m_MeshPath = val["mesh_path"].get<std::string>();
                if (val.contains("build_time")) bld.m_BuildTime = val["build_time"];

                m_Registry.Register<KLS_BuildingDef>(key, bld);
            }
        }

        if (j.contains("resources"))
        {
            for (auto& [key, val] : j["resources"].items())
            {
                KLS_ResourceDef res;
                if (const KLS_ResourceDef* existing = m_Registry.FindByName<KLS_ResourceDef>(key))
                    res = *existing;

                if (val.contains("model_scale")) res.m_ModelScale = val["model_scale"];
                if (val.contains("offset_x")) res.m_ModelOffsetX = val["offset_x"];
                if (val.contains("offset_y")) res.m_ModelOffsetY = val["offset_y"];
                if (val.contains("offset_z")) res.m_ModelOffsetZ = val["offset_z"];
                if (val.contains("size_x")) res.m_SizeX = val["size_x"];
                if (val.contains("size_z")) res.m_SizeZ = val["size_z"];
                if (val.contains("max_amount")) res.m_MaxAmount = val["max_amount"];
                if (val.contains("mesh_path")) res.m_MeshPath = val["mesh_path"].get<std::string>();

                m_Registry.Register<KLS_ResourceDef>(key, res);
            }
        }

        KLS_INFO("GameDatabase loaded successfully from {0}", filepath);
    }

    const KLS_UnitDef* KLS_GameDatabase::GetUnitDef(uint32_t id) const
    {
        return m_Registry.Find<KLS_UnitDef>(id);
    }

    const KLS_BuildingDef* KLS_GameDatabase::GetBuildingDef(uint32_t id) const
    {
        return m_Registry.Find<KLS_BuildingDef>(id);
    }

    const KLS_ResourceDef* KLS_GameDatabase::GetResourceDef(uint32_t id) const
    {
        return m_Registry.Find<KLS_ResourceDef>(id);
    }

    const KLS_UnitDef* KLS_GameDatabase::GetUnitDefByName(const std::string& name) const
    {
        return m_Registry.FindByName<KLS_UnitDef>(name);
    }

    const KLS_BuildingDef* KLS_GameDatabase::GetBuildingDefByName(const std::string& name) const
    {
        return m_Registry.FindByName<KLS_BuildingDef>(name);
    }

    const KLS_ResourceDef* KLS_GameDatabase::GetResourceDefByName(const std::string& name) const
    {
        return m_Registry.FindByName<KLS_ResourceDef>(name);
    }
}