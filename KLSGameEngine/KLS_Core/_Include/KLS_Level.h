#pragma once

#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/_Include/KLS_EventHandler.h>
#include <KLS_Core/_Include/KLS_Event.h>

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace KLS::core
{
    class KLS_Application;

    // A level owns the scene ECS world. The active level is selected and owned by the application.
    class KLS_Level : public KLS_EventHandler
    {
    public:
        //explicit KLS_Level(std::string name = "Default Level");
        KLS_Level();
        virtual ~KLS_Level();
        KLS_Level(const KLS_Level&) = delete;
        KLS_Level& operator=(const KLS_Level&) = delete;
        KLS_Level(KLS_Level&&) = delete;
        KLS_Level& operator=(KLS_Level&&) = delete;

        virtual void initialize();
        virtual bool create(KLS_Application* app, int id, std::string name);
        virtual bool cleanup();

        // Main-thread-only source snapshot. Components need a registered stable reflected name/version and no-throw default construction;
        // loading creates a new base level and leaves output unchanged on failure.
        bool saveToFile(const std::filesystem::path& path, std::string& error) const;
        static bool loadFromFile(KLS_Application* app, int id, const std::filesystem::path& path,
            std::unique_ptr<KLS_Level>& level, std::string& error);

        virtual bool preFrame(const KLS_SystemUpdateContext& context, std::string& error);
        virtual bool frame(const KLS_SystemUpdateContext& context, std::string& error);
        virtual bool postFrame(const KLS_SystemUpdateContext& context, std::string& error);
        virtual void ImGuiPreFrame(const double& elapsedtime) {}

        bool isInitialized() const noexcept { return m_IsInitialized; }

        int getId() const noexcept { return m_Id; }

        std::string_view getName() const noexcept { return m_Name; }
        KLS_ECSWorld* getECSWorld() noexcept { return m_IsInitialized ? &m_ECSWorld : nullptr; }
        const KLS_ECSWorld* getECSWorld() const noexcept { return m_IsInitialized ? &m_ECSWorld : nullptr; }

        // Called after load, when the level world and resources exist. The manager
        // owns the resulting set until this level is deactivated.
        virtual bool registerSystems(KLS_SystemRegistrar&, std::string&) { return true; }

		virtual void load() { /* Load level resources here */ }
		virtual void unload() { /* Unload level resources here */ }

		// the entire camera system is a bit of a hack for now, but it works. The camera entity is created when the level is created, and the active camera entity is set to the first camera entity created. 
        // The active camera entity can be changed by calling setActiveCameraEntity(). 
        // The camera system will use the active camera entity to render the scene.
        // this all seems to be a hack and should be system driven?
        KLS_Entity createCamera();
        KLS_Entity getActiveCameraEntity();
		KLS_Application* getApplication() const noexcept { return m_Application; }

    public:
        // event overrides
		virtual bool onEvent(const KLS_Event& event) override;

    private:
        friend class KLS_LevelManager;
        bool activateSystems(std::string& error);
        void deactivateSystems() noexcept;
        bool m_SystemsRegistered = false;
		KLS_Application* m_Application = nullptr;
        int m_Id = 0;
        std::string m_Name;
        KLS_ECSWorld m_ECSWorld;
        bool m_IsInitialized = false;
    };
}
