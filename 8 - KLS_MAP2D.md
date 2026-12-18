KLSGameEngine
World Infrastructure — Production Engineering and Implementation Specification

Document version: 3.2
Status: Authoritative architectural and implementation specification
Project: KLSGameEngine
Language: C++
Initial platform: Windows x64
Future platform: Linux
Target application: Large-scale, modern RTS (Age of Empires IV-class)
Primary objectives: Performance, scalability, determinism, reliability, and extensibility

    Changelog from v3.1: Retargeted §0 reference hardware to i7-11700F / 16 GB RAM / RTX 3060 Ti. Reduced memory budgets in §0.4 to ensure the world system leaves ample headroom for the rest of the game. Reduced resident region target to 256 to fit the 16 GB constraint. Completed previously truncated sections (§13.7, §14 onward). Locked all remaining phase gates.

PART I — PROJECT DEFINITION
0. Target Envelope

Every architectural decision is validated against this envelope. If an ADR cannot meet these numbers, the ADR is wrong, not the envelope. The envelope may be revised only with a recorded decision in WORLD_DECISIONS.md and a re-run of the affected benchmarks.
0.1 Reference hardware
Component	Baseline
CPU	Intel Core i7-11700F (8c/16t, 2.5 GHz base / 4.9 GHz boost)
RAM	16 GB (3200 MT/s)
Storage	1.38 TB (1.18 TB used)
OS	Windows 10/11 x64
Compiler	MSVC 2022 (primary), Clang 17 (secondary)
Build	Release, LTO on, no fast-math for authoritative code
0.2 World and runtime budgets
Quantity	v1 Target	Hard Ceiling
World horizontal extent	64 km × 64 km	coordinate range limit
Addressable regions (256 m)	62,500	2^40
Resident regions	256	memory budget
Entities (dynamic, indexed)	25,000	100,000
Entities (static, indexed)	500,000	4,000,000
Persistent modification records	1,000,000	journal-limited
Concurrent path requests	1,000	JobSystem capacity

Decision [v3.2]: Resident region target reduced from 512 to 256. Rationale: 16 GB of total system RAM is the constraint. A 256-region residency provides 16.7 km² of active terrain (which is still roughly 4× the largest AoE4 map) while keeping memory footprint manageable.
Decision [v3.2]: Dynamic entities reduced to 25,000 and static objects to 500,000. AoE4 matches rarely exceed a few thousand units and ~10,000 static objects. These numbers provide a massive cushion for an RTS while ensuring we don't overtax the 11700F.
0.3 Per-frame budgets (16.6 ms frame, 8 ms world budget)
Operation	Budget
World tick (excluding user systems)	≤ 2.0 ms
Dynamic spatial index updates (25k entities, 10% moving)	≤ 1.0 ms
Local A* (≤ 256 m path, ≤ 1k expansions)	≤ 50 µs
Region activation (resident data only)	≤ 500 µs
Batched point query (10k queries)	≤ 1.0 ms
0.4 Memory budgets (default configuration)
Category	Budget
Resident terrain (256 regions @ 1 m)	≤ 128 MB
Resident navigation (256 regions @ 1 m)	≤ 64 MB
Dynamic spatial index (25k entities)	≤ 16 MB
Static BVH (500k objects)	≤ 64 MB
Occupancy grid (resident regions)	≤ 32 MB
Modification journal (in-memory window)	≤ 32 MB
Query scratch (per worker, 16 workers)	≤ 64 MB
Region directory + lifecycle	≤ 8 MB
Total world system	≤ 512 MB

Decision [v3.2]: Total world memory budget capped at 512 MB. On a 16 GB machine, leaving ~15.5 GB for OS, ECS, rendering, game logic, and audio is critical. The system must comfortably fit within 512 MB under default configuration.
0.5 Non-goals (explicit)

The system is not required to support, and must not be architected around:

    Non-RTS genres. (See §1.3.)

    Sub-micron coordinate precision.

    Worlds larger than the coordinate range limit.

    Real-time multiplayer lockstep at tick rates above 60 Hz.

    Console platforms in v1.

    Mobile platforms in v1.

    Multi-surface terrain, portals, or polygonal occupancy in v1. (See v1/v2 markers.)

0.6 Grid scale decisions [v3.1]

These are the locked default scales for an AoE4-class RTS. They are configurable per world, but these are the values the engine ships with and the values all benchmarks and budgets in this document assume. Changing any of them is a world-format migration.
System	Locked default	Rationale
Global coordinate scale	1,000,000 units/m (1 µm)	Precision headroom for large worlds; int64 range ±9.2e12 m
World region	256 m × 256 m	~4× largest AoE4 map at 256 resident; aligned to 2^8 m
Terrain tile	128 m × 128 m	Half a region; 129×129 samples at 1 m
Terrain sample spacing	1 m	AoE4-class terrain detail; 0.5 m and 2 m supported
Navigation cell	1 m	Matches terrain sample; independent but aligned by default
Dynamic spatial hash cell	4 m	~unit footprint; tuned for 25k moving entities
Occupancy cell	1 m	Matches nav cell; buildings snap to this
Static BVH leaf size	4 primitives	SAH-tuned; benchmarked in Phase 6
Large-object threshold	32 cells	Provisional; benchmarked in Phase 6

Why 1 m terrain/nav: AoE4 units are roughly 0.5–1 m in footprint, buildings snap to a ~1 m grid in practice, and walls/chokepoints are resolved at sub-building granularity. 1 m gives enough resolution for believable pathfinding through gates and around buildings without exploding cell counts. Do not change these mid-project.
1. Purpose

This document specifies the foundational world infrastructure for KLSGameEngine.

The objective is to create a high-performance world system capable of supporting a large, continuously addressable, procedurally generated world.

The world must support:

    Very large world coordinates.

    Sparse world allocation.

    Runtime-configurable spatial grids.

    Continuous object positioning.

    Terrain storage and querying.

    Deterministic procedural generation.

    Static and dynamic spatial indexing.

    Spatial occupancy and reservations.

    Navigation infrastructure and pathfinding.

    Persistent world modifications.

    Reliable saving and loading.

    Region streaming and memory management.

    Multithreaded processing.

    Efficient integration with the existing ECS and JobSystem.

The system is foundational engine infrastructure, not an RTS-specific collection of gameplay features.
1.1 Expected result

The finished system is a coherent, integrated subsystem — not a collection of unrelated prototypes. All subsystems agree on: world coordinates, spatial addressing, region identity, data ownership, entity references, versioning, thread-safety rules, persistence rules, modification notification, streaming and residency, and deterministic behavior.

The implementation supports the §0.2 entity and region counts without requiring the entire world to remain in memory.
1.2 Explicit exclusions

Outside scope: units and unit behavior, buildings and building behavior, combat, resources and resource collection, player management, teams and diplomacy, gameplay AI, game rules, selection behavior, rendering, animation, audio, user interface, game-specific interaction rules.

These systems will use the world infrastructure later.
1.3 Scope posture: "must not preclude" vs. "must support"

Where this document says a capability must be supported, it is a v1 requirement.

Where it says a capability must not be precluded, it is an extension-point requirement: v1 interfaces and data layouts leave room, but v1 does not implement it and does not pay runtime cost for it.

The system is not required to serve non-RTS genres. It is required not to make them impossible. Any ADR that adds v1 cost solely to serve a hypothetical non-RTS use is out of scope.
2. Requirements for the Programming AI
2.1 Engine audit (Phase 0)

Before changing source code, inspect the existing engine and produce WORLD_AUDIT.md containing:

    Existing project and directory structure (with paths).

    Existing core types and conventions (with file references).

    Existing JobSystem: API, worker model, cancellation, completion primitives.

    Existing ECS and Flecs integration: entity handle type, generation semantics, batch access API.

    Existing logging macros.

    Existing assertion/validation facilities.

    Existing allocators.

    Existing serialization facilities.

    Existing platform abstraction (file I/O, atomics, threads).

    Existing synchronization primitives.

    Existing test infrastructure and how to add tests.

    Existing build configurations and how to add a target.

    Existing lifecycle conventions (engine init/shutdown ordering).

    Existing KLS_Map2D and all files that reference it — to be deleted in Phase 0, not migrated.

Stop condition: The audit is complete when all 14 items are answered with file paths and a one-line reuse/new decision per facility. WORLD_AUDIT.md is committed before Phase 1. No user sign-off is required unless the audit identifies a genuine conflict (§2.4).

Phase 0 also deletes all existing KLS_Map2D code and its call sites. Deletion is part of Phase 0, not later cleanup. Any code depending on KLS_Map2D is deleted or stubbed to fail to compile — silence is not acceptable.

Reuse rules:

    Use the existing KLS JobSystem. Do not introduce another job scheduler.

    Use the existing ECS. Do not introduce another entity ownership system.

    Use existing logging and assertion facilities.

    Use existing platform abstractions.

    Do not silently install dependencies.

    Do not replace existing engine architecture without a documented reason in WORLD_DECISIONS.md.

2.2 Coding conventions

Follow KLSGameEngine conventions:

    Classes begin with KLS_.

    Interfaces begin with KLSI_.

    Components begin with KLSC_.

    Member variables begin with m_.

    Opening braces on the next line.

    No C++ exceptions.

    Explicit lifecycle management.

    Avoid unnecessary heap allocations.

    Avoid unnecessary virtual dispatch in performance-critical code.

    Avoid owning raw pointers.

    Prefer compact handles for cross-system references.

    Use existing logging macros and assertion/validation mechanisms.

2.3 Implementation rules

For every subsystem:

    Define responsibilities.

    Define authoritative data ownership.

    Define public interfaces.

    Define memory layout.

    Define concurrency rules (and add the row to Part VIII's Thread-Ownership Table).

    Implement it.

    Add unit tests.

    Add integration tests.

    Add benchmarks.

    Verify previously completed systems.

Do not leave placeholders in critical functionality. Do not report a subsystem complete until its implementation and tests exist.
2.4 Decision handling

If the existing engine creates a genuine conflict: identify it in WORLD_DECISIONS.md, explain the technical reason, propose the smallest compatible change, document the impact, and preserve intended behavior. Do not silently change architectural decisions. If an implementation detail is unspecified, choose the simplest high-performance solution consistent with this document and record the choice.
2.5 JobSystem capability assumption [v3.1]

This document assumes the existing KLS JobSystem provides: job submission with completion handles, explicit cancellation with observable states, job-local scratch storage (or per-worker allocators), a completion barrier primitive, and a way to associate user data with a job.

Phase 0 must verify these assumptions. If any is missing, propose the smallest extension in WORLD_DECISIONS.md before Phase 4 begins.
PART II — FUNDAMENTAL ARCHITECTURE
3. Core World Model
3.1 Continuous world

The world is a continuous 3D coordinate space. Objects occupy arbitrary positions and are not required to align with grids. A spatial grid is an organizational and query mechanism, not the definition of the world. The world never depends on a universal gameplay grid.
3.2 Independent spatial organizations

Different subsystems may use different spatial resolutions. See §0.6 for locked defaults. Grid dimensions are configurable per world. One subsystem's dimensions never dictate another's.
3.3 Sparse world

The following concepts remain distinct:

    Addressable: a coordinate can be represented.

    Known: the region is registered.

    Generated: procedural baseline data exists.

    Persisted: durable data exists.

    Resident: data is currently in memory.

    Active: data is currently participating in runtime processing.

    Unloaded: data is not resident.

An unallocated region is not an invalid region.
3.4 Authoritative ownership
Data	Authority
Entity components	ECS
Entity transforms	ECS (existing transform authority)
Terrain elevation	Terrain subsystem
Terrain surface properties	Terrain subsystem
Dynamic spatial lookup	Spatial index
Static spatial lookup	Spatial index
Occupancy records	Occupancy subsystem
Navigation representation	Navigation subsystem
Persistent world modifications	Modification/persistence subsystem
Region residency	Region manager
World seed and generator identity	World definition
Entity visibility / fog of war	Gameplay layer (see ADR-018)
4. ADR-001 — Global Coordinate System (v1 mandatory)

Decision: Signed 64-bit fixed-point integer coordinates are the authoritative global world representation.
4.1 Coordinate axes

Right-handed, matching existing engine conventions: X (horizontal), Y (vertical), Z (horizontal).
4.2 Coordinate representation

Three signed 64-bit integers. Scale: 1,000,000 units per meter (1 unit = 1 µm). Range: approx ±9.2 × 10¹² m. The coordinate type provides construction, comparison, addition, subtraction, safe conversion, range validation, serialization, distance operations, floor division, and floor modulo.
4.3 Intermediate arithmetic type

Decision: All coordinate arithmetic that can overflow int64 (distance, area, cell mapping across large spans, coordinate subtraction) uses a defined 128-bit intermediate type KLS_i128 / KLS_u128. On MSVC use __int128 where available; otherwise a minimal two-word implementation.
4.4 Floating-point conversion

Floating-point is permitted only for local operations relative to an explicit origin: subtract origin from global integer, convert difference to float, compute locally. Never convert an absolute world coordinate directly to float.
4.5 Negative coordinates and floor semantics

All spatial mapping uses mathematical floor division. Half-open intervals [min, max) everywhere.
4.6 Precision and overflow

All conversions have documented rounding (round-half-away-from-zero for boundaries, truncate-toward-negative-infinity for floor). Distance computations use KLS_i128. Reject coordinates outside supported range. Never silently wrap.
4.7 Serialization

Serialize coordinate fields explicitly, little-endian. Coordinate scale and format version are part of world metadata.
5. ADR-002 — Sparse Region Addressing (v1 mandatory)

Decision: Sparse horizontal region hierarchy, independent of subsystem grids.
5.1 Region dimensions

    X: 256 m. Z: 256 m. Y: full supported vertical range.

    Region dimensions are a world-format parameter, fixed after creation.

5.2 Region identity

Signed integer (regionX, regionZ). Hash is only a lookup mechanism; collisions resolved by full-pair comparison.
5.3 Region directory

Uses striped locking — 64 mutexes indexed by hash(regionX, regionZ) & 63. Read-only lookup is lock-free against an immutable snapshot published by RCU-style swap; mutating operations take the stripe lock.
5.4 Region hierarchy

Individual region lookup, 8-neighbor lookup, implicit parent/aggregate identification (regionX >> k, regionZ >> k), enumeration over an area, and state queries. Parent nodes are computed arithmetically, not allocated.
5.5 Region boundary ownership

    Terrain: Shared boundary samples are owned by the tile with the lower (tileX, tileZ).

    Navigation: Explicit cross-region portal records (v2; see ADR-009).

    Spatial queries: Objects intersecting region bounds are included.

    Procedural generation: Boundary values derive from canonical world coordinates, never from generation order.

5.6 Vertical organization

v1 uses a single vertical layer. Region Y is [-2^31, 2^31) in millimeters. The region identity type reserves a layer field currently always 0 for future multi-layer worlds (caves, stacked structures).
6. ADR-003 — Runtime Spatial Grid Infrastructure (v1 mandatory)

Decision: Independent, runtime-configurable grid definitions per subsystem.
6.1 Grid definition

Includes: persistent grid ID, owning subsystem, world origin, cell width/depth, optional height, orientation (axis-aligned in v1), bounded status/extent, mapping version, config version. Zero, negative, or overflowing dimensions are rejected.
6.2 Grid identity

Persistent and globally unique. Two grids with different configurations have different identifiers.
6.3 Mapping

Deterministic functions for: world coordinate ↔ cell coordinate (floor division, KLS_i128), cell bounds (half-open), center, min/max, neighbor cells, enumeration over an area, validation.
6.4 Lifecycle

Configuration is immutable after creation. Changing dimensions/origin/orientation creates a new version. Dependent data is rebuilt before the new version becomes active.
6.5 Multiple grids

A subsystem may own multiple grids. Grid identity is always explicit. Cell coordinates from one grid are never assumed valid in another.
6.6 Runtime configuration

The world definition stores initial grid configurations. The world system validates them on creation and load. Configuration changes are persisted through modification and versioning mechanisms.
7. ADR-004 — World Data Ownership and Entity References (v1 mandatory)

Decision: ECS owns entities; world systems use stable handles.
7.1 Entity ownership

The world system does not create a competing entity registry. The ECS is authoritative for identity and components. World systems reference entities through a validated handle.
7.2 Handles
cpp

struct KLS_EntityHandle {
    uint32_t m_index;
    uint32_t m_generation;
};

Generation checking prevents stale handles. Raw ECS pointers are never stored in persistent spatial structures.
7.3 Transform ownership

The engine's transform authority remains authoritative. The spatial index stores derived bounds only. Transform changes update the spatial representation.
7.4 Batch access

Query results are compact handle arrays. API provides KLS_Span<const KLS_EntityHandle> output, caller-provided reusable buffers, and a batch component-access helper.
8. ADR-005 — Gameplay-Agnostic Spatial Queries (v1 mandatory)

Decision: Spatial infrastructure returns candidates; it does not implement gameplay filtering.
8.1 Query types (v1)

Point, Radius, AABB, Overlap with footprint, Nearest-N, Region, Ray/Segment.
8.2 Contract

    Returns compact handles. Caller performs exact filtering.

    No mandatory heap allocation per query (caller buffer or per-worker scratch).

    Deduplication when objects occupy multiple cells.

8.3 Prohibited concepts

The world infrastructure must not contain: player, team, friendly, hostile, unit type, building type, selection group, combat category, visibility state.
8.4 Downstream filtering support

Compact handles, batch result buffers, optional low-overhead caller filter callback, efficient ECS batch access, early rejection by bounds, and deduplication.
PART III — TERRAIN AND SPATIAL SYSTEMS
9. ADR-006 — Terrain Architecture (v1 mandatory; multi-surface deferred to v2)

Decision: Tiled heightfield terrain, with an extension path for multiple surfaces.
9.1 Primary representation (v1)

Heightfield: height(x, z). Suitable for outdoor RTS terrain.
9.2 Extension path (v2)

Bridges, tunnels, caves, overhangs. Every v1 terrain query takes a KLS_TerrainLayer parameter (always 0 in v1) to leave room for multi-layer without changing call signatures.
9.3 Terrain tiles

    Tile: 128 m × 128 m.

    Sample spacing: 1 m default (0.5 m and 2 m supported).

    129 × 129 samples per tile (both boundaries represented).

    Tile dimensions are independent of region dimensions.

9.4 Sample representation

Elevation: signed 32-bit millimeters. Authoritative data is integer, never float.
9.5 Terrain data per tile

Elevation (int32), surface ID (uint16), classification (uint8), flags (uint8), modification overlay (sparse), version. Derived values (slope, normals) are rebuildable and never serialized as authoritative.
9.6 Boundaries

Shared boundary samples are identical by construction. The tile with lower (tileX, tileZ) owns the boundary. Generation order cannot affect boundary values.
9.7 Queries

Elevation, surface classification, tile lookup, bounds, slope, bilinear height interpolation, sample retrieval, data version. Queries return explicit status: Available, Unavailable, OutsideRange. Never silently return zero elevation for missing data.
9.8 Derived data

Versioned against the authoritative tile. Tile changes invalidate only affected derived data. No global rebuilds.
10. ADR-007 — Static and Dynamic Spatial Indexing (v1 mandatory)

Decision: Hybrid — dynamic spatial hash + static BVH + region-level filtering.
10.1 Dynamic spatial hash

    Cell: 4 m × 4 m horizontal.

    Entities registered by world-space bounds; may occupy multiple cells.

    Operations: insert, remove, update, bounds change, query, batch update, region transition, destruction, stale handle detection.

10.2 Multi-cell and large objects

    Objects spanning multiple cells are represented in every relevant cell unless they exceed the threshold.

    Large-object threshold: objects occupying > 32 cells are inserted into a separate KLS_LargeObjectList and checked by linear scan during queries. Benchmarked in Phase 6.

10.3 Update efficiency

Track previous cell range. Only update membership when the range changes. Reusable storage; no per-update heap allocation.
10.4 Static BVH

    Built with binned SAH (16 bins, split along longest axis).

    Build: async, top-down, SAH-binned.

    Refit: not supported in v1. Static objects require a rebuild to move. If a static object must move, it is promoted to the dynamic index.

    Published via atomic pointer swap only after full validation. Old BVH retained until in-flight queries complete (epoch reclamation).

10.5 Region organization

Queries reject irrelevant regions before fine-grained work. Large queries never scan every entity in the world.
10.6 Query behavior

Caller-provided output buffers, optional early termination via max-result count, optional caller filter callback, deduplication, exact vs. broad-phase mode. Gameplay filtering is never inside the world subsystem.
10.7 Deduplication

Per-worker KLS_QueryVisitationMap keyed by (entityIndex, generation) with a generation counter per entry. No full clear between queries. Safe for concurrent queries.
10.8 Index consistency

Deleted entities are never returned. Stale handles detected. Creation, destruction, and transform changes have explicit update paths.
11. ADR-008 — Occupancy and Reservations (v1 mandatory)

Decision: Occupancy is separate from spatial querying and terrain.
11.1 Occupancy grid

Sparse, configurable cell size (default 1 m). Independent of terrain and navigation. Multiple records per cell.
11.2 Footprints (v1 scope)

Axis-aligned rectangles and oriented rectangles (v1 mandatory). Polygonal footprints are a v2 extension point; the footprint interface reserves a variant slot.
11.3 Record categories

    Persistent occupancy.

    Temporary reservation.

    Navigation obstacle.

    Restricted area.

11.4 Reservation records

Identifies: reservation handle, owner handle, footprint, creation tick, optional expiration tick, category, version. Expiration uses the engine's authoritative simulation tick, never wall-clock time.
11.5 Queries

IsOccupied, QueryOverlapping, QueryReservationConflicts, QueryCellRecords, Reserve, Release, UpdateFootprint, EnumerateAffectedCells.
11.6 Concurrency

Reservation creation is atomic with respect to conflicting reservations. Conflict resolution uses the stripe lock for the affected cell range; check-and-insert occurs under the lock, ordered by a deterministic sequence number.
12. ADR-009 — Navigation Architecture (v1: local A + region graph; portals and flow fields are v2)*

Decision: Hierarchical grid-based navigation.
12.1 Navigation grid

Cell: 1 m × 1 m default (0.5 m and 2 m supported). Independent of terrain sample spacing.
12.2 Navigation cell data

Walkable (uint8), terrain traversal cost (uint8), slope class (uint8), clearance class (uint8), elevation reference (int16 cm), connectivity mask (uint8), version.
12.3 Movement profiles

Data-driven: max slope, required clearance, max step height, terrain cost weights, traversal restrictions. The system does not know gameplay meaning of a profile.
12.4 Source of "blocked"

Walkability derives from terrain + occupancy records of category NavigationObstacle only. Reservations and general occupancy do not block navigation. Navigation queries occupancy for obstacle records, never reads gameplay state, never maintains a parallel "blocked" set.
12.5 Local pathfinding (v1)

A* on the navigation grid. Supports start/destination, movement profile, traversal costs, diagonal movement (corner-cut prevention), slope/clearance/obstacle constraints, unavailable-region handling, cancellation, result status. Priority queue is a binary heap over preallocated per-worker scratch (benchmarked against d-ary in Phase 8).
12.6 Regional hierarchy (v1)

Region-level graph: each region's nav grid is summarized into a graph node. Neighboring regions sharing ≥1 walkable passable cell pair get an edge. Cross-region paths use the region graph to route, then run local A* per region, stitching at boundaries via the first/last shared walkable cell. v1 does not claim optimal cross-region paths; it claims valid, complete paths with bounded expansion.
12.7 Cross-region paths

Unloaded regions return explicit statuses (RegionNotResident, RegionBlocked, RegionUnavailable). The system never silently treats an unloaded region as blocked or walkable.
12.8 Incremental updates

Terrain or obstacle changes invalidate only affected navigation data. No global rebuilds. Navigation data versioned against sources.
12.9 Shared navigation data (v2 extension points)

Shared regional routes, flow fields, distance fields, cached destination fields. v1 must not preclude these.
12.10 Asynchronous pathfinding

Path requests execute through the existing KLS JobSystem. Results are validated against current data versions before publication. Stale results are marked Stale or discarded.
12.11 Path to AoE4-class group movement (scheduling note)

v1 navigation is a shippable foundation, not a shippable group-movement solution. AoE4-class group movement requires flow fields, shared destination fields, local avoidance, and formation steering — all v2. Before gameplay teams build group movement on top of v1 nav, schedule v2 navigation (Phase 8.5). Recorded in WORLD_DECISIONS.md.
PART IV — PROCEDURAL GENERATION AND WORLD CHANGES
13. ADR-010 — Deterministic Procedural Generation (v1 mandatory)

Decision: Coordinate-derived, order-independent generation.
13.1 Determinism scope

Guaranteed: Same world definition produces bit-identical authoritative integer outputs (terrain elevation, surface ids, flags, nav walkability, obstacles) on supported platforms/compilers.
Not guaranteed: Bit-identical float intermediates or rendering outputs. Float-derived visuals are out of scope.
Supported: Windows x64 MSVC 2022 and Clang 17, Release. Bit-identical output is a test gate.
13.2 World seed and generator identity

Persisted: seed, generator id/version, config, coordinate format version, world format version, subsystem versions.
13.3 Random number generation

Counter-based KLS_GenRNG on Philox-4×32-10 with stream derivation: stream = hash(worldSeed, generatorVersion, subsystemId, canonicalCoordinate). No shared global random state. Streams independent per subsystem and coordinate.
13.4 Deterministic boundaries

Boundary values derive from canonical world coordinates, never from generation order.
13.5 Numerical determinism

Authoritative persistent generation uses deterministic integer or fixed-point operations. Float is quantized, algorithm versions controlled, no fast-math for authoritative generation.
13.6 Generator version compatibility

Loading never silently regenerates missing data using an incompatible generator. Either migrate or materialize baseline into persistent data before retiring an old generator. Never silently change existing world contents.
13.7 Non-determinism budget for derived floats

Derived floating-point values (normals, smooth shading inputs, float nav cost heuristics) may differ across compilers. However, any derived float that feeds an authoritative integer must pass through a quantization step whose implementation is bit-identical across supported compilers (e.g., a documented fixed-point rounding routine with integer intermediates). Quantized outputs are treated as authoritative.
13.8 Generator registry and configuration [v3.2]

The world definition stores the generator configuration as a versioned, serializable struct. The generator registry maps (generatorId, generatorVersion) to a generation function pointer. If a requested generator version is not registered, world loading fails with a clear error unless the affected baseline data is already materialized in persistent storage.
14. ADR-011 — Generated Baseline and Persistent Modifications (v1 mandatory)

Decision: Baseline and modifications are separate.
14.1 Baseline

Derived from world seed + generator version + config + canonical coordinates. Reproducible.
14.2 Modifications

Persistent changes made after baseline generation. Gameplay objects are owned by gameplay/ECS, not by this subsystem.
14.3 Modification records

Each identifies: modification id, target subsystem, affected world bounds, modification type, payload, version, persistent status, relevant source version.
14.4 Deletion semantics

Tombstones are supported. A deleted generated feature remains deleted after save, unload, reload.
14.5 Invalidation

Localized. Change notifications (see §21.1) drive dependent invalidation. No global invalidation for local changes.
14.6 Transactional publication

    Validate requested change.

    Identify affected data.

    Acquire write ownership.

    Construct new authoritative state.

    Update/invalidate derived data.

    Publish new version atomically.

    Record persistent modification.

    Notify dependent systems.
    Asynchronous work is allowed; readers continue seeing a consistent published version until publication.

PART V — MEMORY, CONCURRENCY, AND STREAMING
15. ADR-012 — Data-Oriented Memory Architecture (v1 mandatory)
15.1 General rules

Contiguous arrays, compact ids, SoA where fields are accessed independently, AoS where full records are processed together. Reusable scratch buffers, batch allocation, explicit lifetime. Do not apply SoA universally; choose layout by access pattern and benchmark.
15.2 Hot and cold data

Separate. Hot: cell ids, entity handles, bounds, terrain elevation, nav flags, region state. Cold: debug names, diagnostics, persistence bookkeeping.
15.3 Allocation

Pools for spatial entries, query scratch, navigation searches, region records, modification records, job-local temporary storage. Allocator ownership and lifetime are explicit.
15.4 Memory reclamation

Use epoch-based reclamation for structures with concurrent readers (region directory snapshots, published BVH, published terrain tiles). The engine provides a KLS_EpochReclaimer compatible with the KLS JobSystem. This is the single reclamation mechanism for world structures; do not mix in ad-hoc reference counting.
15.5 Memory budgets

Expose via ADR-017 diagnostics: total world memory, per-subsystem memory, resident region memory, derived cache memory, temporary job memory, persistent modification memory, spatial index memory. Configurable budgets per §0.4. The system can reduce derived cache residency without losing authoritative data.
16. ADR-013 — Multithreaded Execution (v1 mandatory)
16.1 No competing scheduler

Use the existing KLS JobSystem only.
16.2 Work types

Region generation, terrain generation, terrain derived data, static BVH build, navigation generation/rebuild, pathfinding, persistence serialization, region load/unload, cache construction.
16.3 Write ownership

Per Part VIII's Thread-Ownership Table. Preferred: partitioned ownership, independent region writes, job-local temp data, immutable snapshots, deferred commands, controlled publication. No unnecessary global locks.
16.4 Reader consistency

Readers observe consistent published state via immutable snapshots or versioned publication.
16.5 Job validity

Every async job captures its input versions. On completion, validate versions; discard, retry, or revalidate stale results. Never publish stale results.
16.6 Cancellation

Cancelled jobs never publish partial data. Temporary memory is reclaimed safely.
16.7 Determinism

Job execution order never affects authoritative world generation. No shared mutable RNG. No race-dependent insertion order. Where result ordering matters, a deterministic rule is defined.
17. ADR-014 — Region Lifecycle and Streaming (v1 mandatory)
17.1 Region lifecycle states

Unloaded → Requested → Loading → Generating → Resident → Active → Saving → Evicting → Failed. Transitions validated. Invalid transitions rejected and logged.
17.2 Independent subsystem residency

A region may have terrain resident while navigation is not. Subsystem data is owned by its subsystem; the region manager coordinates lifecycle but does not own data.
17.3 Streaming requests

Load, generate, activate, deactivate, save, evict, cancel, completion notification. Safe to issue from multiple threads.
17.4 Eviction

Before evicting authoritative modified data: ensure saved or journal-represented, ensure no active readers/jobs, ensure dependents invalidated/detached, release memory, update residency. Never discard unsaved persistent modifications.
17.5 Memory pressure

Configurable budgets and eviction priorities. Rebuildable derived data is evicted before authoritative data. The region manager assumes not all regions can remain resident.
PART VI — PERSISTENCE AND RELIABILITY
18. ADR-015 — World Persistence (v1 mandatory)

Decision: Versioned world definition + persistent modification journal + periodic snapshots + rebuildable caches.
18.1 World definition

Stores: world id, seed, generator id/version, world format version, coordinate format/scale, region dimensions, grid configurations, terrain config, navigation config, generation parameters, subsystem versions.
18.2 Persistent data

Authoritative data that cannot be safely reconstructed: modifications, terrain changes, deletion records, persistent subsystem records, materialized generated data where required, versioned metadata. Do not persist rebuildable caches unless measured loading benefit justifies it.
18.3 Derived caches

Versioned. A cache that does not match its source version is rejected and rebuilt.
18.4 Journal and snapshot granularity (v1 decision)

    Journal granularity: one record per committed modification. Records appended in publication order. Records carry the post-publication world version so replay can detect gaps.

    Snapshot trigger policy: a snapshot is taken when (a) the journal reaches 100,000 records since the last snapshot, or (b) elapsed simulation time since last snapshot reaches 10 minutes, or (c) an explicit SaveWorld() call is issued.

    Recovery: replay the most recent valid snapshot, then replay journal records with version > snapshot version. A gap in journal versions is a hard error.

18.5 Atomic save

    Write new data to temporary files.

    Flush per platform durability.

    Validate checksums and metadata.

    Publish files atomically where supported.

    Update the world manifest last.

    Retain the previous valid manifest until publication succeeds.

18.6 Checksums

Per-block checksums. Detect truncation, corruption, invalid versions, inconsistent records, invalid lengths, unsupported formats. Never deserialize unvalidated lengths into uncontrolled allocations.
18.7 Loading

Metadata load, region metadata load, lazy region data load, journal replay, cache validation, async loading, partial residency. Loading one region never requires loading the whole world.
18.8 Recovery

Identify the last valid snapshot, replay valid journal records, reject incomplete records, detect corruption, report recovery status, preserve last known valid world state. Never silently ignore persistent data corruption.
18.9 Version migration

Every persistent format has an explicit version. Migration functions for supported changes. Non-migratable formats fail with a clear error. Generator compatibility follows ADR-010.
PART VII — PERFORMANCE AND VALIDATION
19. ADR-016 — Performance Engineering (v1 mandatory)
19.1 Principles

Avoid unnecessary allocations, global locks, full-world scans, large copies, per-entity heap allocations in hot paths, unnecessary virtual dispatch. Use batching, cache-friendly storage, minimal synchronization, compact hot data, async for expensive rebuilds, localized invalidation.
19.2 Required benchmark categories

Coordinate/addressing; spatial indexing; terrain; navigation; persistence; streaming; concurrency.
19.3 Initial benchmark workloads
Workload	Target scale
Dynamic entities	1,000 / 10,000 / 25,000
Static objects	100,000 / 500,000
Spatial queries	10,000 per batch
Navigation requests	1,000
Region operations	1,000
Persistent modifications	1,000
Addressable regions	10,000
Resident regions	256
Persistent records	1,000,000

Each benchmark records: CPU, RAM, compiler, build config, worker count, data distribution, operation count, median, p95, p99, max, allocation count, memory consumption. Reports stored in WORLD_PERFORMANCE.md.
19.4 Performance acceptance

No performance claim from a single timing measurement. Repeatable runs; compare against recorded baseline; regressions investigated and documented.
19.5 Performance gates

Final numerical acceptance targets are the §0.3 per-frame budgets, measured on the §0.1 reference hardware. §0.3 may be revised only with a recorded decision and a re-run of the affected benchmarks.
20. ADR-017 — Diagnostics and Instrumentation (v1 mandatory)

Counters and timings for: region counts (all states), terrain/navigation/spatial/occupancy/cache memory, pending/completed/failed/cancelled jobs, stale results, spatial query counts and candidate counts, navigation request counts and pathfinding expansions, region load/generation/save/load durations, allocation counts.

Instrumentation is inexpensive when disabled. No expensive logging in hot loops. Use existing KLS logging.
PART VIII — THREAD-OWNERSHIP TABLE

This table is the concurrency contract. Every structure crossing a thread boundary must appear here before implementation begins.
Structure	W	R	Sync	Pub
Region directory	region manager thread only	all workers	striped mutex (64) + epoch RCU	atomic pointer swap of immutable snapshot
Region record	owning region's lifecycle job	region manager, subsystem jobs	per-region mutex for state transitions	release-store; readers acquire-load
Terrain tile	single generation/modification job	any worker	none while immutable	immutable tile pointer via atomic swap; epoch reclaim
Terrain derived data	derived-data rebuild job	query threads	none while immutable	atomic swap; epoch reclaim
Dynamic spatial hash	partition by region-stripe; one writer per stripe	any worker	per-stripe RW mutex	in-place under stripe lock
Static BVH	build job only	any worker	none while immutable	atomic pointer swap; epoch reclaim
Occupancy grid	partition by cell-stripe; one writer per stripe	any worker	per-stripe mutex	in-place under lock
Navigation grid	single nav job per region	query workers, path jobs	none while immutable	atomic swap per region; epoch reclaim
Movement profiles	config load only	path jobs	none after load	published once before use
Path scratch (per worker)	owning worker	owning worker	none	n/a
Query visitation map (per worker)	owning worker	owning worker	none	n/a
Modification journal	modification-commit thread	snapshot thread, persistence job	append mutex; snapshot reads under shared lock	versioned append; snapshot reads stable prefix
World definition	load / explicit config change	all	none after load	published once before subsystem init
Published world version	commit thread	all	atomic monotonic counter	release-store on increment
Entity handle validity	ECS	all	ECS-provided	ECS-provided
Epoch reclaimer registry	any thread registering guards	reclamation thread	atomic refcount per epoch	standard epoch protocol

Rules:

    A structure not in this table is either thread-local or single-threaded.

    No structure uses both a mutex and RCU for the same field.

    Publication is always release-store / atomic-swap. Reads are always acquire-load.

PART IX — CROSS-SYSTEM CONTRACTS
21. Data Flow and Dependencies
System	Depends on
Coordinates	None
Region addressing	Coordinates
Grid infrastructure	Coordinates
World definition	Coordinates, regions, grid definitions
Terrain	Coordinates, regions, world definition
Procedural generation	Coordinates, regions, world definition
Spatial index	Coordinates, regions, ECS handles
Occupancy	Coordinates, grid infrastructure, handles
Navigation	Terrain, coordinates, regions, occupancy (obstacle records only)
Modification system	Relevant authoritative subsystem interfaces
Persistence	World definition and authoritative subsystem serialization
Streaming	Regions, persistence, JobSystem
Diagnostics	All instrumented systems

Subsystems communicate through explicit interfaces or versioned change notifications. Navigation never modifies terrain. Spatial index never modifies ECS components. Persistence never becomes the runtime owner of subsystem data.
21.1 Change notifications

Includes: source subsystem, affected bounds or region ids, change category, new source version, relevant config version. Dependent systems determine staleness themselves. No global invalidation for local changes.
21.2 Versioning

Explicit versions for: world definition, region data, terrain tiles, navigation data, spatial snapshots, occupancy data, grid configurations, persistent modifications. Derived structures record the versions of their authoritative inputs.
22. ADR-018 — Visibility and Fog-of-War Contract [v3.1]

Decision: Visibility is a gameplay-layer concern, not world infrastructure.
22.1 Rationale

Fog of war is the single most likely feature to leak into the world core and violate ADR-005. This ADR defines the boundary so it is not discovered late.
22.2 Contract

    The world infrastructure does not store, compute, or filter by visibility.

    Visibility is computed by a gameplay-layer system that consumes spatial query results and ECS components.

    If visibility needs a spatial acceleration structure (it likely will, for "units visible in a radius"), that structure lives in the gameplay layer and is built from ECS data, not from the world spatial index.

    The world infrastructure provides the hooks visibility needs: efficient radius queries, compact handles, batch ECS access, and versioned change notifications. It does not provide visibility itself.

22.3 What this prevents

A future "select only visible enemies" query from being pushed into the spatial index as a filter. ADR-005 already prohibits this, and ADR-018 makes the alternative explicit.
PART X — TESTING REQUIREMENTS
23. Automated Tests

Tests are required alongside implementation.
23.1 Coordinate tests

Zero, positive, negative, exact boundaries, before/after boundaries, large coordinates, min/max supported, overflow handling, serialization round trips, local-origin float conversion, KLS_i128 arithmetic correctness against a reference.
23.2 Region tests

Positive/negative region coordinates, exact boundaries, neighbor relationships, sparse creation, lookup, removal, concurrent lookup, hash collisions, region enumeration, vertical layer field always zero in v1.
23.3 Grid tests

0.5 m / 2 m / 10 m cells, different origins, different configs, negative coordinates, boundary mapping, grid version changes, invalid dimensions, coordinate→cell→bounds consistency.
23.4 Terrain tests

Tile creation, generation, shared boundaries (order-independence), height interpolation, negative coordinates, resolutions 0.5/1/2 m, modification, save/reload, missing region behavior, deterministic regeneration, layer-param always-0 behavior.
23.5 Spatial index tests

Insert, remove, update, movement within one cell, movement across cells, multi-cell objects, large objects (>32 cells), duplicate suppression, stale handles, deleted entities, dense queries, cross-region queries, concurrent readers, concurrent updates under the per-stripe lock model.
23.6 Occupancy tests

Multiple occupants, footprint overlap (AABB and oriented), reservation creation, conflicting reservations, release, expiration, concurrent reservation attempts (atomicity), negative coordinates, cell boundary behavior, polygonal footprint rejection in v1.
23.7 Navigation tests

Straight path, diagonal path, blocked path, narrow passage, slope restrictions, clearance, terrain cost, cross-region path (v1 region-graph stitching), unloaded region status, cancellation, stale result, local rebuild after modification, deterministic path result where required, nav-obstacle-only blocking (reservations do not block).
23.8 Procedural generation tests

Same seed → same output (bit-identical, all supported compilers), different seed → different output, different generation order → same output, different worker count → same output, neighboring region generation order, shared boundaries, generator version changes, persistent deletion of generated content, Philox stream derivation stability.
23.9 Persistence tests

Save/load, repeated save/load, partial region load, journal replay, corrupt data, truncated files, unsupported version, interrupted save, recovery, generator compatibility, modification persistence, cache rejection and rebuild, snapshot-trigger policy, journal-version gap detection.
23.10 Concurrency tests

Concurrent region generation, concurrent region reads, concurrent independent modifications, job cancellation, stale job completion, safe publication, epoch reclamation, repeated load/unload cycles, stress under ThreadSanitizer (Clang).
23.11 Integration smoke test [v3.1]

One end-to-end test that exercises: coordinate → region → grid → terrain query → spatial insert → spatial query → occupancy reserve → nav path → modification → save → load → query again, asserting end-to-end consistency. This is the single test that catches cross-subsystem contract drift.
PART XI — IMPLEMENTATION PLAN
24. Required Implementation Sequence
Phase 0 — Engine audit and KLS_Map2D removal

Deliver WORLD_AUDIT.md per §2.1. Delete all KLS_Map2D code and call sites. Stub or delete dependents so the build fails loudly if any remain. Exit gate: build succeeds with KLS_Map2D symbols absent; grep -r KLS_Map2D returns zero hits in source.
Phase 1 — Coordinates and addressing (v1)

Fixed-point coordinate type, KLS_i128, safe arithmetic, floor division/modulo, local float conversion, region coordinate type, region mapping, sparse region directory with striped locks + RCU, region identity/hashing, vertical layer field.
Phase 2 — Grid infrastructure (v1)

Grid definition, grid identifiers, configuration versioning, coordinate↔cell mapping, cell bounds, neighbor mapping, serialization.
Phase 3 — World definition and deterministic generation foundation (v1)

World metadata, seed handling, generator registry, Philox-based KLS_GenRNG, coordinate-derived streams, versioned config, deterministic test harness proving generation-order and worker-count independence.
Phase 4 — Memory and region lifecycle foundation (v1)

Region lifecycle states, region data ownership, allocation strategy, memory accounting, KLS_EpochReclaimer, JobSystem integration, region request/completion interfaces.
Phase 5 — Terrain (v1)

Tile representation, addressing, sample storage, elevation queries, bilinear interpolation, modification, derived-data versioning, deterministic generation, tile boundary consistency, layer param.
Phase 6 — Spatial indexing (v1)

Dynamic spatial hash (per-stripe locks), large-object list, static BVH (binned SAH, no refit), region-level filtering, stable handles, batch queries, query scratch, per-worker visitation dedup, update/removal paths.
Phase 7 — Occupancy (v1)

Sparse occupancy grid, AABB and oriented-rectangle footprints, multiple records per cell, reservation records, atomic reservation under stripe lock, expiration, release.
Phase 8 — Navigation (v1)

Navigation grid, cell data, movement profiles, terrain + nav-obstacle-record walkability, local A* with binary heap, region graph routing, cross-region stitching, versioned results, async path requests.
Phase 9 — Modification and invalidation (v1)

Modification records, transactional publication, tombstones, affected-region calculation, dependency invalidation, localized derived-data rebuild.
Phase 10 — Persistence (v1)

World definition serialization, region serialization, modification journal (record-per-commit), snapshots (N/T/explicit), atomic publication, checksums, recovery, version migration, generator compatibility.
Phase 11 — Streaming (v1)

Async load, generation requests, activation/deactivation, saving/eviction, memory budgets, independent subsystem residency, stale-job rejection.
Phase 12 — Performance and hardening (v1)

Full diagnostics, benchmark suite, stress tests, memory profiling, concurrency validation, persistence fault tests, performance regression baseline. Linux/Clang validation.
PART XII — FINAL ACCEPTANCE CRITERIA
25. Definition of Done
25.1 Architecture and correctness

Continuous world, globally addressable coordinates, sparse regions, multiple independent grids, no universal gameplay grid, explicit authoritative ownership, gameplay semantics excluded.
25.2 Measurable gates (tied to §0)

Measured on §0.1 reference hardware and recorded in WORLD_PERFORMANCE.md:
Gate	Threshold
World tick (excluding user systems)	≤ 2.0 ms
Dynamic index updates (25k entities, 10% moving)	≤ 1.0 ms
Local A* (≤ 256 m, ≤ 1k expansions)	≤ 50 µs
Region activation (resident data only)	≤ 500 µs
Batched point query (10k)	≤ 1.0 ms
Total world memory (default config)	≤ 512 MB
Determinism: bit-identical authoritative output across MSVC 2022 and Clang 17, Release	pass
ThreadSanitizer stress suite	zero reported races
Persistence fault-injection suite	100% recovery rate

If a gate cannot be met, the ADR that caused the miss is revisited, and the envelope in §0 is either met or revised with a recorded decision.
25.3 Determinism

Same seed + generator version → bit-identical authoritative output. Region generation order does not change results. Worker count does not change authoritative results. Shared boundaries consistent. Persistent modifications survive unload/reload. Deleted generated features do not reappear.
25.4 Spatial systems

Static and dynamic indexing work independently. Queries cross region boundaries correctly. Large bounds handled. Duplicate results prevented. Handles validated. Batch results efficiently filterable downstream.
25.5 Terrain and navigation

Terrain queries work at 0.5/1/2 m. Boundaries consistent. Modifications localized. Navigation independent resolution. Cross-region navigation works. Navigation invalidated correctly. Async results version-validated. Reservations do not block navigation; only nav-obstacle records do.
25.6 Persistence

Worlds save/load. Journal recovery works. Corrupt/unsupported data detected. Interrupted saves do not destroy the previous valid state. Generator version compatibility explicit. Derived caches safely rebuildable. Journal-gap detection works.
25.7 Concurrency

Existing JobSystem used. Authoritative writes have defined ownership (Part VIII). Readers see consistent published data. Stale jobs cannot publish. Memory not reclaimed while in use. Stress tests reveal no known data races.
25.8 Performance

Benchmarks exist for every major subsystem. Memory measurable. Hot paths avoid unnecessary allocation. Local queries scale with nearby data. Local changes do not trigger full-world rebuilds. Regressions detectable against recorded baseline.
25.9 Integration

Builds in the existing KLSGameEngine configuration. Existing engine functionality intact. No unnecessary external dependencies. No critical placeholder. Tests and benchmark reports available. KLS_Map2D fully removed.
PART XIII — INSTRUCTIONS TO THE IMPLEMENTING AI
26. Required Working Method
26.1 First response

Inspect the existing codebase. Do not immediately write code. Return: WORLD_AUDIT.md (per §2.1), existing systems to reuse, required new subsystems, integration risks, proposed source organization, conflicts with existing code, and a dependency-ordered implementation plan. Do not ask questions that can be answered by inspecting the code.
26.2 Living documents

Maintain as the project progresses: WORLD_ARCHITECTURE.md, WORLD_IMPLEMENTATION.md, WORLD_DECISIONS.md (ADR log with status field), WORLD_PROGRESS.md, WORLD_PERFORMANCE.md. Record completed work, remaining work, changed decisions, tests performed, benchmark results, known limitations, integration issues. Documents reflect actual implementation.
26.3 Do not make these mistakes

Do not:

    Build the world around one universal grid.

    Use floating-point absolute world coordinates.

    Allocate the entire world.

    Make world generation depend on thread execution order.

    Use shared global random state.

    Treat spatial indexing as entity ownership.

    Put player ownership, unit types, or visibility in the world system.

    Treat occupancy and spatial queries as the same thing.

    Let reservations block navigation (only nav-obstacle records do).

    Rebuild all navigation after a local change.

    Use a single global lock for all world operations.

    Allow stale asynchronous jobs to publish data.

    Discard unsaved modifications.

    Silently regenerate old worlds with new generator versions.

    Make persistent caches authoritative.

    Introduce a competing JobSystem.

    Keep any KLS_Map2D code past Phase 0.

    Implement v2 extension points in v1.

    Claim performance without benchmarks against §0.3.

26.4 Quality expectations

Suitable for long-term use in a serious C++ game engine. Prefer a small number of well-designed, highly optimized subsystems over many generic abstractions. Clear interfaces, explicit ownership, compact hot data, async expensive operations, fast common operations, safe/reliable uncommon operations. Test negative coordinates, boundaries, concurrency, persistence, and deterministic generation thoroughly.
26.5 Completion reporting

At the end of each phase, report: what was implemented, files added/changed, interfaces introduced, tests added, tests passed, benchmark results, memory impact, remaining work, deviations from this specification. Never report completion because the code compiles.
FINAL DESIGN PRINCIPLE

The world is not a grid. It is a continuous, globally addressable, sparse, procedurally generated spatial environment.

Regions organize the world. Specialized grids organize individual systems. The ECS owns entities. The terrain subsystem owns terrain. The spatial index accelerates spatial queries. Occupancy manages spatial use and reservations. Navigation derives traversability and connectivity. The modification system manages persistent changes. Persistence guarantees the world survives. The JobSystem provides asynchronous execution.

No subsystem is the authority for another subsystem's data.

The architecture is deterministic, measurable, efficient, and capable of growing without fundamental redesign — but only within the §0 Target Envelope. Beyond that envelope, the ADRs are revisited, not patched.

Build the foundational world system correctly first. Gameplay systems will be built on top of it later. v2 extension points remain extension points in v1.