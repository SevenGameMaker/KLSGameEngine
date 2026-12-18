KLSGameEngine — AoE4 RTS Gameplay Handoff (v7)
Current State Summary

The world infrastructure is complete (KLS_Core/KLS_Map2D/). The gameplay layer in examples/kls_AOE/ is functional end-to-end:

    Data-driven definitions via KLS_Registry. Game content database implements KLSI_GameDatabase, registered with the app. Engine calls initialize(app) at end of postCreate() and shutdown() at start of cleanup().

    Economy loop: Workers right-click a resource node → path → gather → global KLS_PlayerResources. UI reflects totals live.

    Movement: Formation-based group move, hierarchical A* pathfinding, terrain height tracking (units follow elevation).

    Placement: Ghost preview with terrain-aligned red/green box, terrain flattening (to the sampled center height, not sea level), NavigationObstacle occupancy reservation, mesh from m_MeshPath, KLSC_Selectable tag so the placed building is selectable.

    Selection: Ray-distance pick against entity bounds. All entity types pickable via KLSC_Selectable. Click + drag-box. Buildings and resources selectable.

    Type-aware GUI: DrawSelectionPanel groups by def ID and dispatches by component. DrawCommandGrid uses the ImGui token system for icon buttons, text fallback.

    Production: KLSC_ProductionQueue (max 5) + UpdateProduction ticks progress, spawns at building edge, finds a free spot near the rally via KLS_OccupancyManager::FindNearestFreeCell with an AnyUnitWithin filter, and queues a Move command to that spot. Spawn-at-rally with free-spot search works — workers fan out around the rally point instead of stacking.

    Terrain visuals: KLS_TerrainMeshBuilder builds heightfield geometry (3 LODs per submesh) and registers via registerRuntimeAsset after setStatus(KLSAS_LOADED).

    ImGui icons: opaque token system. KLS_ImGui::registerTexture(gpuTex) → resource set + token; resolver in frame() looks up m_TextureResources; unregisterTextureResource releases. Level_Game::m_IconImGuiTokens caches tokens per KLS_AssetId.

    World query layer: KLS_AOE_WorldQuery — FindNearest, FindAllInRadius, FindNearestResource, FindNearestDropOff, AnyUnitWithin. KLS_BuildingDef::m_AcceptsResources bitmask (1=Gold, 2=Wood, 4=Food); TownCenter default 0b111.

    Vulkan driver: ensureTextureDescriptor guards with ensureQuadResources(); writeTexture calls ensureTextureDescriptor(destination) at the end. Every GPU texture gets a descriptor set on upload.

    Occupancy grid ownership: KLS_OccupancyManager::m_grid is now KLS_Grid m_grid (by value, not const KLS_Grid&) — fixed a dangling-reference bug where the local occ_grid in Level_Game::create was destroyed after create() returned.

    Raycast fix: ScreenToTerrain resets have_prev = false on Unavailable tiles and requires have_prev && for the hit test, preventing stale prev_diff false hits. Snap in onMouseMoved uses KLS_FloorDiv instead of truncating /.

Locked Rules & Conventions

    Engine includes: <KLS_Core/KLS_Map2D/_Include/KLS_File.h>

    Game includes: #include "SomeFile.h"

    ECS access: level->getECSWorld(). Entity names must be unique.

    Camera: ImGui::GetMainViewport() for viewport rects. Y-up right-handed. Forward = q * (0,0,-1).

    Input: if (ImGui::GetIO().WantCaptureMouse) return false; at the top of every mouse handler.

    Tick rate: 20Hz inside Level_Game::preFrame() → m_CmdSys->Tick(0.05f).

    No exceptions. json::parse(str, nullptr, false) + j.is_discarded().

    Visual offsets: KLSC_TransformOffset applied only at entity creation. Never during simulation.

    Transform scale: m_ModelScale applied to KLSC_Transform.m_Scale. Ghost and placed building share the scale from KLS_BuildingDef.

    Entity ownership: every spawn goes through TrackEntity(e). unload() destroys all m_OwnedEntities. Camera is NOT tracked (app-owned).

    No KLSC_Unit on buildings/resources. Move/gather commands silently no-op for entities without KLSC_Unit.

    No occupancy writes for units. Occupancy = static blockers only (buildings, resources). Unit spacing at spawn uses the AnyUnitWithin filter; movement spacing is v2 local avoidance (deferred).

    ImGui textures: ImTextureID is an opaque token from KLS_ImGui::registerTextureResource / registerTexture, not a VkDescriptorSet.

    Command icon resolution: ResolveCommandIcons converts m_IconAssetPath → KLS_AssetId (KLSAT_TEXTURE_CPU — the source type, not GPU) → getAssetById for the runtime UUID → derived->request(KLSAT_TEXTURE_GPU, ...) for the derived GPU texture. Commands without an icon path leave m_IconDerivedUuid = 0 and use the text button.

    Grid ownership: KLS_OccupancyManager stores KLS_Grid by value. KLS_DynamicSpatialIndex still stores const KLS_Grid& m_grid — same dangling-reference hazard (see Next Steps).

    Spawn-at-rally: KLSC_ProductionQueue has m_RallyPoint + m_HasRallyPoint. placeBuilding sets default rally = buildPos + (halfSize + 4m). SpawnUnitCallback returns KLS_Entity. UpdateProduction spawns at edge → FindNearestFreeCell (radius 6, AnyUnitWithin filter) → QueueMoveCommand.

Files (current state)
Gameplay

    KLS_AOE_ECS.h — KLSC_Unit, KLSC_UnitCommand, KLSC_Building, KLSC_ResourceNode, KLSC_Gatherer, KLSC_Selectable, KLSC_ProductionQueue (with m_RallyPoint/m_HasRallyPoint), KLSC_TransformOffset, KLSC_PlayerOwner.

    KLS_AOE_DataDefinitions.h — KLS_UnitDef, KLS_BuildingDef (incl. m_AcceptsResources), KLS_ResourceDef, KLS_CommandDef (with m_IconAssetPath, m_TargetBuildingName, m_TargetUnitName), all inherit KLSI_Definition.

    KLS_AOE_Registry.h — KLSI_Definition + KLS_Registry (ForEachOfTypeMutable).

    KLS_AOE_GameDatabase.h/.cpp — implements KLSI_GameDatabase; defaults, JSON loader, ResolveAssetPaths, ResolveCommandIcons.

    KLS_AOE_Formation.h/.cpp — grid formation math.

    KLS_AOE_CommandSystem.h/.cpp — Move, Stop, Gather, Train commands. SetOccupancyManager. UpdateProduction spawn-at-rally with free-spot search.

    KLS_AOE_Interaction.h/.cpp — ScreenToTerrain (with have_prev fix), PickEntityFromRay, PickUnitAtPosition.

    KLS_AOE_WorldQuery.h/.cpp — FindNearest, FindAllInRadius, FindNearestResource, FindNearestDropOff, AnyUnitWithin.

    KLS_TerrainMeshBuilder.h/.cpp — heightfield → KLS_Mesh_CPU → registerRuntimeAsset.

    Level_Game.h, Level_Game.cpp, Level_Game_Creation.cpp, Level_Game_Events.cpp, Level_Game_GUI.cpp — split by concern. Level_Game::m_IconImGuiTokens caches icon tokens. spawnUnitAt returns KLS_Entity; spawnUnit delegates.

Engine (changes from earlier sessions)

    KLS_Core/_Include/KLS_GameDatabase.h — KLSI_GameDatabase interface.

    KLS_Core/_Include/KLS_Application.h — SetGameDatabase, GetGameDatabase, m_GameDatabase.

    KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h + .cpp — m_TextureResources, m_TextureTokenCache, m_NextTextureToken, registerTexture, registerTextureResource, unregisterTextureResource; resolver in frame(); cleanup() releases registered resources before the pipeline.

    KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Source/KLS_Driver_Vulkan.cpp — ensureTextureDescriptor guards with ensureQuadResources(); writeTexture calls ensureTextureDescriptor(destination) at the end.

    KLS_Core/KLS_Map2D/_Include/KLS_Occupancy.h — m_grid changed from const KLS_Grid& to KLS_Grid (by value) — fixed dangling reference.

    KLS_Core/KLS_Map2D/_Source/KLS_Occupancy.cpp — FindNearestFreeCell with spiral scan, extra-blocked filter.

Next Steps (implementation order)

    Fix KLS_DynamicSpatialIndex grid ownership. Same bug pattern as occupancy: const KLS_Grid& m_grid → KLS_Grid m_grid in KLS_DynamicSpatialIndex (header + constructor). Not currently triggered (the spatial index isn't wired into Level_Game), but it's a latent dangling reference. Do it before wiring the spatial index in.

    Terrain mesh refresh after ModifyElevation. After placeBuilding flattens the terrain at the build site, the visible terrain mesh was baked at load and still shows the pre-flatten heights — the building appears slightly above/below the visible surface. Fix: after ModifyElevation, rebuild the affected terrain tiles' meshes (KLS_TerrainMeshBuilder::CreateRuntimeMeshAsset with the updated heightfield) and swap the KLSC_Mesh asset on the terrain-visual entities for those tiles. The tile(s) affected are those overlapping the flatten radius (8m around the build site). Track the terrain-visual entities in a KLS_TerrainTileCoord → KLS_Entity map on Level_Game so the swap can find them.

    Gather-return loop. Currently workers deposit to the global resource counter at the resource node. In a real RTS, the worker carries up to m_CarryCapacity, walks to the nearest drop-off (KLS_WorldQuery::FindNearestDropOff), deposits, and returns to the resource until depleted (m_RemainingAmount <= 0). Add a Gathering sub-state (GoingToResource / Harvesting / ReturningToDropOff / Depositing) to KLSC_UnitCommand. Use FindNearestDropOff(world, db, pos, type) for the return trip.

    Player-selectable rally. Right-click with a building selected sets m_RallyPoint (m_HasRallyPoint = true). In onMMousePressed: if the primary selected entity is a building with a KLSC_ProductionQueue, raycast to terrain and set pq.m_RallyPoint — don't issue a Move. (Selection of buildings already works; this makes rally configurable.)

    Combat. KLSC_Health, KLSC_Attack, right-click enemy to attack (walk into range, deal damage on interval), destroy entity at 0 health. KLS_WorldQuery::FindNearest with an enemy filter, or pick-under-cursor.

    Fog of War. Gameplay-layer visibility grid (ADR-018): a KLS_VisibilityGrid on Level_Game tracking per-player visible cells, driven by unit m_SightRadius. The world spatial index is not filtered — the fog system consumes the query results and filters per player.

    Deferred refactor: move the icon token cache into KLS_DerivedAssetManager (was discussed). The game currently caches KLS_AssetId → ImTextureID in Level_Game::m_IconImGuiTokens. Hot-reloading a texture invalidates the token (the derived GPU texture rebuilds → new descriptor set → the cached token resolves to the old resource set). The right home is KLS_DerivedAssetManager::GetImGuiTextureId(KLS_UUID), with invalidation in rebuild(...). Not urgent while icons are static, but must be done before hot-reload testing.

Open Decisions (none — defaults locked)

    FindNearestFreeCell filter: std::function<bool(const KLS_AABB&)>; AnyUnitWithin from KLS_WorldQuery.

    Spawn radius search: 6 cells (6m) around the rally.

    Default rally: buildPos + (halfSize + 4m).

    Icon asset type: KLSAT_TEXTURE_CPU (source).

    Derived GPU lookup: derived->request(...) returns the derived UUID; use that (not the source UUID) for getStatus/get.

Known Fixes Applied (cumulative)

    ImGui WantCaptureMouse guard on mouse handlers.

    Unique entity names (Flecs).

    Camera raycast uses basis vectors (q * (0,0,-1)).

    Ghost box samples terrain height at 4 corners.

    Ghost validity: occupancy NavigationObstacle + terrain slope variance.

    KLSC_TransformOffset applied at creation only.

    Runtime mesh registration: setStatus(KLSAS_LOADED) before registerRuntimeAsset.

    Terrain mesh: 3 LODs per submesh, same index range.

    TrackEntity ownership — unload() destroys only owned entities; camera app-owned.

    ensureTextureDescriptor guards with ensureQuadResources(); writeTexture calls it at the end.

    ImGui icons use tokens (KLS_ImGui::registerTexture), not raw VkDescriptorSet. Level_Game caches tokens per KLS_AssetId.

    Icon asset type KLSAT_TEXTURE_CPU (not KLSAT_TEXTURE_GPU) at resolution.

    Derived GPU texture: use the derived UUID from request(), not the source UUID.

    ResolveCommandIcons skips request() for commands with empty m_IconAssetPath.

    KLS_OccupancyManager::m_grid changed to by-value KLS_Grid (fixed dangling reference → fixed the 977,172m free-spot garbage).

    ScreenToTerrain resets have_prev = false on Unavailable tiles; hit test requires have_prev && (prevents stale prev_diff false hits from producing huge coordinates).

    onMouseMoved snap uses KLS_FloorDiv instead of truncating division.

    placeBuilding samples terrain height before ModifyElevation, then flattens to that sampled height (was flattening to 0 then re-sampling → building at 0 while terrain was elsewhere → "above terrain").

    placeBuilding sets KLSC_Selectable{} on the building (was missing → couldn't select the placed building).

    KLSC_ProductionQueue has m_RallyPoint/m_HasRallyPoint; placeBuilding sets default rally; UpdateProduction spawns at edge → FindNearestFreeCell → QueueMoveCommand.

How to Pick Up Tomorrow

Paste this document. Start with Step 1 (KLS_DynamicSpatialIndex grid ownership — small, latent bug) then Step 2 (terrain mesh refresh after ModifyElevation — the visible "building above terrain" issue). Steps 3–6 are the gameplay features; Step 7 is the deferred refactor. No design work needed — the plan is locked.


my notes :
   i renamed the cameracontrol to KLS_System_CameraControl_Free and added KLS_System_CameraControl_RTS (for AoE4-style RTS camera). The RTS camera is a simple top-down view with WASD movement and mouse edge scrolling. It also supports zooming in/out with the mouse wheel. The free camera control remains for debugging purposes.













