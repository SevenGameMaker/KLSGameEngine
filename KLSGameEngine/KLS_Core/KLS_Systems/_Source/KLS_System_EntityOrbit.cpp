#include <KLS_Core/KLS_Systems/_Include/KLS_System_EntityOrbit.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>


namespace KLS
{
    namespace core
    {
            bool KLS_System_EntityOrbit::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
            {
                auto level = getApplication()->getLevelManager()->getActiveLevel();
                KLS_CHECK(level, "No active level", false);
                auto world = level->getECSWorld();
                KLS_CHECK(world, "No ECS world in active level", false);

                struct Pending { KLS_Entity entity; KLSC_Transform transform; KLSC_Orbit orbit; };
                std::vector<Pending> pending;
                world->forEach<KLSC_Transform, KLSC_Orbit>([&](KLS_Entity entity, KLSC_Transform& transform, KLSC_Orbit& orbit)
                    { if (orbit.m_Enabled) pending.push_back({ entity, transform, orbit }); });
                const float dt = static_cast<float>(std::clamp(context.m_DeltaSeconds, 0.0, 0.1));
                for (auto& item : pending)
                {
                    auto& orbit = item.orbit;
                    orbit.m_PhaseRadians += orbit.m_AngularVelocity * dt;
                    if (orbit.m_PhaseRadians > 3.14159265f) orbit.m_PhaseRadians -= 6.28318531f;
                    else if (orbit.m_PhaseRadians < -3.14159265f) orbit.m_PhaseRadians += 6.28318531f;
                    item.transform.m_Translation = { orbit.m_Center[0] + orbit.m_RadiusX * std::cos(orbit.m_PhaseRadians),
                        orbit.m_Center[1] + orbit.m_Height,orbit.m_Center[2] + orbit.m_RadiusZ * std::sin(orbit.m_PhaseRadians) };
                    world->setComponent(item.entity, item.transform);
                    world->setComponent(item.entity, orbit);
                }
                return true;
            }

    } // namespace core
} // namespace KLS
