#pragma once

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>

namespace KLS
{
    namespace core
    {
        class KLS_Application;

        // Engine-side interface for the game's content database.
        // The engine only ever talks to this interface — it never sees game concepts
        // (units, buildings, resources, commands). The game implements this interface,
        // hands ownership to the app via setGameDatabase(), and the app calls the
        // lifecycle methods at the right moments.
        class KLSI_GameDatabase
        {
        public:
            virtual ~KLSI_GameDatabase() = default;

            // Called by the engine at the end of KLS_Application::postCreate(),
            // after the AssetManager is ready and before the first frame.
            // The implementation should load definitions and resolve any asset
            // paths to KLS_AssetId via app.getAssetManager().
            virtual bool initialize(KLS_Application& app) = 0;

            // Called by the engine at the start of KLS_Application::cleanup(),
            // before the AssetManager is torn down.
            virtual void shutdown() = 0;
        };
    }
}