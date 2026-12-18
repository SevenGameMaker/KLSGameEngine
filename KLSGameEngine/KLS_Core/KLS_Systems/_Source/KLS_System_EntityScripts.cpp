#include <KLS_Core/KLS_Systems/_Include/KLS_System_EntityScripts.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Script_CPU.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>

namespace KLS
{
    namespace core
    {
        bool KLS_System_EntityScripts::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
        {
            auto level = getApplication()->getLevelManager()->getActiveLevel();
            KLS_CHECK(level, "No active level", false);
            auto world = level->getECSWorld();
            KLS_CHECK(world, "No ECS world in active level", false);
			auto assetManager = getApplication()->getAssetManager();

            const float dt = static_cast<float>(std::clamp(context.m_DeltaSeconds, 0.0, 0.1));

            struct Pending { KLS_Entity entity; KLSC_EntityScript script; };
            std::vector<Pending> pending;

            // which entities to act on
            world->forEach<KLSC_EntityScript>([&](KLS_Entity entity, KLSC_EntityScript& script) { pending.push_back({ entity, script }); });

            for (auto& item : pending)
            {
                // get the script from the assetmanager
                auto scriptAsset = assetManager->getScript(item.script.m_ScriptAsset);
                if (!scriptAsset) { KLS_ERROR("Script asset not found: "); continue; }
                scriptAsset->execute(world, item.entity, dt);
            }

            return true;
        }

    } // namespace core
} // namespace KLS
