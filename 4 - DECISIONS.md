# KLSGameEngine — Approved Engineering Decisions

This file records requirements and decisions established by `1 - DESIGN.md`. It does not assert that the current code already follows them. Recommendations and unresolved items are in `6 - PROGRESS.md`.

## DEC-001 — Product goals and engineering priorities

**Status: APPROVED.** Build a modern, user-friendly game and application framework that is correct, reliable, performant, modular, maintainable, and extensible. Prefer simple, useful architecture over speculative abstraction. Correctness and reliability take precedence over speculative micro-optimization.

## DEC-002 — Core service roles and access

**Status: APPROVED.** `KLS_JobSystem`, `KLS_AssetManager`, and `KLS_Driver` are the three foundational services and are specified as globally accessible singletons with application-controlled lifetime. Do not rely on static initialization/destruction order. Do not make every system a singleton. The renderer itself must remain instantiable so multiple renderers can be supported.

## DEC-003 — Asset identity, access, and ownership

**Status: APPROVED.** The Asset Manager is the authority for managed asset identity, loading, replacement, ownership, and lifetime. Support asynchronous loading, persistent identity, hot reload, defaults/fallbacks, and separate CPU and GPU lifetimes. Renderers, frame graphs, modules, caches, and other consumers may retain asset IDs only; they must resolve current assets through the Asset Manager when needed and must not retain asset pointers or local asset copies. A manager-returned handle/pointer may be a temporary local used for immediate work, but cannot escape into persistent renderer/frame state. Keep logical asset ownership in the manager and physical GPU resource management in the driver/backend. Never destroy GPU resources while submitted work can still use them.

## DEC-004 — Job system and concurrency

**Status: APPROVED.** Use the common `KLS_JobSystem` for asynchronous and parallel engine work. Define thread-safety, dependencies, completion, worker access, object/resource lifetime, and shutdown behavior. Avoid unnecessary thread creation, blocking, contention, and independent pools without a justified need.

## DEC-005 — Rendering and backends

**Status: APPROVED.** Require a render graph and backend-neutral renderer responsibilities. Vulkan is the current backend. DirectX remains a future target, outside the current implementation roadmap; current interfaces should avoid blocking its later integration. OpenGL is outside the target architecture. Provide 2D and 3D rendering, support forward and deferred techniques, and allow simple draw APIs alongside extensible pass-based rendering. Support multiple windows, cameras, viewports, render targets, and GPU synchronization without making unrelated engine systems depend on a specific API.

## DEC-006 — Platform and host integration

**Status: APPROVED.** Windows x64 is the initial platform. Linux may be added later without fundamental redesign. Support both engine-owned windows and externally supplied HWNDs; preserve host ownership of external windows. Support multiple windows, including editor windows, and isolate platform details behind suitable interfaces.

## DEC-007 — Application, levels, and editor

**Status: APPROVED.** The base application owns common system creation, lifecycle, main-loop/update/render responsibilities, input/event routing, and resource management; derived applications supply application-specific behavior. Levels own their worlds. Level switching must be safe; a previous level may remain loaded for editing or quick return. Systems and render graph functionality should be replaceable/toggleable without breaking unrelated flow. `KLS_EditorMFC` is a first-class integration and development testbed and should use normal engine paths.

## DEC-008 — Lifecycle and failure handling

**Status: APPROVED.** Use explicit `initialize()`, `create()`, `postCreate()`, and `cleanup()` where they help control subsystem lifecycle. Constructors should normally be lightweight. Creation and post-creation report success/failure; cleanup should attempt all applicable releases and handle partial creation. Cleanup follows a cascade contract: each class releases its own resources, then returns its base class `cleanup()` result; the root implementation returns `KLS_FAILURE` to terminate the cascade. This boolean is a sentinel, not a cleanup success/failure report. Owners that hold multiple objects invoke every cleanup path and ignore the sentinel. Keep cleanup idempotent where practical. **C++ exceptions are not allowed in engine code**; use return values/status/results and established `KLS_TRACE`, `KLS_INFO`, `KLS_WARN`, `KLS_ERROR`, and appropriate `KLS_CHECK` patterns.

## DEC-009 — Coding and API conventions

**Status: APPROVED.** Preserve the established prefixes: `KLS_` for engine classes/structures/folders, `KLSI_` for interfaces, and `KLSC_` for ECS components. Members use `m_` plus PascalCase. Put opening braces on the next line. Prefer modern C++ supported by the configured compiler, readable error handling, self-contained public headers, forward declarations where useful, explicit ownership/threading contracts, and no unnecessary wrappers or dependencies.

## DEC-010 — Dependencies and build

**Status: APPROVED.** External libraries are manually obtained/configured/linked by the user. Do not download, install, or silently introduce dependencies. Recommend a dependency with its purpose and tradeoffs, then wait until the user makes it available before integrating it. Visual Studio solution/project files are the current build system; CMake is intended for the future.

## DEC-011 — Validation strategy

**Status: APPROVED.** Keep a small number of purposeful testbeds. `001_HelloWorld` is the primary engine capability testbed; multiple levels and keyboard switching should be used to exercise capabilities where suitable. `KLS_EditorMFC` is an integration testbed. Validate real functionality, failure paths, lifecycle, concurrency, assets/replacement, renderer paths, multiple windows/cameras, and realistic workloads. Do not claim builds/tests that were not actually performed.

## DEC-012 — Terrain instances, processing, and rendering

**Status: APPROVED.** A terrain instance is an ECS entity using the existing Transform plus a declarative `KLSC_Terrain` component with stable height/data and material asset references and reflected instance settings. A dedicated terrain system owns processing across terrain instances, including streaming, visibility, patch selection, LOD, and tessellation inputs; do not create an ECS entity for each terrain patch. A terrain renderer consumes the system's typed prepared data and contributes frame-graph work. Keep the terrain system and renderer in dedicated header/source files; component reflection belongs with ECS component schemas. The current procedural terrain remains the validated renderer-path prototype, not the final authoring/runtime architecture.

## Superseded or qualified statements

- The early design note favors singleton access for all three core services. Later details qualify this: use singletons only where useful, with application-controlled lifetime; the renderer is explicitly not a singleton. This qualification is part of DEC-002.
- The design describes intended capabilities, not current implementation. Current implementation status is documented in `5 - ARCHITECTURE.md` and `6 - PROGRESS.md`.

## Not established as decisions

No approval is inferred for a specific asset-handle implementation beyond the requirements above, a job scheduler algorithm, a particular DirectX backend design, additional dependencies, performance budgets/target hardware, ECS replacement, or specific multi-camera/editor ownership mechanics where the design leaves details open.

