# Handoff for next session

## Workspace and current task

Repository: `D:\_Programming\KLSGameEngine`

The active work is the shared engine diagnostics API and its ImGui Node Editor pipeline graph. The user expects implementation work to continue directly, with short progress updates and a concise completion report. The Visual Studio solution is the user's normal workflow. The HelloWorld and AOE examples are the primary integration targets. MFC and the older HelloWorld issues mentioned earlier are outside this diagnostics task.

## Work completed in this session

The diagnostics graph now shows systems by phase, typed input/output pins and declared producer/consumer links. Nodes have stable IDs based on phase, owner and name. Selecting a node shows system state, frame of last observation, execution and skip counts, timing metrics and detailed packet samples. The selected system can be enabled, disabled, paused or resumed through the shared manager when the app passes a manager pointer. Direct neighboring systems can be focused. The node inspector's Connections list navigates to producer or consumer nodes. Selecting or hovering a link shows packet type, schedule availability and the latest producer output sample.

Graph layout persistence is implemented in `KLSGameEngine/KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticGraphLayout.h` and `_Source/KLS_DiagnosticGraphLayout.cpp`. The addon settings callbacks use this storage. AOE and HelloWorld set separate working-directory JSON files. Positions for systems absent from the current schedule are retained. Storage limits files to 4 MiB and validates node IDs and finite, bounded positions. Invalid existing layouts are preserved and writes are disabled for that session to avoid overwriting user data. Updates use a temporary file and Windows `MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`, following existing project persistence code.

CoreValidation now tests storage merging, restoration of temporarily absent IDs, position updates, invalid-file preservation and failure to write. It also creates the actual ImGui node editor with a seeded layout and checks the live node position after the editor loads its settings. This last test verifies restoration rather than merely checking that the file still contains a position.

The node editor is still provided by the user's external `_Externals/ImGui-Node-editor/imgui-node-editor-master` directory. No external addon source was modified.

## Validation evidence

- CMake Debug builds passed for `KLS_CoreValidation`, `KLS_AOE` and `001_HelloWorld`.
- CMake-built CoreValidation printed `PASS: core lifecycle validation`.
- The native Visual Studio 18 Community Debug x64 build of `_Examples/KLS_CoreValidation/KLS_CoreValidation.vcxproj` completed successfully after correcting its ImGui Node Editor include path.
- The first native link hit LNK1101 for MSPDB140. Retrying with `/p:DebugInformationFormat=OldStyle /p:PreferredToolArchitecture=x64` built the engine and validation project. The resulting executable printed `PASS: core lifecycle validation`.
- Runtime interaction with the AOE/HelloWorld graph has not been visually verified in this session.

## Important files

- `KLSGameEngine/KLS_Core/KLS_Diagnostics/_Include/KLS_Diagnostics.h` stable IDs, execution status and packet samples
- `KLSGameEngine/KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticTrace.h` scheduler-owned per-frame execution sampling
- `KLSGameEngine/KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticGraphLayout.h` layout persistence API
- `KLSGameEngine/KLS_Core/KLS_Diagnostics/_Source/KLS_DiagnosticGraphLayout.cpp` bounded, validated layout storage
- `KLSGameEngine/KLS_Core/KLS_ImGui/_Source/KLS_DiagnosticsGraphImGui.cpp` graph, inspector, controls and navigation
- `_Examples/KLS_CoreValidation/KLS_CoreValidation.cpp` trace and editor restore validation
- `_Examples/KLS_CoreValidation/KLS_CoreValidation.vcxproj` native validation project's external include paths
- `DIAGNOSTICS_API.md` current user-facing diagnostics notes
- `SYSTEM_PIPELINE_ROADMAP.md` system roadmap and recent graph progress

## Suggested next actions

1. Read this handoff, `DIAGNOSTICS_API.md` and the most recent diagnostics section in `SYSTEM_PIPELINE_ROADMAP.md`.
2. Inspect `git status --short` and the final diff. This repository had many unrelated and previously authorized working changes before this session. Do not reset or discard them.
3. Launch AOE or HelloWorld and visually verify moving a node, closing normally, restarting, and observing the same node position. Confirm each app uses its own layout JSON file. Also verify corrupted layout text remains untouched and the panel reports its error.
4. Fix any interaction issue found. In particular inspect working-directory selection and layout save timing on application shutdown.
5. Keep this handoff updated when the diagnostics work proceeds. Only mark a behavior complete after it has code-level or runtime evidence.

## Latest build command

CMake:
```powershell
cmake --build _Build/CMake --config Debug --target KLS_CoreValidation KLS_AOE 001_HelloWorld -- /m:4 /v:minimal
```

Native Visual Studio validation:
```powershell
& 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe' _Examples/KLS_CoreValidation/KLS_CoreValidation.vcxproj /t:Build /p:Configuration=Debug /p:Platform=x64 /p:DebugInformationFormat=OldStyle /p:PreferredToolArchitecture=x64 /m:4 /v:minimal
```

Run validation from `_Examples/_Bin`:
```powershell
.\KLS_CoreValidation_debug.exe
```
