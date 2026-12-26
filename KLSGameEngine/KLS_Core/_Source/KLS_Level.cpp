#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <utility>

namespace KLS::core
{
    KLS_Level::KLS_Level() 
    {
    }

    KLS_Level::~KLS_Level()
    {
        cleanup();
    }

    bool KLS_Level::activateSystems(std::string& error)
    {
        if (!m_Application) { error = "Level has no application"; return false; }
        KLS_SystemRegistrar registrar;
        if (!registerSystems(registrar, error)) return false;
        if (registrar.empty()) return true;
        if (!std::move(registrar).install(m_Application->getSystemManager(),
            "KLS.Level." + std::to_string(m_Id), error)) return false;
        m_SystemsRegistered = true;
        return true;
    }

    void KLS_Level::deactivateSystems() noexcept
    {
        if (!m_SystemsRegistered || !m_Application) return;
        std::string error;
        if (!m_Application->getSystemManager().installSystems(
            "KLS.Level." + std::to_string(m_Id), {}, {}, {}, error))
            KLS_ERROR("Could not release level systems: {}", error);
        else m_SystemsRegistered = false;
    }

    void KLS_Level::initialize()
    {
    }

	bool KLS_Level::create(KLS_Application* app, int id, std::string name)
	{
        m_Application = app;
        m_Id = id;
        m_Name = std::move(name);
        if (m_IsInitialized) { return true; }
        m_ECSWorld.initialize();
        if (!m_ECSWorld.create()) { KLS_ERROR("Failed to create ECS world for level '{}'", m_Name); return false; }
        m_IsInitialized = true;
        KLS_INFO("level create '{}'", m_Name);
        //createCamera();
        return true;
    }

    bool KLS_Level::cleanup()
    {
        if (m_IsInitialized)
        {
            m_IsInitialized = false;
            if (!m_ECSWorld.cleanup())
            {
                KLS_ERROR("Failed to clean up ECS world for level '{}'", m_Name);
            }
            else
            {
                KLS_TRACE("Cleaned up level '{}'", m_Name);
            }
        }
        m_Application = nullptr;
        return KLS_FAILURE;
    }

    bool KLS_Level::preFrame(const KLS_SystemUpdateContext& context, std::string& error)
    {
        return true;
    }

    bool KLS_Level::frame(const KLS_SystemUpdateContext& context, std::string& error)
    {
        if (!m_ECSWorld.update(context.m_DeltaSeconds))
        {
            error = "ECS world update failed";
            return false;
        }
        return true;
    }

    bool KLS_Level::postFrame(const KLS_SystemUpdateContext& context, std::string& error)
    {
        return true;
    }

    KLS_Entity KLS_Level::createCamera()
    {
        auto* world = getECSWorld();
        if (world == nullptr)
        {
            KLS_ERROR("Cannot create a camera in an uninitialized level");
            return {};
        }
        KLS_Entity cameraEntity = world->createEntity("Camera");
        KLS::core::KLSC_Transform cameraTransform;
        cameraTransform.m_Translation = { 0.0f, 10.0f, 50.0f };
        KLS::core::KLSC_Camera cameraComponent;
        KLS::core::KLSC_CameraControl_FreeMove cameraControl;
        const bool cameraCreated = cameraEntity.isValid() && world->setComponent(cameraEntity, cameraTransform) &&
            world->setComponent(cameraEntity, cameraComponent) && world->setComponent(cameraEntity, cameraControl);
        if (!cameraCreated) { KLS_ERROR("Failed to create camera entity and components"); return {}; }
        KLS_INFO("Created camera entity with Transform, Camera, and CameraControl components");
        return cameraEntity;
    }

    KLS_Entity KLS_Level::getActiveCameraEntity()
    {
        auto* world = getECSWorld();
        if (world == nullptr) return {};
        bool exists = false;
		KLS_Entity activeCameraEntity;
        world->forEach<KLSC_Transform, KLSC_Camera>([&](KLS_Entity entity, KLSC_Transform& transform, KLSC_Camera& camera)
            {
				if (!exists)
				{
					activeCameraEntity = entity;
					exists = true;
				}
            });

		if (!exists) activeCameraEntity = createCamera();
        return activeCameraEntity;
    }

	bool KLS_Level::onEvent(const KLS_Event& event)
	{
		return KLS_EventHandler::onEvent(event);
	}

}
