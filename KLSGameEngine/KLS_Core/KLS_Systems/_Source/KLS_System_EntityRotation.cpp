#include <KLS_Core/KLS_Systems/_Include/KLS_System_EntityRotation.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>


namespace KLS
{
    namespace core
    {
            bool KLS_System_EntityRotation::update(const KLS::core::KLS_SystemUpdateContext& context, std::string&)
            {
                auto level = getApplication()->getLevelManager()->getActiveLevel();
                KLS_CHECK(level, "No active level", false);
                auto world = level->getECSWorld();
                KLS_CHECK(world, "No ECS world in active level", false);

                struct Pending { KLS_Entity entity; KLSC_Transform transform; KLSC_Rotate rotate; };
                std::vector<Pending> pending;
                world->forEach<KLSC_Transform, KLSC_Rotate>([&](KLS_Entity entity, KLSC_Transform& transform, KLSC_Rotate& rotate) { if (rotate.m_Enabled) pending.push_back({ entity, transform, rotate }); });
                const float dt = static_cast<float>(std::clamp(context.m_DeltaSeconds, 0.0, 0.1));
                for (auto& item : pending)
                {
                    const auto& a = item.rotate.m_Axis;
                    const float length = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
                    if (length < 1e-6f || dt <= 0.0f) continue;
                    const float half = item.rotate.m_RadiansPerSecond * dt * 0.5f;
                    const float sn = std::sin(half), cs = std::cos(half);
                    const auto& q = item.transform.m_Rotation;
                    item.transform.m_Rotation = { cs * q[0] + sn * (a[0] * q[3] + a[1] * q[2] - a[2] * q[1]) / length,
                        cs * q[1] + sn * (-a[0] * q[2] + a[1] * q[3] + a[2] * q[0]) / length,
                        cs * q[2] + sn * (a[0] * q[1] - a[1] * q[0] + a[2] * q[3]) / length,
                        cs * q[3] - sn * (a[0] * q[0] + a[1] * q[1] + a[2] * q[2]) / length };
                    world->setComponent(item.entity, item.transform);
                }
                return true;
            }

    } // namespace core
} // namespace KLS
