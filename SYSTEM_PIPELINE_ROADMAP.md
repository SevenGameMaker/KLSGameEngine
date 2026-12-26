# Coordinated System and Rendering Pipeline Roadmap

**Purpose:** Define and track the work needed for a game-agnostic KLS system pipeline where simulation systems, scene/view preparation systems, and renderer systems share one coordinated lifecycle and ordering model. This roadmap is the focused reference for that work. Update its status and evidence as milestones are completed.

**Scope:** Core scheduling and data-flow architecture, runtime lifecycle, render preparation, renderer integration, and representative example migration. This is not an RTS roadmap. `KLS_AOE` is one usability/integration example; the same contracts must also suit a 3D shooter, a board game, an editor, and applications that do not use 3D rendering. `KLS_Map2D` remains an intentional core library service.

**Status:** `IN_PROGRESS`. Typed packet contracts, dependency ordering, frame-boundary lifecycle requests, pause/resume controls, runtime visibility mode switching, pre-GPU culling, renderer packet validation and coordinated owner-set replacement are implemented. The AOE game level uses the coordinated owner-set contract. Complete level-owned migration, broader runtime correctness coverage, non-RTS usability proof and performance validation remain incomplete.

## Work completed in this implementation pass

- Added typed required/optional render-packet inputs, declared outputs, explicit single/append producer rules, and packet-derived preparation ordering.
- Added a `KLS_SystemManager` facade over simulation, render-preparation, and renderer executors, including queued runtime additions and removals.
- Added queued pause/resume controls for simulation systems, render-preparation nodes, and renderer modules. Paused preparation nodes leave their freshly declared output channels empty; paused renderers skip pass contribution and updates.
- Added renderer packet requirements and runtime packet validation.
- Moved mesh-pipeline and debug-bounds preparation implementations into dedicated `.cpp` files.
- Added runtime mesh visibility modes: none, distance, frustum, and distance plus frustum.
- Added change-triggered per-view visibility counts and mode diagnostics, with stale view-counter pruning.
- Split mesh preparation into cached scene CPU bounds, per-view visibility culling, and visible-only GPU realization. Unknown bounds remain visible, distance culling includes transformed bounds radius, and debug bounds consume the CPU candidate packet.
- Routed generic ImGui draw packets through a render-preparation system and renamed the core renderer and shader assets away from AOE-specific names.
- Migrated AOE command ticking and command-ping lifetime updates into separate example-owned systems. Level load/unload queues the active level's two-system owner set as one frame-boundary replacement; candidate sets are validated before commit, and a failed replacement preserves the active set.
- Added CoreValidation coverage for queued owner replacement, replacement success, invalid-candidate preservation, and dependency-safe removal. The user run confirmed these owner-set cases pass. It then exposed that the existing headless host-tick fixture could not complete `postCreate()` because ImGui was treated as mandatory without graphics services; `postCreate()` now skips ImGui only when all graphics services are absent and rejects partial service initialization. The user rebuilt and reran CoreValidation successfully: it passed the owner-set checks and exited with code 0 after the headless host-tick path skipped rendering cleanly. CoreValidation now covers required/optional packet producers, scene-to-view packet flow, and disabled-producer empty output; all cases passed in the latest local Debug run. The AOE Debug target also built successfully with command ticking and ping expiration registered as the active level's two-system update set. Both supported Debug targets rebuilt successfully after the latest AOE changes, and CoreValidation exited with code 0. Earlier engine, AOE, and CoreValidation Debug x64 builds passed after the manager implementation. Updated `CMake/KLS_Targets.cmake` for current engine/AOE sources and assets. HelloWorld and MFC are intentionally outside the supported build targets for this pass.
## Latest validation checkpoint

- Render-preparation owner sets now support candidate validation and frame-boundary replacement. Invalid removals preserve the active graph.
- Mesh visibility tests cover transformed off-center bounds, unknown bounds, translated views and invalid frusta. Distance and frustum tests use the transformed bounds center.
- Packet graph validation covers duplicate single producers, explicit append producers, cycles and invalid scene-to-view dependencies.
- Renderer owner-set replacement is implemented with candidate dependency and stage validation. CoreValidation passed queued activation, dependency ordering, cycle rejection and replacement checks.
- Coordinated owner sets now stage simulation, preparation and renderer candidates before committing all three. AOE level registration uses this API. Validation passed successful replacement and failed-candidate preservation across executors.
- Simulation owner replacement now topologically orders the complete candidate, including surviving dependents. Validation passed replacement and cycle rejection cases.
- Visibility validation now switches all four modes over changing scene snapshots and two camera views, checking moved and removed candidates.
- HelloWorld now registers its level under an unused ID, checks activation, and uses the typed debug-bounds dependency. Its build copies the ImGui and debug-bounds shader assets. Debug frame-graph, multi-view and split-view validation passed, including two-cycle lifecycle runs. Frame-graph execution counts now include non-verbose runs.
- Debug builds of AOE and CoreValidation passed. CoreValidation exited successfully. AOE remained running during a 15-second startup smoke check and initialized Vulkan pipelines and assets. Interactive gameplay and visual output were not verified.

- HelloWorld now registers terrain and debug features and queues runtime preparation/renderer toggles through the public system-manager facade. Debug build and frame-graph validation passed, including all terrain preparation/renderer combinations and a full application lifecycle. This provides a non-RTS integration checkpoint; full phase 7 and performance gates remain open.

- HelloWorld now includes a System and Renderer Controls ImGui panel for simulation, render preparation and renderer enable/disable requests. Rejected dependency changes are displayed in the panel. F10 restores the ImGui overlay if it is disabled. Debug build and frame-graph validation passed. Interactive checkbox verification remains manual.

## Current system API and HelloWorld checkpoint

- Added application and level `registerSystems` hooks with atomic owner-set installation. AOE command systems use the level hook. HelloWorld registers its frame counter through the application hook.
- Simulation and render preparation now infer ordering from typed packet contracts. Missing required inputs suspend consumers. Optional inputs may be absent. Explicit fallback producers support replacement, including a conservative no-cull mesh visibility fallback.
- Runtime enabled and paused states no longer require disabling dependents first. Named renderer dependencies suspend dependent renderers. The presentation path initializes the backbuffer when the clear renderer is unavailable.
- Added a live registration snapshot and HelloWorld windows for system and renderer states, simulation pause/step, level switching, visibility strategy, frame statistics and ECS inspection. The counter demonstrates runtime addition and removal. F10 restores ImGui.
- Debug builds of HelloWorld, AOE and CoreValidation passed. CoreValidation passed, including typed simulation and fallback lifecycle checks. HelloWorld framegraph validation completed 600 successful executions. Multi-window and split-view validation passed two lifecycle cycles. AOE stayed running through a 15-second startup smoke test. The HelloWorld UI was visually inspected. Individual manual controls remain available for hands-on testing.
- The API guide is in `SYSTEMS_API.md`. Interactive UI was visually inspected. Individual controls still need hands-on testing across hardware and configurations.

## Design goals

1. Users register systems and renderers with a core-owned coordinator. The coordinator validates the schedule, owns registered objects, applies runtime changes safely, and executes the schedule in a defined order.
2. A level can activate its system set and deactivate or remove it as one boundary change. Application-owned systems can remain active across level changes.
3. Every processing stage has declared typed inputs and outputs. The schedule validates required producers, optional inputs, ordering, cycles, and duplicate ownership before execution.
4. Frame outputs have explicit scene, view, or frame lifetime. Downstream stages consume immutable packets rather than retaining pointers into mutable ECS storage or producer scratch memory.
5. Renderer systems consume prepared packets and contribute frame-graph passes. They use the same lifecycle and runtime control API as other systems while keeping GPU/pass responsibilities separate from simulation responsibilities.
6. Feature systems can be independently enabled, disabled, paused, resumed, added, and removed without stale output or breaking unrelated features.
7. Core systems and default renderers remain game-agnostic. Game rules, UI content, and RTS-specific policies remain in examples or games.
8. Performance decisions follow measured workloads. The design supports future parallel preparation but does not require concurrency before data ownership and dependencies make it safe.

## Current implementation baseline

The repository already contains useful pieces:

- `KLS_SystemManager` owns update systems, has an `UPDATE` phase, and queues enable/disable requests for frame-boundary application. The facade also offers queued add/remove for each executor. Its `after` dependencies require the referenced system to have been registered earlier, and execution follows the managerâ€™s registered order.
- All three system kinds now expose queued pause/resume requests. Pause preserves registration/dependencies and takes effect at the next manager boundary. Simulation systems are skipped, paused preparation nodes leave declared outputs empty, and paused renderer modules contribute/update no passes.
- `KLS_RenderPreparationGraph` has scene and view scopes, dependency ordering, and queued enable/disable. `KLS_RenderData` provides typed channels, sealed scene snapshots, and view stores that read the scene parent.
- `KLS_RenderPipeline` owns renderer modules, orders them by render stage and dependencies, and supports runtime enabled-state requests. Renderer modules contribute/update frame-graph passes.
- The application prepares scene data once per engine frame and prepares view data for each view. The mesh path extracts ECS items, caches CPU bounds in scene data, culls candidates per view, realizes GPU meshes only for visible candidates, resolves visible materials, groups draw state, and submits through the mesh renderer.
- Dear ImGui UI construction is initiated by application/level hooks, while the engine builds a draw packet and submits it through an overlay renderer. The core ImGui renderer and shader naming are now generic, and its draw packet is published by a preparation system.
- Level worlds are level-owned, but the simulation system manager is application-owned. There is no unified atomic level-owned system-set activation contract.

These pieces should be converged behind a coordinated management and data-flow model, not discarded wholesale. Preserve successful frame-graph resource declarations, asset lifetime rules, scene/view separation, and backend-neutral renderer interfaces.

## Target architecture

### One coordinator, specialized execution contracts

Expose one user-facing system coordinator/manager for registration, ownership, state, ordering, and diagnostics. Internally it may retain specialized schedulers or graph executors for different work types. Do not force all work into one virtual method or one mutable packet type.

Use distinct system contracts for:

- **Simulation/processing systems:** update authoritative game/ECS state. They do not issue graphics commands.
- **Scene preparation systems:** derive immutable scene-wide frame data from a stable post-update snapshot.
- **View preparation systems:** consume scene data and a particular `KLS_RenderViewContext`; produce view-specific visibility, LOD, material, or draw data.
- **Renderer systems:** consume declared packet types and contribute frame-graph passes/resources. They do not discover work by iterating live ECS state.

These contracts share registration, lifecycle, dependency validation, diagnostics, and safe runtime mutation. Their inputs, outputs, and execution contexts remain specialized.

### Proposed frame stages

The exact names are an API decision for Phase 0. The ordering contract should be equivalent to:

1. **Boundary commit:** atomically apply queued system/renderer changes and level activation changes.
2. **Input and command ingestion:** translate events/UI actions into commands or state requests.
3. **Simulation:** run fixed-step and/or variable-step game systems in declared order.
4. **ECS synchronization:** run/commit the ECS providerâ€™s scheduled work at a documented point.
5. **Scene snapshot:** extract stable engine-facing scene state once for the frame.
6. **Scene preparation:** compute shared scene data and CPU metadata required by views.
7. **Per-view preparation:** cull, choose LOD, prepare render-only animation/effects, resolve visible draw resources, and build feature packets.
8. **Renderer contribution:** renderer systems consume packets and add/update passes in stage order (background, opaque, transparent, post-process, overlay as applicable).
9. **Frame-graph execution and present.**
10. **Retirement/diagnostics:** release frame-scoped owners only after their CPU/GPU lifetime rules permit it; publish timing and status.

The current `KLS_Application::preFrame`, `frame`, and `postFrame` names should not define this architecture by accident. `frame()` currently renders, while the applicationâ€™s `preFrame()` orchestrates level pre/update/post callbacks. Give the scheduled stages semantic names and map the existing hooks to them deliberately.

Not every application needs every stage. A checkers example can use simulation and UI only. A 3D game can use the render stages. Omitted stages should be valid, not represented by no-op game-specific systems.

### Packet and dependency rules

- A producer declares each output packet type, its scope, and its lifetime. A consumer declares required and optional inputs.
- A required input must have one enabled producer in the active schedule, or a declared fallback. Missing required input is a graph/configuration error before execution.
- Multiple producers for one logical channel require an explicit aggregator/merge contract. Do not rely on registration order to combine packets.
- Data dependencies create execution edges. Explicit `after` edges are reserved for genuine ordering constraints without a data dependency.
- Validate duplicate producers, missing producers, invalid scope connections, cycles, and incompatible renderer/pass dependencies when compiling the active schedule.
- Outputs are fresh for each execution. Disabled/skipped producers do not silently expose last frameâ€™s data. A hold-last-frame behavior, if needed, must be explicit and have a stated lifetime.
- Published frame packets are immutable. They carry stable identities and owned values; borrowed spans/pointers are valid only within a documented sealed frame store.
- Scene data may be shared by views. View outputs and renderer submissions are isolated by view. Multi-window and multi-viewport execution must not cross-contaminate packets.
- Keep asset IDs as persistent references in frame state. Resolve temporary CPU/GPU handles at the appropriate preparation or execution boundary and retain owners only for the operationâ€™s valid lifetime.

### State and runtime mutation rules

Represent system lifecycle explicitly and consistently:

- **Registered:** owned by the coordinator and available for activation.
- **Enabled:** included in its stage schedule and allowed to produce current-frame output.
- **Paused:** registered/enabled but skipped according to its declared pause policy; default output behavior is no current-frame output.
- **Removed:** stopped and released after a safe boundary commit.

Simulation pause is separate from per-system pause and from renderer enablement. UI, loading, and presentation can continue while simulation is paused when configured. Disabling a renderer does not disable the featureâ€™s simulation system unless the owner explicitly requests a grouped feature transition.

Runtime operations are queued. At a boundary, apply a **transaction**: validate the resulting graph and dependency state, then commit all changes or none. A level switch should be able to deactivate one owner scope and activate another in the same transaction. Lifecycle callbacks (`start/stop` or equivalent) must have exactly-once, failure-safe semantics.

Use stable registration handles/tokens rather than requiring game code to remove systems by globally unique strings. Names remain useful for logs, diagnostics, and editor display. Borrowed lookup must state when returned pointers become invalid.

### Visibility, LOD, and render work

Visibility is a per-view contract that emits a stable visible-candidate packet. Culling implementations can be swapped or composed without changing downstream grouping/renderer APIs:

- No-culling baseline.
- Distance policy.
- Frustum policy.
- Composed distance plus frustum filters.
- Future spatial broad phase, portal, or occlusion policies.

Switch the selected policy at a frame boundary. Enforce exclusive strategy groups where policies are alternatives; permit multiple filters where intersection is intended. Keep LOD selection separate from visibility, even if one implementation can calculate both internally.

Do not cull authoritative simulation just because an entity is offscreen. Simulation animation/state continues as required by gameplay. Expensive render-pose evaluation can be visibility-aware. With multiple views, shared render work must account for the union of visible entities or use correctly scoped per-view results.

For efficiency, use cached CPU bounds/submesh metadata for culling before GPU realization where possible. Avoid requesting or preparing GPU assets for candidates rejected by every relevant view. Preserve a no-culling route for correctness comparisons and debugging.

### Renderer and feature composition

- Core can register default mesh, terrain, UI, and other generic renderer systems. A level/example can register specialized renderers and preparation systems through the same coordinator.
- A renderer consumes typed feature output and declares frame-graph resource reads/writes. Pass dependencies and lifetimes remain validated by the frame graph.
- Opaque state grouping, transparent depth ordering, UI overlay ordering, and post-processing are separate render behaviors/stages. Do not run alpha-blended draws through an opaque state-sorted path.
- ImGui content construction remains application/level-owned or system-owned. The core ImGui integration turns the completed ImGui draw data into a packet; a generic overlay renderer submits it. The renderer can be toggled independently of UI content generation.
- Disabling a feature producer yields no packet. Unrelated renderers continue. Renderer-only operation with empty packets is valid.

### Failure and scheduling policy

- Graph/configuration failures (invalid dependency, duplicate producer, cycle, required input missing) fail activation before it becomes live.
- Runtime system failures have a declared policy. Required core stages may fail the frame; optional feature failures publish no output and cause only their dependents to skip/fallback. Do not turn an optional debug/effect failure into an unconditional application quit.
- Systems do not throw across scheduler boundaries. Error/status values include system identity, stage, scope, and frame/view context.
- Start sequential and deterministic. Add parallel execution only after systems declare read/write access and packet ownership guarantees. Independent graph nodes may later run through `KLS_JobSystem`; ECS structural mutation and GPU operations need explicit synchronization boundaries.
- Collect per-node duration, run/skip counts, output counts, failure state, and dependency information. Make the schedule inspectable in logs/editor diagnostics.

## Dependency-ordered implementation phases

Use the repository status vocabulary: `NOT_STARTED`, `IN_PROGRESS`, `PARTIAL`, `NEEDS_VALIDATION`, `COMPLETE`, `BLOCKED`, `DEFERRED`. A phase is complete only after its exit gate is met and evidence is recorded.

### Phase 0 â€” Freeze the public contract

**Status: PARTIAL**

Agree and record:

- Stage names/order and where ECS update occurs.
- Packet producer/consumer declarations, ownership, merge rules, scope, and lifetime.
- Required versus optional input and per-stage failure behavior.
- Registered/enabled/paused/removed semantics, including output behavior while paused.
- Application/level/feature ownership and atomic active-level replacement.
- Runtime transaction API and lifecycle callback behavior.
- Whether fixed-step simulation is a core scheduler service or remains an example-owned accumulator initially.
- How renderer modules and frame-graph topology participate in the same coordinator.
- Threading contract (sequential first; declared access before parallelism).

**Evidence:** The roadmap records stage boundaries, distinct execution contracts, packet scope and ownership rules, lifecycle semantics, sequential execution policy, and the renderer/frame-graph split. The user approved this design direction before implementation. Detailed design diagrams and decision-log reconciliation remain incomplete.

### Phase 1 â€” Typed packet contracts and graph validation

**Status: PARTIAL**

Define packet registration/metadata, producer and consumer declarations, scene/view/frame scope compatibility, explicit aggregation, and dependency compilation. Preserve efficient contiguous frame-owned storage; avoid per-system copies of whole-scene data.

**Exit gate:** CPU validation proves valid chain/fan-in, missing required input, optional absent input, duplicate producer, bad scope, cycles, disabled producers, and fresh-output/no-stale-data behavior. Registration order does not silently substitute for a dependency declaration.

### Phase 2 â€” Coordinator ownership and transactional lifecycle

**Status: PARTIAL**

Introduce one public coordinator/manager surface for all scheduled system kinds. Keep specialized execution interfaces internally. Queued add/remove/enable/disable/pause/resume now exist through the facade. Each executor supports atomic owner-set replacement. The coordinated owner-set API stages all three executors and commits only when all candidates validate. AOE level switching uses this API. Simulation registrations expose manager-specific handles for state changes and removal. Stale and foreign handles are rejected. Generalized multi-owner batch transactions, dependency-aware graph-wide validation, and failure-safe start/stop callbacks remain to implement. Renderer module toggles and topology updates still use a specialized executor.

**Exit gate:** repeated runtime lifecycle changes and atomic level-scope replacement pass validation. Dependents cannot be left active with missing required inputs. Removal invalidates borrowed handles as documented, releases ownership once, and cannot mutate an executing schedule.

### Phase 3 â€” Simulation schedule and level integration

**Status: PARTIAL**

Map application-owned and active-level-owned systems onto the coordinator. The AOE command tick and ping systems now enter and leave through a coordinated frame-boundary owner-set replacement. Define fixed/variable-step behavior and ECS synchronization order; validate an actual level transition and ordering at runtime. Keep core application integration generic. Do not migrate game-specific logic into core.

**Exit gate:** a small example registers update systems, changes their runtime state, switches levels with different system sets, pauses simulation, and confirms system order and world ownership. Existing application tick/host behavior remains correct.

### Phase 4 â€” Scene snapshot and preparation graph convergence

**Status: PARTIAL**

Bring the existing `KLS_RenderPreparationGraph` under the coordinatorâ€™s ownership and lifecycle contract. Preserve scene-once/per-view execution, sealed snapshots, typed outputs, and stable asset IDs. Convert mesh extraction and feature preparation to declared packet inputs/outputs. CPU bounds extraction and per-view culling now precede GPU mesh realization; validate this ordering under multi-view execution and asset streaming, and move other expensive resource work behind visibility where appropriate.

**Exit gate:** mesh, terrain, and debug-bounds paths produce packets through the declared contract; multi-window and split-view packets remain isolated; disabled producers produce no stale data; render preparation does not query live ECS after snapshot extraction.

### Phase 5 â€” Renderer systems and pass lifecycle

**Status: PARTIAL**

Integrate `KLS_RenderPipeline` modules into the coordinatorâ€™s registration, owner scope, runtime state, dependency diagnostics, and lifecycle transactions. Keep frame-graph pass/resource declaration as the renderer backend contract. Rework generic ImGui renderer naming/assets so the core path is not AOE-specific while keeping UI construction independent.

**Exit gate:** default and example renderers can be added/removed/toggled at runtime; pass topology rebuilds only when needed; empty-input renderer behavior is valid; disabling one renderer does not break other passes; opaque, transparent, and overlay ordering is explicit and validated.

### Phase 6 â€” Visibility strategy and runtime switching

**Status: PARTIAL**

Implement a stable per-view visibility output and replaceable strategy selection. Include no-cull baseline, distance, frustum, and distance-plus-frustum composition. Keep LOD as a separate output/selection concern. Strategy changes use queued system configuration; visibility counts and mode changes are logged when the result changes. Runtime correctness comparison, stress validation, and Release workload timings remain.

**Exit gate:** switch policies repeatedly while running; compare outputs against the no-cull baseline; validate entity add/move/remove, multiple views, invalid bounds, and camera changes with no stale candidates or false-negative visible geometry. Record Release workload timings before selecting defaults.

### Phase 7 â€” Example migration and usability proof

**Status: PARTIAL**

Migrate representative AOE systems (command ticking, construction/production or equivalent) and its UI/debug feature to the public coordinator. Keep all RTS rules, `KLS_Map2D` use, command definitions, and policies in `_Examples/KLS_AOE`. Add a small non-RTS proof where useful (for example a simple board-game update path) to catch accidental assumptions in the core API.

**Exit gate:** an example can register, inspect, toggle, pause/resume, and remove its systems/renderers using public APIs. Level switch activates the correct set atomically. Core contains no RTS-specific branches. UI content stays example-owned while core overlay submission remains reusable.

### Phase 8 â€” Production validation and measured optimization

**Status: NOT_STARTED**

Expand focused CoreValidation coverage and repeatable engine testbeds. Profile increasing entity counts, unique/repeated meshes/materials, multiple views, runtime churn, culling modes, grouping, and renderer toggles. Only then consider spatial indexes, parallel preparation, caching, or additional render scheduling complexity.

**Exit gate:** lifecycle, data-flow, error, multi-view, renderer-resource, and level-transition validation pass. Performance claims include named workload, build mode, hardware, and repeated measurements. No speculative optimizations become defaults without evidence.

## Cross-phase invariants

- No game-specific rules in core; AOE remains an example. `KLS_Map2D` remains core by explicit product direction.
- Simulation writes authoritative state; render preparation reads snapshots and emits packets; renderers consume packets and own pass submission.
- No consumer relies on an undeclared output or on last frameâ€™s stale packet.
- Runtime changes commit at defined safe boundaries and are atomic across dependencies and owner scopes.
- Multi-view preparation is isolated; shared scene data is immutable and reused.
- Stable AssetIds, frame-packet ownership, and GPU completion-aware resource lifetime remain intact.
- Core defaults can be disabled, and optional features can be absent without requiring application-specific code paths.
- Culling is conservative and has a no-cull comparison path; simulation does not stop solely because an object is invisible.
- Do not introduce engine exceptions, external dependencies, or unmeasured complexity.

## How to maintain this roadmap

At the start of a future implementation session, read this file and the current status/evidence in `ROADMAP.md`, `5 - ARCHITECTURE.md`, and `6 - PROGRESS.md`. Work one phase and its dependencies at a time. Update status only after implementation and the phaseâ€™s validation evidence are recorded. Record architecture changes in `4 - DECISIONS.md` when approved; this roadmap alone does not silently revise approved decisions.


## AOE simulation API migration

Implemented fixed-step scheduling and moved AOE command dispatch, unit updates, production, entity cleanup, ping aging and viewport synchronization into registered systems. The command service retains its direct Tick entry point for standalone tests. CoreValidation covers fixed ordering, accumulated time and runtime toggling.

Debug builds passed for KLS_AOE, KLS_CoreValidation and 001_HelloWorld. CoreValidation and HelloWorld frame-graph validation passed. AOE startup remained running during a 12-second smoke test. Interactive gameplay and level transitions were not exercised in that smoke test.

## Central diagnostics integration

Implemented the core diagnostics service, scoped CPU timers, bounded metric histories and events, provider snapshots, system state and dependency reporting, render and driver metrics, GPU frame identification, and the optional shared ImGui panel. AOE and HelloWorld expose the panel. CoreValidation covers collection levels, metric identity, percentiles, reset, providers, system timing and skipped updates. Debug builds and CoreValidation passed. HelloWorld frame-graph validation passed.

## Pipeline graph navigation

Added stable editor IDs, direct-neighbor focus, connection inspection and endpoint navigation. The graph remains read-only for dependencies. Detailed samples show producer output counts with the recorded frame. Interactive graph navigation requires a manual check in the example applications.

Pipeline graph layouts now persist per example, including positions for systems temporarily absent from the schedule. The graph uses bounded JSON storage and reports I/O failures. Interactive restoration still requires a manual check.

CoreValidation now covers graph layout save/reload, merging absent nodes, position updates, invalid file preservation and write failure. Debug builds for CoreValidation, AOE and HelloWorld passed, and CoreValidation passed. Interactive editor restoration remains a manual check.
