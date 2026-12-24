#pragma once

#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/_Include/KLS_MeshTypes.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>

#include <array>
#include <cstdint>

namespace KLS::core
{
    inline constexpr std::uint32_t KLS_MAX_SUBMESH_MATERIAL_OVERRIDES = 16;

    struct KLSC_Name final
    {
        char m_Name[128] = {};
    };

    // Backend-neutral scene transform. Rotation is an XYZW quaternion.
    struct KLSC_Transform final
    {
        std::array<float, 3> m_Translation{ 0.0f, 0.0f, 0.0f };
        std::array<float, 4> m_Rotation{ 0.0f, 0.0f, 0.0f, 1.0f };
        std::array<float, 3> m_Scale{ 1.0f, 1.0f, 1.0f };
    };

    // Optional render-only model-space correction. Position and scale offsets are
    // additive; rotation offsets are XYZ Euler radians composed in model space.
    struct KLSC_TransformOffset final
    {
        std::array<float, 3> m_PositionOffset{ 0.0f, 0.0f, 0.0f };
        std::array<float, 3> m_RotationOffset{ 0.0f, 0.0f, 0.0f };
        std::array<float, 3> m_ScaleOffset{ 0.0f, 0.0f, 0.0f };
    };

    // Opt-in constant angular velocity, integrated by a scene rotation system.
    struct KLSC_Rotate final
    {
        std::array<float, 3> m_Axis{ 0.0f, 1.0f, 0.0f };
        float m_RadiansPerSecond = 0.65f;
        std::uint32_t m_Enabled = 1;
    };

    // Horizontal elliptical orbit. The orbit system writes the entity translation from
    // center, radii, height, and phase; angular velocity is expressed in radians/second.
    struct KLSC_Orbit final
    {
        std::array<float, 3> m_Center{ 0.0f, 0.0f, 0.0f };
        float m_RadiusX = 40.0f;
        float m_RadiusZ = 40.0f;
        float m_Height = 57.0f;
        float m_AngularVelocity = 0.35f;
        float m_PhaseRadians = -2.478f;
        std::uint32_t m_Enabled = 1;
    };
    struct KLSC_Camera final
    {
        float m_VerticalFovRadians = 0.785398163f;
        float m_NearPlane = 0.1f;
        float m_FarPlane = 1000.0f;
        std::uint32_t m_Enabled = 1;
    };

    // Platform-neutral input state written by the application and consumed by its camera system.
    struct KLSC_CameraControl_FreeMove final
    {
        enum Input : std::uint32_t
        {
            FORWARD = 1u << 0, BACK = 1u << 1, LEFT = 1u << 2, RIGHT = 1u << 3,
            UP = 1u << 4, DOWN = 1u << 5, FAST = 1u << 6,
            TURN_LEFT = 1u << 7, TURN_RIGHT = 1u << 8, TURN_UP = 1u << 9, TURN_DOWN = 1u << 10
        };
        std::uint32_t m_Enabled = 0;
        std::uint32_t m_InputMask = 0;
        float m_Yaw = 0.0f;
        float m_Pitch = -0.268f;
        float m_MouseDeltaX = 0.0f;
        float m_MouseDeltaY = 0.0f;
        float m_MouseSensitivity = 0.005f;
        float m_MoveSpeed = 60.0f;
        float m_FastMoveSpeed = 180.0f;
    };

    // Platform-neutral input state written by the application and consumed by its camera system.
    struct KLSC_CameraControl_RTS final
    {
        enum Input : std::uint32_t
        {
            FORWARD = 1u << 0, BACK = 1u << 1, LEFT = 1u << 2, RIGHT = 1u << 3,
            FAST = 1u << 6,
            TURN_LEFT = 1u << 7, TURN_RIGHT = 1u << 8
        };

        std::uint32_t m_Enabled = 0;
        std::uint32_t m_InputMask = 0;

        // Orbit anchor — the ground-plane point the camera looks at.
        float m_TargetX = 0.0f;
        float m_TargetY = 0.0f;   // fixed plane height for now; level may overwrite
        float m_TargetZ = 0.0f;

        float m_Yaw = 0.0f;      // radians
        float m_Pitch = -0.5f;     // radians (negative = looking down)
        float m_Distance = 60.0f;  // meters from target to camera

        float m_MinDistance = 15.0f;
        float m_MaxDistance = 160.0f;
        float m_PanSpeed = 40.0f;
        float m_FastFactor = 3.0f;
        float m_ZoomSpeed = 12.0f;
        float m_YawSpeed = 1.6f;
        float m_EdgeScrollMargin = 8.0f;
        float m_EdgeScrollSpeed = 40.0f;
        bool  m_EdgeScrollEnabled = true;
        bool  m_PanWithCursor = true;

        // Per-frame input state (set by level; consumed and zeroed by the system).
        float m_MouseDeltaX = 0.0f;
        float m_MouseDeltaY = 0.0f;
        float m_WheelDelta = 0.0f;
        int   m_CursorX = 0;
        int   m_CursorY = 0;
        int   m_ViewportW = 0;
        int   m_ViewportH = 0;
    };
    // Directional lighting data authored on a scene entity. The entity transform
    // translation is the visual source position; the light aims at this world-space
    // target. The initial renderer path supports one active white directional light.
    struct KLSC_Light final
    {
        std::array<float, 3> m_Target{ 0.0f, 0.0f, 0.0f };
        float m_Intensity = 0.95f;
        std::uint32_t m_Enabled = 1;
    };

    // References a mesh by its persistent authored identity, never by a runtime UUID or GPU pointer.
    struct KLSC_Mesh final
    {
        KLS_AssetId m_MeshAsset;
        KLS_AssetId m_MaterialAsset;
        // Optional POD override table; invalid or missing entries inherit m_MaterialAsset.
        std::array<KLS_AssetId, KLS_MAX_SUBMESH_MATERIAL_OVERRIDES> m_SubMeshMaterials{};
        // Sentinel means render every imported submesh; set an index for explicit selection.
        std::uint32_t m_SubMeshIndex = KLS_MESH_ALL_SUBMESHES;
        std::uint32_t m_LOD = 0;
    };

    // Declarative terrain instance data. A terrain lives on one ECS entity with KLSC_Transform;
    // patch/LOD work is owned by terrain processing systems, never by per-patch entities.
    struct KLSC_Terrain final
    {
        KLS_AssetId m_HeightmapAsset;
        KLS_AssetId m_MaterialAsset;
        float m_WorldSizeX = 256.0f;
        float m_WorldSizeZ = 256.0f;
        float m_HeightScale = 32.0f;
        float m_PatchWorldSize = 64.0f;
        std::uint32_t m_Enabled = 1;
    };

	struct KLSC_EntityScript final
	{
        KLS_UUID m_ScriptAsset;
	};

    // Half-extent of the entity's world-space pick/bounds AABB (metres).
    // Generic — used by KLS_ECSInteraction::PickEntityFromRay.
    struct KLSC_PickBounds final
    {
        std::array<float, 3> m_HalfExtent{ 0.5f, 0.5f, 0.5f };
    };

    struct KLSC_Selectable
    {
        uint8_t m_Reserved = 0;
    };

#define KLS_ECS_REFLECTION_BEGIN(ComponentType) \
    template<> struct KLS_ECSComponentReflection<ComponentType> { \
        static constexpr std::string_view name() noexcept { return #ComponentType; } \
        static constexpr std::uint32_t version() noexcept { return 1; } \
        static std::span<const KLS_ECSFieldDescriptor> fields() noexcept { \
            using ReflectedType = ComponentType; \
            static constexpr KLS_ECSFieldDescriptor descriptors[] = {
#define KLS_ECS_REFLECT_F32(Field, Count) { #Field, KLS_ECSFieldKind::Float32, offsetof(ReflectedType, Field), Count }
#define KLS_ECS_REFLECT_NORMALIZED_F32(Field, Count) { #Field, KLS_ECSFieldKind::Float32, offsetof(ReflectedType, Field), Count, true }
#define KLS_ECS_REFLECT_U32(Field) { #Field, KLS_ECSFieldKind::UInt32, offsetof(ReflectedType, Field), 1 }
#define KLS_ECS_REFLECT_U64(Field) { #Field, KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, Field), 1 }
#define KLS_ECS_REFLECTION_END() \
            }; return descriptors; } };

    KLS_ECS_REFLECTION_BEGIN(KLSC_Transform)
        KLS_ECS_REFLECT_F32(m_Translation, 3), KLS_ECS_REFLECT_NORMALIZED_F32(m_Rotation, 4), KLS_ECS_REFLECT_F32(m_Scale, 3)
    KLS_ECS_REFLECTION_END()

    KLS_ECS_REFLECTION_BEGIN(KLSC_Terrain)
        { "m_HeightmapAsset.High", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_HeightmapAsset) + offsetof(KLS_AssetId, m_High), 1 },
        { "m_HeightmapAsset.Low", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_HeightmapAsset) + offsetof(KLS_AssetId, m_Low), 1 },
        { "m_MaterialAsset.High", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_MaterialAsset) + offsetof(KLS_AssetId, m_High), 1 },
        { "m_MaterialAsset.Low", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_MaterialAsset) + offsetof(KLS_AssetId, m_Low), 1 },
        KLS_ECS_REFLECT_F32(m_WorldSizeX, 1), KLS_ECS_REFLECT_F32(m_WorldSizeZ, 1),
        KLS_ECS_REFLECT_F32(m_HeightScale, 1), KLS_ECS_REFLECT_F32(m_PatchWorldSize, 1),
        KLS_ECS_REFLECT_U32(m_Enabled)
    KLS_ECS_REFLECTION_END()

    KLS_ECS_REFLECTION_BEGIN(KLSC_Rotate)
        KLS_ECS_REFLECT_F32(m_Axis, 3), KLS_ECS_REFLECT_F32(m_RadiansPerSecond, 1), KLS_ECS_REFLECT_U32(m_Enabled)
    KLS_ECS_REFLECTION_END()

    KLS_ECS_REFLECTION_BEGIN(KLSC_Orbit)
        KLS_ECS_REFLECT_F32(m_Center, 3), KLS_ECS_REFLECT_F32(m_RadiusX, 1), KLS_ECS_REFLECT_F32(m_RadiusZ, 1),
        KLS_ECS_REFLECT_F32(m_Height, 1), KLS_ECS_REFLECT_F32(m_AngularVelocity, 1),
        KLS_ECS_REFLECT_F32(m_PhaseRadians, 1), KLS_ECS_REFLECT_U32(m_Enabled)
    KLS_ECS_REFLECTION_END()

    KLS_ECS_REFLECTION_BEGIN(KLSC_Camera)
        KLS_ECS_REFLECT_F32(m_VerticalFovRadians, 1), KLS_ECS_REFLECT_F32(m_NearPlane, 1),
        KLS_ECS_REFLECT_F32(m_FarPlane, 1), KLS_ECS_REFLECT_U32(m_Enabled)
    KLS_ECS_REFLECTION_END()

    KLS_ECS_REFLECTION_BEGIN(KLSC_CameraControl_FreeMove)
        KLS_ECS_REFLECT_U32(m_Enabled),
        { "m_InputMask", KLS_ECSFieldKind::UInt32, offsetof(ReflectedType, m_InputMask), 1, false, true, false },
        KLS_ECS_REFLECT_F32(m_Yaw, 1),
        KLS_ECS_REFLECT_F32(m_Pitch, 1), KLS_ECS_REFLECT_F32(m_MouseSensitivity, 1),
        KLS_ECS_REFLECT_F32(m_MoveSpeed, 1), KLS_ECS_REFLECT_F32(m_FastMoveSpeed, 1)
    KLS_ECS_REFLECTION_END()

        KLS_ECS_REFLECTION_BEGIN(KLSC_CameraControl_RTS)
        KLS_ECS_REFLECT_U32(m_Enabled),
    { "m_InputMask", KLS_ECSFieldKind::UInt32, offsetof(ReflectedType, m_InputMask), 1, false, true, false },

        // Orbit anchor (ground target)
        KLS_ECS_REFLECT_F32(m_TargetX, 1),
        KLS_ECS_REFLECT_F32(m_TargetY, 1),
        KLS_ECS_REFLECT_F32(m_TargetZ, 1),

        // Camera orbit
        KLS_ECS_REFLECT_F32(m_Yaw, 1),
        KLS_ECS_REFLECT_F32(m_Pitch, 1),
        KLS_ECS_REFLECT_F32(m_Distance, 1),
        KLS_ECS_REFLECT_F32(m_MinDistance, 1),
        KLS_ECS_REFLECT_F32(m_MaxDistance, 1),

        // Speeds / tuning
        KLS_ECS_REFLECT_F32(m_PanSpeed, 1),
        KLS_ECS_REFLECT_F32(m_FastFactor, 1),
        KLS_ECS_REFLECT_F32(m_ZoomSpeed, 1),
        KLS_ECS_REFLECT_F32(m_YawSpeed, 1),
        KLS_ECS_REFLECT_F32(m_EdgeScrollMargin, 1),
        KLS_ECS_REFLECT_F32(m_EdgeScrollSpeed, 1),

        // Booleans — stored as UInt32 in the struct? No: they're bool. Reflect as UInt32 or as a 1-byte field?
        // The reflection API has U32/F32/U64 kinds only — bool fields can be reflected as UInt32 by
        // making them uint32_t, or skipped. Simplest: skip them from reflection (not needed for editor tweaking),
        // OR change the struct to store them as uint32_t.
        // Recommended: change the struct bools to uint32_t so they reflect cleanly.

        // Per-frame input scratch — not reflected (runtime-only, editor doesn't need to see them)
        // m_MouseDeltaX, m_MouseDeltaY, m_WheelDelta, m_CursorX/Y, m_ViewportW/H — intentionally omitted.
        KLS_ECS_REFLECTION_END()

    KLS_ECS_REFLECTION_BEGIN(KLSC_Light)
        KLS_ECS_REFLECT_F32(m_Target, 3), KLS_ECS_REFLECT_F32(m_Intensity, 1), KLS_ECS_REFLECT_U32(m_Enabled)
    KLS_ECS_REFLECTION_END()

    KLS_ECS_REFLECTION_BEGIN(KLSC_Mesh)
        { "m_MeshAsset.High", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_MeshAsset) + offsetof(KLS_AssetId, m_High), 1 },
        { "m_MeshAsset.Low", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_MeshAsset) + offsetof(KLS_AssetId, m_Low), 1 },
        { "m_MaterialAsset.High", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_MaterialAsset) + offsetof(KLS_AssetId, m_High), 1 },
        { "m_MaterialAsset.Low", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_MaterialAsset) + offsetof(KLS_AssetId, m_Low), 1 },
        { "m_SubMeshMaterials", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_SubMeshMaterials), KLS_MAX_SUBMESH_MATERIAL_OVERRIDES * 2, false, false },
        KLS_ECS_REFLECT_U32(m_SubMeshIndex), KLS_ECS_REFLECT_U32(m_LOD)
    KLS_ECS_REFLECTION_END()

    KLS_ECS_REFLECTION_BEGIN(KLSC_EntityScript)
        { "m_ScriptAsset", KLS_ECSFieldKind::UInt64, offsetof(ReflectedType, m_ScriptAsset) + offsetof(KLS_UUID, m_UUID), 1 }
    KLS_ECS_REFLECTION_END()

     KLS_ECS_REFLECTION_BEGIN(KLSC_PickBounds)
        KLS_ECS_REFLECT_F32(m_HalfExtent, 3)
     KLS_ECS_REFLECTION_END()

 #undef KLS_ECS_REFLECTION_BEGIN
#undef KLS_ECS_REFLECT_F32
#undef KLS_ECS_REFLECT_NORMALIZED_F32
#undef KLS_ECS_REFLECT_U32
#undef KLS_ECS_REFLECT_U64
#undef KLS_ECS_REFLECTION_END
}


