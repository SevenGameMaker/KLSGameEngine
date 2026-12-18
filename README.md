\# KLS Game Engine



A C++ game engine and associated example applications.



\## Requirements



The current build configuration supports \*\*Windows x64\*\*.



Required software:



\- Windows 10 or newer

\- Visual Studio 2026

\- MSVC C++ toolchain

\- Windows SDK

\- CMake 3.25 or newer

\- Vulkan SDK



Visual Studio workloads/components:

\- Desktop development with C++

\- MFC and ATL support (required for the editor)



\## Repository Structure



```text

KLSGameEngine/

├── CMakeLists.txt

├── CMake/

│   ├── KLS\_Options.cmake

│   ├── KLS\_Dependencies.cmake

│   └── KLS\_Targets.cmake

│

├── KLSGameEngine/

│   └── Engine source and headers

│

├── Assets/

│   └── Engine assets

│

├── \_Examples/

│   ├── 001\_HelloWorld/

│   ├── KLS\_AOE/

│   ├── KLS\_CoreValidation/

│   ├── KLS\_EditorMFC/

│   └── \_Bin/                 (generated runtime output)

│

└── \_Build/                  (generated CMake build files)

```



External dependencies are maintained separately from this repository.



\## External Dependencies



By default, CMake expects the external dependencies directory to be a sibling of the engine repository:



```text

Workspace/

├── KLSGameEngine/

└── \_Externals/

&#x20;   ├── assimp-master/

&#x20;   ├── bullet3-master/

&#x20;   ├── dds-decoders/

&#x20;   ├── esfw/

&#x20;   ├── flecs/

&#x20;   ├── glm/

&#x20;   ├── imgui/

&#x20;   ├── ImGuizmo-master/

&#x20;   ├── implot-master/

&#x20;   ├── magic\_enum-master/

&#x20;   ├── meshoptimizer/

&#x20;   ├── mimalloc-main/

&#x20;   ├── nlohmann/

&#x20;   ├── spdlog/

&#x20;   ├── stb/

&#x20;   ├── tracy-0.13.1/

&#x20;   └── \_Libs/

&#x20;       ├── Debug/

&#x20;       └── Release/

```



The precompiled libraries must be placed in their respective Debug and Release directories.



CMake uses the following default dependency path:



```cmake

${CMAKE\_CURRENT\_SOURCE\_DIR}/../\_Externals

```



To use a different location, specify `KLS\_EXTERNALS\_ROOT` when configuring:



```powershell

cmake -S . -B \_Build/CMake `

&#x20;   -DKLS\_EXTERNALS\_ROOT="D:/Development/\_Externals"

```



CMake does not download, install, or update external dependencies.



\## Configure



From the repository root, run:



```powershell

cmake -S . -B \_Build/CMake -G "Visual Studio 18 2026" -A x64

```



This generates a Visual Studio 2026 x64 solution in `\_Build/CMake`.



\## Build



Build the default target:



```powershell

cmake --build \_Build/CMake --config Debug --parallel

```



```powershell

cmake --build \_Build/CMake --config Release --parallel

```



The default build currently builds:



\- `KLSGameEngine`

\- `KLS\_AOE`



\## Available Targets



| Target | Description |

|---|---|

| `KLSGameEngine` | Static engine library |

| `KLS\_AOE` | Age of Empires-style engine sample |

| `001\_HelloWorld` | Basic example |

| `KLS\_CoreValidation` | Core validation application |

| `KLS\_EditorMFC` | MFC-based editor |



The additional example and editor targets are excluded from the default build.



Build an individual target with:



```powershell

cmake --build \_Build/CMake --config Debug --target KLS\_CoreValidation --parallel

```



Some excluded targets are still being updated to match current engine APIs and may not compile yet.



\## Output Locations



All executable targets share one output directory:



```text

\_Examples/\_Bin/

```



Debug executables use a `\_debug` suffix.



The shared runtime asset directory is:



```text

\_Examples/\_Bin/Assets/

```



CMake copies the required example assets into this directory after building the applicable targets.



The original source assets remain in the repository.



\## Build Configurations



Supported configurations:



\- Debug

\- Release



Supported architecture:



\- x64



The engine is built as a static library. MFC is isolated to the editor target.



\## Existing Visual Studio Projects



The original Visual Studio solution and project files are retained.



They can continue to be used independently of the CMake build system.



CMake is an additional build system and does not modify the existing Visual Studio project files.

