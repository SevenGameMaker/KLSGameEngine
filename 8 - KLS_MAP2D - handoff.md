KLS_AOE — Handoff (2026-12-22)
Project state

AOE sample on KLS engine. Everything below is built, tested, working as of end of 2026-12-21.
Completed this cycle

    Command queue — per-unit KLSC_UnitCommandQueue (POD, fixed array, MAX_PENDING 8); Shift-append (KLS_EventHandler::IsKeyPressed for left/right shift) via m_Append on payloads; replace clears queue + aborts current + drops carried; AdvanceCommandQueues pops next when Idle; Stop clears; Train stays on KLSC_ProductionQueue. Group formation computed at issue time.

    Command variant split — KLS_Command = std::variant<KLS_CmdMove, KLS_CmdStop, KLS_CmdGather, KLS_CmdTrain, KLS_CmdBuild, KLS_CmdPatrol>; ProcessCommands → std::visit → HandleCommand overloads; StartOrder dispatches KLS_UnitOrder::Type → StartMove / StartGoingToResource / StartBuildOrder / StartPatrol.

    Patrol — two-point A↔B loop (KLS_UnitState::Patrolling); Patrol command button → two left-clicks (A then B) via KLS_AOE_PatrolPlacementState; right-click cancels; Shift appends; unit heads A first; route shown for selected patrolling units (debug m_ShowPatrolRoute); A marker + A→cursor preview while placing (always-on).

    Command ping — expanding/fading terrain ring on command clicks (green move, yellow gather, blue build/place, cyan patrol); KLS_AOE_CommandPing list in KLS_AOE_InputState::m_CommandPings; spawned via SpawnCommandPing; aged in preFrame; drawn unconditionally from the overlay (DrawCommandPings).

    Building construction — KLS_BuildingState (Site → UnderConstruction → Constructed); worker-built, multiple workers stack (m_BuildProgress += dt / m_BuildTime); WriteBuildingVisualScale (m_ModelScale-relative, k_SiteScaleFraction = k_ConstructStartFraction = 0.2); right-click a half-built building with workers selected re-issues Build (HandleBuildingClick); gates: UpdateProduction, FindNearestDropOff require Constructed; command grid disabled (BeginDisabled) while unconstructed; selection panel shows "Waiting for builder" / progress bar; placeBuilding returns KLS_Entity.

    Node-depleted retarget — same resource type, 15 m radius; StartGoingToResource helper shared by all gather legs; debug-deposit-without-dropoff ifdef removed.

    Data-driven — m_CarryCapacity on KLS_UnitDef; build times: TC 15 s, Barracks 10 s, Worker 1 s, Soldier 3 s; LoadFromFile reads build_time.

    Spawn exit-side selection — UpdateProduction chooses the building side closest to the rally with free-cell search (ChooseExitSpawnPoint behavior, side scoring); IsSpawnCellBlocked treats a cell as blocked if a unit is standing there or any Moving unit's m_Destination is there (fixes two units spawning to same rally cell).

    Unload/cleanup — unregister terrain runtime mesh assets on unload; reset placement/patrol/input/pings/accumulator on unload; m_Hud.reset() / m_DebugOverlay.reset() before deleting the managers they point to in cleanup.

Completed earlier (still holds)

    KLS_PlacementQuery (Map2D) — TestFootprint / TestFootprintAt; ghost, overlay, placeBuilding all use it.

    KLS_ECSWorldQuery (ECS) — generic templated FindNearest / FindAllInRadius; KLS_AOE_WorldQuery keeps FindNearestResource / FindNearestDropOff / AnyUnitWithin.

    KLS_ECSInteraction (ECS) — ScreenToTerrain, PickEntityFromRay; KLSC_Selectable, KLSC_PickBounds are engine components (KLS_ECSComponents.h).

    KLS_TerrainMeshBuilder moved to Map2D.

    KLS_AOE_GameHud — resource bar, selection panel (unit portraits / building progress), command grid, OnCommandButtonClicked callback.

    KLS_AOE_GameDebugOverlay — per-overlay functions + m_Show* flags + DrawToggleWindow; shared BuildProjection; SampleTerrainHeight; includes occupancy/placement grid, hovered cell, ghost outline, rally line, entity bounds, patrol route (debug), patrol placement preview (always-on), command pings (always-on), selection rectangle.

    Navigation: parent-walk -1 sentinel fixed (no sentinel — loop until no parent); FindPath tries local A* first, falls back to region route only if local fails.

    Camera: RMB = commands, MMB = pan (with k_CameraDragBit = 1u << 12, m_MouseDeltaX/Y accumulate, prev-cursor captured before overwrite); WASD/QE/Shift → RTS camera input mask. Current pitch −0.7, yaw 0, distance 60.

    Nav walkability: KLS_NavigationManager::EvaluateCell(cx, cz, profile) returns KLS_NavBlock { None, TerrainUnavailable, Occupied, TooSteep }; IsWalkable is a wrapper; cell occupancy inset 0.1 m. Overlay grid colors: red occupied, grey no terrain, orange too steep to walk (selected unit's profile, fallback Worker), yellow too steep to build (reference building: placing, else TownCenter), green ok.

Open items (pick next)

Cleanups

    KLS_ECSWorld::update called twice per frame (KLS_LevelManager::frame() + KLS_Application::update() both call activeLevel->frame()).

    onLMouseReleased early-return on WantCaptureMouse leaves m_Input.m_IsDraggingBox set (drag from world → release over panel → box stuck).

    KLS_Check(x, msg, result) ignores result (always returns false).

    Optional renames: KLS_AOEApp → KLS_AOE_App, KLS_Level_Game_Types.h → Level_Game_Types.h, test files → KLS_AOE_Test*.

Gameplay (not built)

    Costs charging — KLS_CostDef m_Cost on defs exists; nothing charges it. Train / placeBuilding free. (Build times are wired.)

    Combat / attack — KLS_CommandType::Attack defined, Soldier's Attack button does nothing; needs KLSC_Health, attack order + state, damage, death. KLS_UnitState::Attacking reserved.

    Fog of war — m_SightRadius unused.

    Multi-point patrol (3+ waypoints looping) — 2-point only.

    Damage scale — needs KLSC_Health; hook is WriteBuildingVisualScale.

    Animations — KLS_UnitState / KLS_BuildingState are the source an animation system would read.

Conventions / gotchas

    AOE files/classes: KLS_AOE_*; levels Level_*; levels-specific file Level_Game_*.cpp.

    Game state structs in KLS_AOE_GameState.h (KLS_AOE_AssetState, KLS_AOE_GuiResourceState, KLS_AOE_InputState, KLS_AOE_BuildingPlacementState, KLS_AOE_PatrolPlacementState, KLS_AOE_CommandPing); owned by Level_Game; HUD/debug overlay get pointers.

    ECS components must be trivially copyable (POD) — no std::vector in components. KLS_UnitOrder / KLSC_UnitCommandQueue are POD; KLS_Command (issued) is not, lives in m_CommandQueue.

    KLSC_Transform fields are std::array: m_Translation[0..2], m_Rotation[0..3] (XYZW), m_Scale[0..2].

    KLS_WorldPos = { int64_t m_x, m_y, m_z } in coordinate units; 1 m = KLS::COORD_SCALE (1e6). World-metres ↔ units conversions use COORD_SCALE; KLS_FloorDiv for cell indices.

    KLS_PlacementQuery: TestFootprint(bounds) → KLS_PlacementResult { KLS_PlaceBlock m_Block } (None, TerrainUnavailable, TooSteep, Occupied).

    Nav grid cell 1 m; occupancy grid cell 1 m; occupancy categories NavigationObstacle (buildings/resources), Reservation, Persistent, RestrictedArea; Reserve(owner, bounds, tick, duration, category); the owner handle is a synthetic counter (not the ECS entity).

    KLS_EventHandler::IsKeyPressed(KLS_KEYCODE) — static, "held" (PRESSED or DOWN).

    KLS_AOE_GameDebugOverlay: Draw() sequences overlays by m_Show* flags; DrawCommandPings() / DrawPatrolPlacementPreview() are unconditional (gameplay UI); toggle window in DrawToggleWindow().

    KLS_AOE_GameHud: Draw() draws command panel when selection non-empty; command grid disabled (ImGui::BeginDisabled) when primary selected building m_BuildState != Constructed.

Known build/test notes

    Recent rebuild: KLSGameEngine.lib builds clean; KLS_AOE builds clean after the variant split.

    Tested manually: shift-append move commands (soldier + workers), multiple workers building TC (faster than 1), construction progress + command grid disabled, patrol A↔B + route + placement preview, command pings on right-click / placement / patrol waypoints, gather cycle + node-depleted retarget, camera RMB/MMB split.

Where to start tomorrow

    Confirm the unload/cleanup patch built and level switching (Menu → Game → Menu → Game) doesn't leak terrain meshes / stale placement state.

    Then pick from Open items — recommendation: the small cleanups first (ECS double-update, drag-box stuck, KLS_Check), then costs charging (small gameplay, visible in resource bar), then combat.