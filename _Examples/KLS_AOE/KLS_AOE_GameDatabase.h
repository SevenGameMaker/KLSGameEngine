#pragma once

#include "KLS_AOE_DataDefinitions.h"
#include "KLS_AOE_Registry.h"
#include <KLS_Core/_Include/KLS_GameDatabase.h>
#include <string>

namespace KLS::core
{
    class KLS_GameDatabase final : public KLS::core::KLSI_GameDatabase
    {
    public:
        KLS_GameDatabase();
        ~KLS_GameDatabase() override;

        // KLSI_GameDatabase
        bool initialize(KLS::core::KLS_Application& app) override;
        void shutdown() override;

        void LoadFromFile(const std::string& filepath);

        const KLS_UnitDef* GetUnitDef(uint32_t id) const;
        const KLS_BuildingDef* GetBuildingDef(uint32_t id) const;
        const KLS_ResourceDef* GetResourceDef(uint32_t id) const;

        const KLS_UnitDef* GetUnitDefByName(const std::string& name) const;
        const KLS_BuildingDef* GetBuildingDefByName(const std::string& name) const;
        const KLS_ResourceDef* GetResourceDefByName(const std::string& name) const;

        uint32_t HashString(const std::string& str) const;

        KLS_Registry& GetRegistry() { return m_Registry; }
        const KLS_Registry& GetRegistry() const { return m_Registry; }

    private:
        void InitializeDefaults();
        void ResolveAssetPaths(KLS::core::KLS_Application& app);
        void ResolveCommandIcons(KLS::core::KLS_Application& app, std::vector<KLS_CommandDef>& commands);

        KLS_Registry m_Registry;
    };
}