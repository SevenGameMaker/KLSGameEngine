#include "KLS_AOE_GameDatabase.h"
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>

#include <json.hpp>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>

using json = nlohmann::json;

namespace KLS::core
{
    namespace
    {
        void ApplyModelRenderSettings(const json& value, KLSI_Definition& def)
        {
            // Keep compatibility with the old uniform scale and offset keys.
            if (value.contains("model_scale")) def.m_ModelScale = glm::vec3(value["model_scale"].get<float>());
            if (value.contains("model_scale_x")) def.m_ModelScale.x = value["model_scale_x"].get<float>();
            if (value.contains("model_scale_y")) def.m_ModelScale.y = value["model_scale_y"].get<float>();
            if (value.contains("model_scale_z")) def.m_ModelScale.z = value["model_scale_z"].get<float>();
            if (value.contains("offset_x")) def.m_ModelPositionOffset.x = value["offset_x"].get<float>();
            if (value.contains("offset_y")) def.m_ModelPositionOffset.y = value["offset_y"].get<float>();
            if (value.contains("offset_z")) def.m_ModelPositionOffset.z = value["offset_z"].get<float>();
            if (value.contains("model_position_offset_x")) def.m_ModelPositionOffset.x = value["model_position_offset_x"].get<float>();
            if (value.contains("model_position_offset_y")) def.m_ModelPositionOffset.y = value["model_position_offset_y"].get<float>();
            if (value.contains("model_position_offset_z")) def.m_ModelPositionOffset.z = value["model_position_offset_z"].get<float>();
            if (value.contains("model_rotation_offset_x")) def.m_ModelRotationOffset.x = value["model_rotation_offset_x"].get<float>();
            if (value.contains("model_rotation_offset_y")) def.m_ModelRotationOffset.y = value["model_rotation_offset_y"].get<float>();
            if (value.contains("model_rotation_offset_z")) def.m_ModelRotationOffset.z = value["model_rotation_offset_z"].get<float>();
            if (value.contains("model_scale_offset_x")) def.m_ModelScaleOffset.x = value["model_scale_offset_x"].get<float>();
            if (value.contains("model_scale_offset_y")) def.m_ModelScaleOffset.y = value["model_scale_offset_y"].get<float>();
            if (value.contains("model_scale_offset_z")) def.m_ModelScaleOffset.z = value["model_scale_offset_z"].get<float>();

            if (value.contains("footprint_cells_x")) def.m_FootprintCellsX = (std::max)(1, value["footprint_cells_x"].get<int32_t>());
            else if (value.contains("size_x")) def.m_FootprintCellsX = (std::max)(1, value["size_x"].get<int32_t>());
            if (value.contains("footprint_cells_z")) def.m_FootprintCellsZ = (std::max)(1, value["footprint_cells_z"].get<int32_t>());
            else if (value.contains("size_z")) def.m_FootprintCellsZ = (std::max)(1, value["size_z"].get<int32_t>());
        }
    }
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
        tc.m_MeshPath = "Meshes/hut7.obj";
        tc.m_Cost = { 0, 275, 0 };
        tc.m_BuildTime = 15.0f;
        tc.m_MaxHealth = 1500;
        tc.m_AcceptsResources = 0b111;
            tc.m_ModelScale = glm::vec3(0.1f, 0.1f, 0.1f);
            tc.m_SizeX = 8;
            tc.m_SizeZ = 4; 
            tc.m_ModelPositionOffset = glm::vec3(0.0f, 0.0f, 0.0f);
            tc.m_FootprintCellsX = tc.m_SizeX; tc.m_FootprintCellsZ = tc.m_SizeZ;
        tc.m_Commands.push_back({ KLS_CommandType::Train, "Train Worker", "Train a worker", "",{}, "", "Worker" });
        m_Registry.Register<KLS_BuildingDef>("TownCenter", tc);

        // --- Barracks ---
        KLS_BuildingDef barracks;
        barracks.m_MeshPath = "Meshes/hut5.obj";
        barracks.m_Cost = { 0, 150, 0 };
        barracks.m_BuildTime = 10.0f;
		barracks.m_MaxHealth = 1000;
        barracks.m_AcceptsResources = 0;
            barracks.m_ModelScale = glm::vec3(0.1f, 0.1f, 0.1f);
            barracks.m_SizeX = 4;
            barracks.m_SizeZ = 4; 
            barracks.m_ModelPositionOffset = glm::vec3(0.0f, 0.0f, 1.0f);
            barracks.m_FootprintCellsX = barracks.m_SizeX; barracks.m_FootprintCellsZ = barracks.m_SizeZ;
        barracks.m_Commands.push_back({ KLS_CommandType::Train, "Train Soldier", "Train a soldier", "",{}, "", "Soldier" });
        m_Registry.Register<KLS_BuildingDef>("Barracks", barracks);

        // --- Lumber Mill (wood drop-off) ---
        KLS_BuildingDef lumberMill;
        lumberMill.m_SizeX = 3; lumberMill.m_SizeZ = 3; lumberMill.m_MaxHealth = 600;
        lumberMill.m_FootprintCellsX = 3; lumberMill.m_FootprintCellsZ = 3;
        lumberMill.m_MeshPath = "Meshes/hut5.obj"; lumberMill.m_ModelScale = glm::vec3(0.1f, 0.1f, 0.1f);
        lumberMill.m_BuildTime = 10.0f;
        lumberMill.m_Cost = { 0, 100, 0 };
        lumberMill.m_AcceptsResources = 0b010;
        m_Registry.Register<KLS_BuildingDef>("LumberMill", lumberMill);

        // --- Gold Mine (gold drop-off) ---
        KLS_BuildingDef goldMine;
        goldMine.m_SizeX = 3; goldMine.m_SizeZ = 3; goldMine.m_MaxHealth = 600;
        goldMine.m_FootprintCellsX = 3; goldMine.m_FootprintCellsZ = 3;
        goldMine.m_MeshPath = "Meshes/hut5.obj"; goldMine.m_ModelScale = glm::vec3(0.1f, 0.1f, 0.1f);
        goldMine.m_BuildTime = 10.0f;
        goldMine.m_Cost = { 0, 100, 0 };
        goldMine.m_AcceptsResources = 0b001;
        m_Registry.Register<KLS_BuildingDef>("GoldMine", goldMine);

        // --- Mill (food drop-off) ---
        KLS_BuildingDef mill;
        mill.m_SizeX = 3; mill.m_SizeZ = 3; mill.m_MaxHealth = 600;
        mill.m_FootprintCellsX = 3; mill.m_FootprintCellsZ = 3;
        mill.m_MeshPath = "Meshes/hut7.obj"; mill.m_ModelScale = glm::vec3(0.1f, 0.1f, 0.1f);
        mill.m_BuildTime = 10.0f;
        mill.m_Cost = { 0, 100, 0 };
        mill.m_AcceptsResources = 0b100;
        m_Registry.Register<KLS_BuildingDef>("Mill", mill);

        // --- Farm (food source — infinite, worked by a gatherer) ---
        KLS_BuildingDef farm;
        farm.m_SizeX = 3; farm.m_SizeZ = 3; farm.m_MaxHealth = 400;
        farm.m_FootprintCellsX = 3; farm.m_FootprintCellsZ = 3;
        farm.m_MeshPath = "Meshes/hut7.obj"; farm.m_ModelScale = glm::vec3(0.1f, 0.1f, 0.1f);
        farm.m_BuildTime = 8.0f;
        farm.m_Cost = { 0, 60, 0 };
        farm.m_AcceptsResources = 0;
        farm.m_ProducesResource = KLS_ResourceType::Food;
        m_Registry.Register<KLS_BuildingDef>("Farm", farm);

        // --- Worker ---
        KLS_UnitDef worker;
        worker.m_MaxHealth = 50;
        worker.m_MoveSpeed = 8.0f;
        worker.m_Radius = 0.4f;
        worker.m_SightRadius = 8.0f;
        worker.m_MeshPath = "Meshes/sphere.obj";
        worker.m_ModelScale = glm::vec3(1.0f, 1.0f, 1.0f);
        worker.m_GatherRate = 1.0f;
        worker.m_CarryCapacity = 3.0f;
        worker.m_MoveProfile = { 1.05f, 5.0f, 1.0f, 5.0f };
        worker.m_BuildTime = 1.0f;
        worker.m_Cost = { 0, 0, 50 };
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
        soldier.m_ModelScale = glm::vec3(1.0f, 1.0f, 1.0f);
        soldier.m_GatherRate = 0.0f;        // soldiers do not gather
        soldier.m_CarryCapacity = 0.0f;
        soldier.m_MoveProfile = { 1.05f, 5.0f, 1.0f, 5.0f };
        soldier.m_BuildTime = 0.5f;
		soldier.m_Cost = { 20, 0, 60 };
		soldier.m_AttackDamage = 10.0f;
		soldier.m_AttackRange = 1.5f;
		soldier.m_AttackRate = 1.0f;
        soldier.m_Commands.push_back({ KLS_CommandType::Move, "Move", "Move to location", "Textures/aoe/move.png",{}, "", "" });
        soldier.m_Commands.push_back({ KLS_CommandType::Stop, "Stop", "Stop all actions", "",{}, "", "" });
        soldier.m_Commands.push_back({ KLS_CommandType::Attack, "Attack", "Attack target", "",{}, "", "" });
        soldier.m_Commands.push_back({ KLS_CommandType::AttackMove, "Attack Move", "Move and engage enemies", "",{}, "", "" });
        soldier.m_Commands.push_back({ KLS_CommandType::Patrol, "Patrol", "Patrol between two points", "",{}, "", "" });
        m_Registry.Register<KLS_UnitDef>("Soldier", soldier);

        // --- Tree ---
        KLS_ResourceDef tree;
        tree.m_ResourceType = KLS_ResourceType::Wood;
        tree.m_MaxAmount = 200;
        tree.m_MeshPath = "Meshes/Trees/tree1.obj";
        tree.m_MeshPaths = {
    "Meshes/Trees/Tree1.obj", "Meshes/Trees/Tree2.obj", "Meshes/Trees/Tree3.obj", "Meshes/Trees/Tree4.obj",
    "Meshes/Trees/Tree5.obj", "Meshes/Trees/Tree6.obj", "Meshes/Trees/Tree7.obj", "Meshes/Trees/Tree8.obj"
        };

        tree.m_ModelScale = glm::vec3(.250f, .250f, .250f);
        tree.m_SizeX = 1;
        tree.m_SizeZ = 1;
        tree.m_FootprintCellsX = 1;
        tree.m_FootprintCellsZ = 1;
		tree.m_ModelPositionOffset = glm::vec3(0.5f, 0.0f, 0.5f);
        m_Registry.Register<KLS_ResourceDef>("Tree", tree);

        // --- Gold Vein (resource node, was "GoldMine") ---
        KLS_ResourceDef gold;
        gold.m_ResourceType = KLS_ResourceType::Gold;
        gold.m_MaxAmount = 1000;
        gold.m_MeshPath = "Meshes/hut5.obj";
        gold.m_ModelScale = glm::vec3(0.1f, 0.1f, 0.1f);
        gold.m_SizeX = 4; gold.m_SizeZ = 4;
        gold.m_FootprintCellsX = gold.m_SizeX; gold.m_FootprintCellsZ = gold.m_SizeZ;
        gold.m_ModelPositionOffset = glm::vec3(0.0f, 0.0f, 1.0f);
        m_Registry.Register<KLS_ResourceDef>("GoldVein", gold);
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

                ApplyModelRenderSettings(val, unit);
                if (val.contains("max_health")) unit.m_MaxHealth = val["max_health"];
                if (val.contains("move_speed")) unit.m_MoveSpeed = val["move_speed"];
                if (val.contains("radius")) unit.m_Radius = val["radius"];
                if (val.contains("sight")) unit.m_SightRadius = val["sight"];
                if (val.contains("gather_rate")) unit.m_GatherRate = val["gather_rate"];
                if (val.contains("carry_capacity")) unit.m_CarryCapacity = val["carry_capacity"];
                if (val.contains("mesh_path")) unit.m_MeshPath = val["mesh_path"].get<std::string>();
                if (val.contains("build_time")) unit.m_BuildTime = val["build_time"];
                if (val.contains("cost_gold")) unit.m_Cost.m_Gold = val["cost_gold"];
                if (val.contains("cost_wood")) unit.m_Cost.m_Wood = val["cost_wood"];
                if (val.contains("cost_food")) unit.m_Cost.m_Food = val["cost_food"];
                if (val.contains("aggro_radius")) unit.m_AggroRadius = val["aggro_radius"];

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

                ApplyModelRenderSettings(val, bld);
                if (val.contains("size_x")) bld.m_SizeX = val["size_x"];
                if (val.contains("size_z")) bld.m_SizeZ = val["size_z"];
                if (val.contains("max_health")) bld.m_MaxHealth = val["max_health"];
                if (val.contains("mesh_path")) bld.m_MeshPath = val["mesh_path"].get<std::string>();
                if (val.contains("build_time")) bld.m_BuildTime = val["build_time"];
                if (val.contains("cost_gold")) bld.m_Cost.m_Gold = val["cost_gold"];
                if (val.contains("cost_wood")) bld.m_Cost.m_Wood = val["cost_wood"];
                if (val.contains("cost_food")) bld.m_Cost.m_Food = val["cost_food"];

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

                ApplyModelRenderSettings(val, res);
                if (val.contains("size_x")) res.m_SizeX = val["size_x"];
                if (val.contains("size_z")) res.m_SizeZ = val["size_z"];
                if (val.contains("max_amount")) res.m_MaxAmount = val["max_amount"];
                if (val.contains("mesh_path")) res.m_MeshPath = val["mesh_path"].get<std::string>();
                if (val.contains("mesh_paths") && val["mesh_paths"].is_array())
                {
                    res.m_MeshPaths.clear();
                    for (const auto& p : val["mesh_paths"])
                        res.m_MeshPaths.push_back(p.get<std::string>());
                }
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

