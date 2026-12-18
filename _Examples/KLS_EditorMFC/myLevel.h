#pragma once

#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>

        // A level owns the scene ECS world. The active level is selected and owned by the application.
        class myLevel : public KLS::core::KLS_Level
        {
        private:
            KLS::core::KLS_Map2D* m_Map = nullptr;
            KLS::core::KLS_AssetId m_RuntimeScriptAssetId{};
        public:
            myLevel();
            virtual ~myLevel();
            myLevel(const myLevel&) = delete;
            myLevel& operator=(const myLevel&) = delete;
            myLevel(myLevel&&) = delete;
            myLevel& operator=(myLevel&&) = delete;

            virtual void initialize();
			virtual bool create(KLS::core::KLS_Application* app, int id, std::string name);
            virtual bool cleanup();
			virtual bool frame(const KLS::core::KLS_SystemUpdateContext& context, std::string& error);

			KLS::core::KLS_Map2D* getMap() { return m_Map; }
            bool createEntities();
            bool createStack();
        };

