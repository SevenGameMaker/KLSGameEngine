cmake_minimum_required(VERSION 3.25)

project(KLSGameEngine
    VERSION 1.0.0
    DESCRIPTION "KLS Game Engine and example applications"
    LANGUAGES C CXX
)

# This project currently contains Win64 platform code and a Win32 MFC editor.
# Linux support can be added later without changing the target/source-list layout.
if(NOT WIN32)
    message(FATAL_ERROR "KLSGameEngine currently supports Windows only.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "KLSGameEngine supports x64 builds only. Select an x64 generator/platform.")
endif()

if(NOT MSVC)
    message(FATAL_ERROR "The current Windows build requires MSVC (Visual Studio).")
endif()

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Match the existing VS projects: dynamic MSVC runtime in both configurations.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

enable_language(RC)

# External dependencies are stored alongside the engine workspace.
# This can be overridden when configuring CMake.
set(KLS_EXTERNALS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../_Externals" CACHE PATH
    "Path to the shared KLS external dependencies directory")

# Keep all executables together so they can use one shared Assets directory.
set(KLS_EXAMPLES_BIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/_Examples/_Bin")
file(MAKE_DIRECTORY "${KLS_EXAMPLES_BIN_DIR}")

include(CMake/KLS_Options.cmake)
include(CMake/KLS_Dependencies.cmake)
include(CMake/KLS_Targets.cmake)