include_guard(GLOBAL)

set(KLS_LIBS_ROOT "${KLS_EXTERNALS_ROOT}/_Libs")
set(KLS_LIBS_DEBUG_DIR "${KLS_LIBS_ROOT}/Debug")
set(KLS_LIBS_RELEASE_DIR "${KLS_LIBS_ROOT}/Release")

function(kls_require_directory path description)
    if(NOT IS_DIRECTORY "${path}")
        message(FATAL_ERROR
            "Missing ${description}: ${path}\n"
            "Set KLS_EXTERNALS_ROOT to the correct _Externals directory."
        )
    endif()
endfunction()

function(kls_require_file path description)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR
            "Missing ${description}: ${path}\n"
            "Check the contents of _Externals/_Libs and your dependency installation."
        )
    endif()
endfunction()

# External source/header locations. These are deliberately explicit; no
# dependency is downloaded, installed, or updated by CMake.
set(KLS_EXT_NLOHMANN "${KLS_EXTERNALS_ROOT}/nlohmann")
set(KLS_EXT_IMGUI "${KLS_EXTERNALS_ROOT}/imgui/imgui")
set(KLS_EXT_NODE_EDITOR "${KLS_EXTERNALS_ROOT}/ImGui-Node-editor/imgui-node-editor-master" CACHE PATH
    "Dear ImGui Node Editor source directory")
set(KLS_EXT_FLECS "${KLS_EXTERNALS_ROOT}/flecs/flecs-master/include")
set(KLS_EXT_MESHOPTIMIZER "${KLS_EXTERNALS_ROOT}/meshoptimizer/src")
set(KLS_EXT_ASSIMP "${KLS_EXTERNALS_ROOT}/assimp-master/include")
set(KLS_EXT_DDS "${KLS_EXTERNALS_ROOT}/dds-decoders")
set(KLS_EXT_EFSW "${KLS_EXTERNALS_ROOT}/esfw/efsw-master/include")
set(KLS_EXT_STB "${KLS_EXTERNALS_ROOT}/stb/stb")
set(KLS_EXT_GLM "${KLS_EXTERNALS_ROOT}/glm/glm-master")
set(KLS_EXT_SPDLOG "${KLS_EXTERNALS_ROOT}/spdlog/include")
set(KLS_EXT_MAGIC_ENUM "${KLS_EXTERNALS_ROOT}/magic_enum-master/include")

foreach(_dir IN ITEMS
        "${KLS_EXT_NLOHMANN}"
        "${KLS_EXT_IMGUI}"
        "${KLS_EXT_FLECS}"
        "${KLS_EXT_MESHOPTIMIZER}"
        "${KLS_EXT_ASSIMP}"
        "${KLS_EXT_DDS}"
        "${KLS_EXT_EFSW}"
        "${KLS_EXT_STB}"
        "${KLS_EXT_GLM}"
        "${KLS_EXT_SPDLOG}"
        "${KLS_EXT_MAGIC_ENUM}"
        "${KLS_LIBS_DEBUG_DIR}"
        "${KLS_LIBS_RELEASE_DIR}")
    kls_require_directory("${_dir}" "external dependency directory")
endforeach()

# Vulkan SDK.
find_package(Vulkan REQUIRED)

# -----------------------------------------------------------------------------
# Header-only dependencies
# -----------------------------------------------------------------------------

add_library(External_Nlohmann INTERFACE)
target_include_directories(External_Nlohmann SYSTEM INTERFACE
    "${KLS_EXT_NLOHMANN}"
)
add_library(External::Nlohmann ALIAS External_Nlohmann)

add_library(External_GLM INTERFACE)
target_include_directories(External_GLM SYSTEM INTERFACE
    "${KLS_EXT_GLM}"
)
add_library(External::GLM ALIAS External_GLM)

add_library(External_STB INTERFACE)
target_include_directories(External_STB SYSTEM INTERFACE
    "${KLS_EXT_STB}"
)
add_library(External::STB ALIAS External_STB)

add_library(External_SPDLOG INTERFACE)
target_include_directories(External_SPDLOG SYSTEM INTERFACE
    "${KLS_EXT_SPDLOG}"
)
add_library(External::SPDLOG ALIAS External_SPDLOG)

add_library(External_MagicEnum INTERFACE)
target_include_directories(External_MagicEnum SYSTEM INTERFACE
    "${KLS_EXT_MAGIC_ENUM}"
)
add_library(External::MagicEnum ALIAS External_MagicEnum)

add_library(External_DDSDecoders INTERFACE)
target_include_directories(External_DDSDecoders SYSTEM INTERFACE
    "${KLS_EXT_DDS}"
)
add_library(External::DDSDecoders ALIAS External_DDSDecoders)

add_library(External_ImGui INTERFACE)
target_include_directories(External_ImGui SYSTEM INTERFACE
    "${KLS_EXT_IMGUI}"
)
add_library(External::ImGui ALIAS External_ImGui)

kls_require_file("${KLS_EXT_NODE_EDITOR}/imgui_node_editor.h" "Dear ImGui Node Editor header")
add_library(External_ImGuiNodeEditor INTERFACE)
target_include_directories(External_ImGuiNodeEditor SYSTEM INTERFACE "${KLS_EXT_NODE_EDITOR}")
add_library(External::ImGuiNodeEditor ALIAS External_ImGuiNodeEditor)

add_library(External_Flecs INTERFACE)
target_include_directories(External_Flecs SYSTEM INTERFACE
    "${KLS_EXT_FLECS}"
)
add_library(External::Flecs ALIAS External_Flecs)

add_library(External_Assimp INTERFACE)
target_include_directories(External_Assimp SYSTEM INTERFACE
    "${KLS_EXT_ASSIMP}"
)
add_library(External::AssimpHeaders ALIAS External_Assimp)

add_library(External_EFSW INTERFACE)
target_include_directories(External_EFSW SYSTEM INTERFACE
    "${KLS_EXT_EFSW}"
)
add_library(External::EFSWHeaders ALIAS External_EFSW)

add_library(External_MeshOptimizer INTERFACE)
target_include_directories(External_MeshOptimizer SYSTEM INTERFACE
    "${KLS_EXT_MESHOPTIMIZER}"
)
add_library(External::MeshOptimizerHeaders ALIAS External_MeshOptimizer)

# -----------------------------------------------------------------------------
# Precompiled libraries
# Debug and Release names match the existing VS projects.
# -----------------------------------------------------------------------------

function(kls_add_imported_library target debug_name release_name)
    set(_debug_file "${KLS_LIBS_DEBUG_DIR}/${debug_name}")
    set(_release_file "${KLS_LIBS_RELEASE_DIR}/${release_name}")

    kls_require_file("${_debug_file}" "Debug library ${debug_name}")
    kls_require_file("${_release_file}" "Release library ${release_name}")

    add_library(${target} UNKNOWN IMPORTED GLOBAL)

    set_target_properties(${target} PROPERTIES
        IMPORTED_CONFIGURATIONS "DEBUG;RELEASE"
        IMPORTED_LOCATION_DEBUG "${_debug_file}"
        IMPORTED_LOCATION_RELEASE "${_release_file}"
        MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release
        MAP_IMPORTED_CONFIG_MINSIZEREL Release
    )
endfunction()

kls_add_imported_library(External_AssimpLibrary
    "assimp-vc145-mtd.lib"
    "assimp-vc145-mt.lib"
)
add_library(External::Assimp ALIAS External_AssimpLibrary)

kls_add_imported_library(External_EFSWLibrary
    "efsw-static.lib"
    "efsw-static.lib"
)
add_library(External::EFSW ALIAS External_EFSWLibrary)

kls_add_imported_library(External_MeshOptimizerLibrary
    "meshoptimizer.lib"
    "meshoptimizer.lib"
)
add_library(External::MeshOptimizer ALIAS External_MeshOptimizerLibrary)

kls_add_imported_library(External_FlecsLibrary
    "flecs.lib"
    "flecs.lib"
)
add_library(External::FlecsLibrary ALIAS External_FlecsLibrary)

# Vulkan::Vulkan is provided by find_package(Vulkan).