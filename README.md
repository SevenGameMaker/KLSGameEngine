# KLSGameEngine

KLSGameEngine is a personal C++ game engine project focused on modern engine architecture, performance, and extensibility. It is developed as a long-term exploration of game engine design and implementation, with an emphasis on Vulkan rendering, modular systems, and scalable architecture.

This repository makes the engine's source code, design documentation, and example applications publicly available for reference.

## Project Overview

KLSGameEngine is developed using:

- **Language:** C++20 / C17
- **Graphics API:** Vulkan
- **Build System:** CMake
- **IDE / Compiler:** Visual Studio 2026 / MSVC
- **Platform:** Windows x64

The engine is organized as a static library, with separate executable applications demonstrating and exercising engine functionality.

## Repository Contents

| Directory / File | Description |
|---|---|
| `KLSGameEngine/` | Engine source code, headers, and resources |
| `_Examples/` | Example applications and validation projects |
| `CMake/` | CMake configuration and build definitions |
| `Assets/` | Engine and application assets, where applicable |
| `1 - DESIGN.md` | Engine design documentation |
| `2 - CODEBASE_AUDIT.md` | Codebase audit documentation |
| `Engine Design.pptx` | Engine design presentation |
| `KLSGameEngine_Architecture.pptx` | Architecture presentation |

## Requirements

- Windows 10 or Windows 11, x64
- Visual Studio 2026 with C++ desktop development tools
- CMake
- Vulkan SDK
- Required external dependencies

External dependencies are expected in a sibling `_Externals` directory by default. The dependency location can be overridden using the `KLS_EXTERNALS_ROOT` CMake variable.

## Building

Open a PowerShell terminal in the repository root.

### Configure

```powershell
cmake -S . -B _Build\CMake -G "Visual Studio 18 2026" -A x64
```

To specify a different external dependencies directory:

```powershell
cmake -S . -B _Build\CMake -G "Visual Studio 18 2026" -A x64 `
    -DKLS_EXTERNALS_ROOT="D:\Path\To\_Externals"
```

### Build

Debug:

```powershell
cmake --build _Build\CMake --config Debug --parallel
```

Release:

```powershell
cmake --build _Build\CMake --config Release --parallel
```

### Build a Specific Application

```powershell
cmake --build _Build\CMake --config Debug --target KLS_AOE --parallel
```

## Example Applications

The repository currently contains the following executable projects:

- `001_HelloWorld`
- `KLS_AOE`
- `KLS_CoreValidation`
- `KLS_EditorMFC`

`KLS_AOE` is the default CMake build target. Other applications can be built explicitly.

Executables are placed in:

```text
_Examples/_Bin/
```

Shared runtime assets are located under:

```text
_Examples/_Bin/Assets/
```

## Project Status

KLSGameEngine is an ongoing personal development project. Its architecture, systems, and applications continue to evolve.

Some example applications may require updates as engine interfaces and systems change.

## License

KLSGameEngine is distributed under the MIT License. See [LICENSE](LICENSE) for details.