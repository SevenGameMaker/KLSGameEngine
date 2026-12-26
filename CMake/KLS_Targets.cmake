include_guard(GLOBAL)

set(KLS_ENGINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/KLSGameEngine")
set(KLS_EXAMPLES_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/_Examples")

# -----------------------------------------------------------------------------
# Engine source list
# Add new engine .cpp/.c files here. Keep this list explicit; do not use GLOB.
# -----------------------------------------------------------------------------

set(KLS_ENGINE_SOURCES
    # Dear ImGui implementation compiled into the engine.
    "${KLS_EXTERNALS_ROOT}/imgui/imgui/backends/imgui_impl_vulkan.cpp"
    "${KLS_EXTERNALS_ROOT}/imgui/imgui/backends/imgui_impl_win32.cpp"
    "${KLS_EXTERNALS_ROOT}/imgui/imgui/imgui.cpp"
    "${KLS_EXTERNALS_ROOT}/imgui/imgui/imgui_demo.cpp"
    "${KLS_EXTERNALS_ROOT}/imgui/imgui/imgui_draw.cpp"
    "${KLS_EXTERNALS_ROOT}/imgui/imgui/imgui_tables.cpp"
    "${KLS_EXTERNALS_ROOT}/imgui/imgui/imgui_widgets.cpp"

    # Asset manager.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Asset.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_AssetLoader_MeshCPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_AssetLoader_TextureCPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_AssetLoader_ShaderCPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Shader_CPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Material_CPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Script_CPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Material_GPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_AssetLoader_MaterialCPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Shader_GPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_ShaderCompiler_DXC.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_ShaderGPUBuilder.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_MaterialGPUBuilder.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_AssetManager.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_DerivedAssetManager.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_MeshGPUBuilder.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Mesh_CPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Mesh_GPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_TextureGPUBuilder.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Texture_CPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_AssetManager/_Source/KLS_Texture_GPU.cpp"

    # Editor.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Editor/_Source/KLS_Editor.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Editor/_Source/KLS_Editor_Assets.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Editor/_Source/KLS_Editor_Components.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Editor/_Source/KLS_Editor_Events.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Editor/_Source/KLS_Editor_LevelInfo.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Editor/_Source/KLS_Editor_Main.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Editor/_Source/KLS_Editor_SceneHierarchy.cpp"

    # Dear ImGui Node Editor implementation.
    "${KLS_EXT_NODE_EDITOR}/crude_json.cpp"
    "${KLS_EXT_NODE_EDITOR}/imgui_canvas.cpp"
    "${KLS_EXT_NODE_EDITOR}/imgui_node_editor.cpp"
    "${KLS_EXT_NODE_EDITOR}/imgui_node_editor_api.cpp"

    # Engine ImGui wrappers.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ImGui/_Source/KLS_ImGui.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ImGui/_Source/KLS_ImGuiDrawPacket.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ImGui/_Source/KLS_ImGuiDrawPacketSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ImGui/_Source/KLS_ImGuiInput.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ImGui/_Source/KLS_ImGuiRenderer.cpp"

    # Map2D.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_BVH.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_Grid.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_Modification.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_Navigation.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_Occupancy.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_Perlin.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_Persistence.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_PlacementQuery.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_Region.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_RegionManager.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_RNG.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_SpatialIndex.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_StaticSpatialIndex.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_Terrain.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Map2D/_Source/KLS_TerrainMeshBuilder.cpp"

    # Systems.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Systems/_Source/KLS_System_CameraControl_FreeMove.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Systems/_Source/KLS_System_CameraControl_RTS.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Systems/_Source/KLS_System_CameraView.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Systems/_Source/KLS_System_EntityOrbit.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Systems/_Source/KLS_System_EntityRotation.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Systems/_Source/KLS_System_EntityScripts.cpp"

    # Core.
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Application_Create.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_EventHandler.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_GameData.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Project.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_LevelPersistence.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Application_Events.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Application_Render.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_LevelManager.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_String.cpp"

    # Renderer.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_DebugBoundsPreparationSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_PipelineVariantCache.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_EntityRenderDataSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_MeshBoundsResolveSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_MeshAssetResolveSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_MeshVisibilitySystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_MeshDrawGroupingSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_MeshPipelineSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_MaterialAssetResolveSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_MeshRenderer.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_TerrainSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Renderer/_Source/KLS_TerrainRenderer.cpp"

    # Vulkan driver and frame graph.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Driver_Vulkan.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Driver_Vulkan_Buffer.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Driver_Vulkan_Core.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Driver_Vulkan_MeshPipeline.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Driver_Vulkan_Mesh.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Driver_Vulkan_Texture.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Mesh_Vulkan_GPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Texture_Vulkan_GPU.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/_Source/KLS_Driver.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/_Source/KLS_FrameGraph.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Driver/_Source/KLS_FrameGraph_ClearPass.cpp"

    # Win64 platform.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Platform/KLS_Platform_Win64/_Source/KLS_JobSystem_Win64.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Platform/KLS_Platform_Win64/_Source/KLS_Timer_Win64.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Platform/KLS_Platform_Win64/_Source/KLS_Window_Win64.cpp"

    # ECS.
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ECS/_Source/KLS_ECS_Interaction.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ECS/_Source/KLS_ECS_WorldQuery.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ECS/_Source/KLS_ECS.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ECS/KLS_ECS_Flecs/_Source/KLS_ECS_Flecs.cpp"

    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Diagnostics/_Source/KLS_Diagnostics.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Diagnostics/_Source/KLS_DiagnosticGraphLayout.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_Diagnostics/_Source/KLS_DiagnosticsImGui.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/KLS_ImGui/_Source/KLS_DiagnosticsGraphImGui.cpp"

    # Remaining core.
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Application.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Level.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_SystemManager.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_JobSystem.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Logger.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Timer.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_UUID.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_Window.cpp"
    "${KLS_ENGINE_ROOT}/KLS_Core/_Source/KLS_WindowManager.cpp"

    # SPIRV-Reflect is compiled as C, not C++.
    "${KLS_ENGINE_ROOT}/_External/SPIRV-Reflect/spirv_reflect.c"
)

add_library(KLSGameEngine STATIC ${KLS_ENGINE_SOURCES})
add_library(KLS::GameEngine ALIAS KLSGameEngine)

set_target_properties(KLSGameEngine PROPERTIES
    OUTPUT_NAME_DEBUG "KLSGameEngine_debug"
    OUTPUT_NAME_RELEASE "KLSGameEngine"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lib"
)

# Only engine-owned public include directories belong here.
# External include directories are supplied by their dependency targets below.
target_include_directories(KLSGameEngine
    PUBLIC
        "${KLS_ENGINE_ROOT}"
        "${KLS_ENGINE_ROOT}/_External/SPIRV-Reflect/include"
)

target_link_libraries(KLSGameEngine
    PUBLIC
        KLS_BuildOptions

        External::Nlohmann
        External::ImGui
        External::ImGuiNodeEditor
        External::Flecs
        External::FlecsLibrary
        External::MeshOptimizerHeaders
        External::AssimpHeaders
        External::EFSWHeaders
        External::STB
        External::GLM
        External::SPDLOG
        External::MagicEnum
        External::DDSDecoders

        External::MeshOptimizer
        External::Assimp
        External::EFSW

        Vulkan::Vulkan

        user32
        gdi32
        shell32
        ole32
        ws2_32
)

# Compile SPIRV-Reflect as C17 with warnings disabled, matching the .vcxproj.
set_source_files_properties(
    "${KLS_ENGINE_ROOT}/_External/SPIRV-Reflect/spirv_reflect.c"
    PROPERTIES
        LANGUAGE C
        COMPILE_OPTIONS "/W0"
)

# -----------------------------------------------------------------------------
# Example applications
# -----------------------------------------------------------------------------

function(kls_configure_example target)
    target_link_libraries(${target} PRIVATE KLS::GameEngine)

    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${KLS_EXAMPLES_BIN_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${KLS_EXAMPLES_BIN_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${KLS_EXAMPLES_BIN_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${KLS_EXAMPLES_BIN_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${KLS_EXAMPLES_BIN_DIR}"
        VS_DEBUGGER_WORKING_DIRECTORY "${KLS_EXAMPLES_BIN_DIR}"
    )
endfunction()

function(kls_add_asset_copy target source_file destination_relative)
    get_filename_component(
        _destination_dir
        "${KLS_EXAMPLES_BIN_DIR}/${destination_relative}"
        DIRECTORY
    )

    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${_destination_dir}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${source_file}"
            "${KLS_EXAMPLES_BIN_DIR}/${destination_relative}"
        VERBATIM
    )
endfunction()

# -----------------------------------------------------------------------------
# 001_HelloWorld
# -----------------------------------------------------------------------------

set(KLS_HELLOWORLD_SOURCES
    "${KLS_EXAMPLES_ROOT}/001_HelloWorld/001_HelloWorld.cpp"
    "${KLS_EXAMPLES_ROOT}/001_HelloWorld/HelloWorldFrameCounterSystem.cpp"
    "${KLS_EXAMPLES_ROOT}/001_HelloWorld/myApp.cpp"
    "${KLS_EXAMPLES_ROOT}/001_HelloWorld/myLevel.cpp"
)

add_executable(001_HelloWorld EXCLUDE_FROM_ALL
    ${KLS_HELLOWORLD_SOURCES}
)

kls_configure_example(001_HelloWorld)

set_target_properties(001_HelloWorld PROPERTIES
    OUTPUT_NAME_DEBUG "001_HelloWorld_debug"
    OUTPUT_NAME_RELEASE "001_HelloWorld"
)

foreach(shader_file IN ITEMS ImGui.hlsl ImGui.kshader)
    kls_add_asset_copy(001_HelloWorld
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Shaders/ImGui/${shader_file}"
        "Assets/Shaders/ImGui/${shader_file}")
endforeach()

foreach(shader_file IN ITEMS DebugBounds.hlsl DebugBounds.kshader DebugBounds.kshader.klsmeta)
    kls_add_asset_copy(001_HelloWorld
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Shaders/DebugBounds/${shader_file}"
        "Assets/Shaders/DebugBounds/${shader_file}")
endforeach()

kls_add_asset_copy(001_HelloWorld
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Shaders/Terrain/Terrain.hlsl"
    "Assets/Shaders/Terrain/Terrain.hlsl"
)

kls_add_asset_copy(001_HelloWorld
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Shaders/Terrain/Terrain.kshader"
    "Assets/Shaders/Terrain/Terrain.kshader"
)

kls_add_asset_copy(001_HelloWorld
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Shaders/Terrain/Terrain.kshader.klsmeta"
    "Assets/Shaders/Terrain/Terrain.kshader.klsmeta"
)

# -----------------------------------------------------------------------------
# KLS_AOE
# KLS_AOEApp.cpp is x64-only in the original project; this build is x64-only.
# -----------------------------------------------------------------------------

set(KLS_AOE_SOURCES
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOEApp.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_SystemsPanel.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandDispatchSystem.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandPingSystem.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_UnitUpdateSystem.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_ProductionSystem.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_EntityCleanupSystem.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_ViewportSystem.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Attack.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_AttackMove.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Build.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Gather.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Idle.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Move.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Patrol.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Production.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_StateMachine.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Stop.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Sweep.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_CommandSystem_Train.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_Formation.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_GameDatabase.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_GameDebugOverlay.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_GameHud.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_Interaction.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_PlayerManager.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_AOE_WorldQuery.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/KLS_PerformanceTest.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/Level_Game.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/Level_Game_Creation.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/Level_Game_Events.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/Level_MainMenu.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/Level_Test_Foundation.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/test1.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/test2.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/test3.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/test4.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/test5.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_AOE/test6.cpp"
)

add_executable(KLS_AOE ${KLS_AOE_SOURCES})
kls_configure_example(KLS_AOE)

set_target_properties(KLS_AOE PROPERTIES
    OUTPUT_NAME_DEBUG "KLS_AOE_debug"
    OUTPUT_NAME_RELEASE "KLS_AOE"
)

kls_add_asset_copy(KLS_AOE
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Shaders/ImGui/ImGui.hlsl"
    "Assets/Shaders/ImGui/ImGui.hlsl"
)

kls_add_asset_copy(KLS_AOE
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Shaders/ImGui/ImGui.kshader"
    "Assets/Shaders/ImGui/ImGui.kshader"
)

# -----------------------------------------------------------------------------
# KLS_CoreValidation
# -----------------------------------------------------------------------------

set(KLS_COREVALIDATION_SOURCES
    "${KLS_EXAMPLES_ROOT}/KLS_CoreValidation/KLS_CoreValidation.cpp"
)

add_executable(KLS_CoreValidation EXCLUDE_FROM_ALL
    ${KLS_COREVALIDATION_SOURCES}
)

kls_configure_example(KLS_CoreValidation)

set_target_properties(KLS_CoreValidation PROPERTIES
    OUTPUT_NAME_DEBUG "KLS_CoreValidation_debug"
    OUTPUT_NAME_RELEASE "KLS_CoreValidation"
)

# -----------------------------------------------------------------------------
# KLS_EditorMFC
# Dynamic MFC, Windows subsystem, resources, and a precompiled header.
# -----------------------------------------------------------------------------

set(KLS_EDITORMFC_SOURCES
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/ClassView.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/FileView.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/myApplication.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/KLS_EditorMFC.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/KLS_EditorMFCDoc.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/KLS_EditorMFCView.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/MainFrm.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/myLevel.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/OutputWnd.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/pch.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/PropertiesWnd.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/ViewTree.cpp"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/KLSEditorMFC.rc"
)

add_executable(KLS_EditorMFC EXCLUDE_FROM_ALL WIN32
    ${KLS_EDITORMFC_SOURCES}
)

set_property(TARGET KLS_EditorMFC PROPERTY MFC_FLAG 2)

kls_configure_example(KLS_EditorMFC)

target_compile_definitions(KLS_EditorMFC PRIVATE
    _AFXDLL
)

set_target_properties(KLS_EditorMFC PROPERTIES
    OUTPUT_NAME_DEBUG "KLS_EditorMFC_debug"
    OUTPUT_NAME_RELEASE "KLS_EditorMFC"
)

target_include_directories(KLS_EditorMFC PRIVATE
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC"
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/res"
)

target_precompile_headers(KLS_EditorMFC PRIVATE
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/pch.h"
)

set_source_files_properties(
    "${KLS_EXAMPLES_ROOT}/KLS_EditorMFC/pch.cpp"
    PROPERTIES SKIP_PRECOMPILE_HEADERS ON
)
