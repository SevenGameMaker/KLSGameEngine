KLS_AOE — Construction, Command Queue, Resource Retarget: Final Handoff

// my note : 
we need trees to be able to be only 1 grid cell for occupancy.
currently it uses an int for sizex and sizez. so either we need to not make it an int, or dont duplicate the size. of course then others will need to be made bigger to look / work right.
KLS_ResourceDef tree;
        tree.m_ResourceType = KLS_ResourceType::Wood;
        tree.m_MaxAmount = 200;
        tree.m_MeshPath = "Meshes/hut7.obj";
        tree.m_ModelScale = 0.1f;
        tree.m_SizeX = 1;
        tree.m_SizeZ = 1;
        m_Registry.Register<KLS_ResourceDef>("Tree", tree);


All open questions resolved. This is the design to implement tomorrow.
Decisions locked in this round
#	Question	Decision
1	Drop carried on replace?	Yes — a replace command clears m_CarriedAmount / m_CarriedType (and hides the carry marker). Matches AoE.
2	Gather completion for the queue	Until depleted — gather loops node→drop-off→node until the node depletes; retarget tries a nearby node of the same type; only when that also fails (or carried is empty) does the gather order complete and the queue advance.
3	Site HUD text	Yes — "Waiting for builder" for Site; progress bar for UnderConstruction.
4	Build times	Per-building-type m_BuildTime (already on KLS_BuildingDef). TC 15 s, Barracks 10 s (set explicitly in InitializeDefaults). Same pattern for units: KLS_UnitDef::m_BuildTime — Worker 1 s, Soldier 3 s (set in InitializeDefaults). One-worker time; multiple workers stack.
5	UpdateBuilding range check	Include; re-path on fail. Worker out of range → re-path to the approach cell; if no path → Idle.

Also confirmed from the earlier round (unchanged):

    Three states: Site → UnderConstruction → Constructed. Site → UnderConstruction on first worker arrival (path done at approach).

    Site visual = the building's own mesh at m_ModelScale * 0.2; construction grows 0.2 → 1.0; constructed = m_ModelScale. Constants k_SiteScaleFraction = 0.2, k_ConstructStartFraction = 0.2 (equal — no pop).

    All building visual scaling is m_ModelScale-relative. One writer: WriteBuildingVisualScale.

    Build rate = dt / m_BuildTime per worker; multiple workers stack. No new unit stat.

    placeBuilding returns KLS_Entity; HandleBuildingPlacementClick queues Build to m_SelectedUnits.

    Gates: UpdateProduction + FindNearestDropOff require Constructed; command grid empty while unconstructed; selection panel shows progress.

    Node-depleted retarget: same resource type, radius 15 m, keep carried, re-path to the new node's approach; fallback to existing behaviour if none.

    Command queue: KLS_UnitOrder (POD) + KLSC_UnitCommandQueue (POD, fixed array, MAX_PENDING 8); replace clears queue + aborts current + drops carried; append pushes; advance pops next when current Idle; Shift = append (right-click and command buttons); Stop always replaces (shift ignored); Train stays on KLSC_ProductionQueue.

    Patrol: deferred (order type reserved in the enum, no state machine yet).

    Damage scale: deferred (needs health component); hook is WriteBuildingVisualScale.

    Animations: nothing now; KLS_UnitState is the source an animation system reads.

    KLS_CommandSystem variant-payload split: later, separate pass — do not fold into this work.

1. Building lifecycle
Component changes — KLS_AOE_ECS.h
cpp

enum class KLS_BuildingState : uint8_t
{
    Site,               // placed; no worker has arrived yet
    UnderConstruction,  // a worker arrived and progress is advancing
    Constructed,        // done, functional
};

struct KLSC_Building
{
    uint32_t m_DefId = 0;
    uint64_t m_OccupancyReservation = 0;

    KLS_BuildingState m_BuildState = KLS_BuildingState::Constructed;   // default = functional
    float m_BuildProgress = 0.0f;    // 0..1
    float m_BuildTime = 0.0f;        // total seconds for one worker; copied from def at placement
};

struct KLSC_UnitCommand
{
    // ... existing fields ...
    KLS_Entity m_TargetBuildingEntity = {};   // Build order: which building the worker is building
};

Default Constructed for backward compatibility (any building created without the site flow is immediately functional).
WriteBuildingVisualScale — the single scale writer
cpp

void KLS_CommandSystem::WriteBuildingVisualScale(
    KLS_Entity building, KLSC_Building& b, KLSC_Transform& t, const KLS_BuildingDef& bdef);

Computes t.m_Scale = bdef.m_ModelScale * fraction, where fraction is:

    Site → k_SiteScaleFraction (0.2)

    UnderConstruction → lerp(k_ConstructStartFraction, 1.0f, m_BuildProgress) (0.2 → 1.0)

    Constructed → 1.0f

No absolute scale anywhere — everything relative to m_ModelScale. The KLSC_TransformOffset (model offset) is untouched. Construction calls this helper every tick while growing; a future damage system will call it too (the helper will compose construction + health fractions). Nobody else writes t.m_Scale for buildings.

Constants on KLS_CommandSystem (or a small shared header):
cpp

static constexpr float k_SiteScaleFraction = 0.2f;
static constexpr float k_ConstructStartFraction = 0.2f;

placeBuilding changes (Level_Game_Creation.cpp)

    Signature: bool placeBuilding(...) → KLS_Entity placeBuilding(const std::string& typeName, float x, float z); returns the created building entity, {} on failure.

    After entity creation + occupancy reserve:
    cpp

    b.m_BuildState    = (bdef->m_BuildTime > 0.0f) ? KLS_BuildingState::Site : KLS_BuildingState::Constructed;
    b.m_BuildProgress = 0.0f;
    b.m_BuildTime     = bdef->m_BuildTime;

    Transform scale: bdef->m_ModelScale * (b.m_BuildState == Site ? KLS_CommandSystem::k_SiteScaleFraction : 1.0f).

    Everything else (flatten, terrain refresh, occupancy reservation, KLSC_PickBounds, KLSC_ProductionQueue with rally) as now.

    Return building.

HandleBuildingPlacementClick (Level_Game_Events.cpp)
cpp

const KLS::core::KLS_BuildingDef* bdef = m_Db->GetBuildingDef(m_BuildingPlacement.m_BuildingDefId);
if (bdef)
{
    KLS_Entity building = placeBuilding(bdef->m_Name, x, z);
    if (building.isValid())
        m_CmdSys->QueueBuildCommand(m_SelectedUnits, building);
}

m_SelectedUnits are the workers at that moment (Build is a Worker command). If the player selected no workers (edge case), QueueBuildCommand does nothing — the site sits in Site until someone builds it.
Gates

    UpdateProduction: if (building.m_BuildState != KLS_BuildingState::Constructed) return; — first line in the forEach<KLSC_ProductionQueue, KLSC_Transform, KLSC_Building> lambda.

    FindNearestDropOff (KLS_AOE_WorldQuery.cpp): predicate adds building.m_BuildState == KLS_BuildingState::Constructed.

    HUD selection panel: for a building Group with !m_Constructed → ImGui::Text("Waiting for builder") if m_BuildState == Site, else ImGui::ProgressBar(m_BuildProgress). (Group gains float m_BuildProgress, uint8_t m_BuildState — filled from the entity's KLSC_Building when building the groups.)

    HUD command grid: when primaryBuildingDef and the primary selected building is not Constructed → return early (no train buttons).

Build times — KLS_AOE_GameDatabase.cpp::InitializeDefaults

    Buildings: TC m_BuildTime = 15.0f; Barracks m_BuildTime = 10.0f (explicit; the def default 15 is overridden per building).

    Units: Worker m_BuildTime = 1.0f; Soldier m_BuildTime = 3.0f.

    LoadFromFile should also read build_time for units and buildings if present (JSON-tunable) — add to the existing units / buildings loops.

2. Worker build flow
New command

KLS_Command::Type → add Build:
cpp

enum class Type { Move, Stop, Gather, Train, Build } m_Type;

KLS_Command → add KLS_Entity m_TargetBuildingEntity = {};.

KLS_CommandSystem:
cpp

void QueueBuildCommand(const std::vector<KLS_Entity>& entities, KLS_Entity building_entity);

ProcessCommands — Build branch

For each worker entity: read the building's KLSC_Transform + KLSC_Building; building def from m_Db->GetBuildingDef(b.m_DefId); footprint half-extents from bdef->m_SizeX / m_SizeZ; approach cell via FindNearestFreeCell around building centre + (half_x + 1.5, 0, 0) with full-nav-cell footprint (wr = NAV_GRID_CELL_SIZE_UNITS / 2) and the unit-blocked callback (same pattern as ReturningToDropOff); FindPath(worker start → approach); set:
cpp

unitCmd.m_State = KLS_UnitState::Building;
unitCmd.m_TargetBuildingEntity = building;
unitCmd.m_PathLength = min(path.size(), MAX_PATH_WAYPOINTS);
unitCmd.m_Path = path;
unitCmd.m_CurrentPathIndex = (m_PathLength > 1) ? 1 : m_PathLength;

No path → KLS_WARN, continue (worker stays Idle).
UpdateMovement guard

Add && cmd.m_State != KLS_UnitState::Building — the worker walks to the approach under the Building state. When the path is exhausted and state is Building, UpdateMovement does nothing (no Idle transition — UpdateBuilding owns that).
UpdateBuilding(float delta_time) — new state machine

Called in KLS_CommandSystem::Tick — order: ProcessCommands → UpdateMovement → UpdateGathering → UpdateBuilding → UpdateProduction.
text

forEach<KLSC_Unit, KLSC_Transform, KLSC_UnitCommand>:
  if cmd.m_State != Building → skip
  if !cmd.m_TargetBuildingEntity.isValid() → Idle, skip
  read bT (KLSC_Transform), b (KLSC_Building) on the building
  if building missing → Idle, skip
  bdef = m_Db->GetBuildingDef(b.m_DefId); if !bdef → Idle, skip

  path_done = (m_PathLength == 0) || (m_CurrentPathIndex >= m_PathLength)
  if !path_done → return   // UpdateMovement is walking the worker to the approach

  // --- Worker is at the approach cell. Range check: still near the footprint? ---
  //   in_range = dist(worker, building centre) <= max(half_x, half_z) + unit.m_Radius + 1.5 m
  //   if !in_range:
  //       re-path to the approach cell (same approach-cell + FindPath logic as ProcessCommands Build)
  //       if a path is found → set path fields, return
  //       else → worker Idle, clear target, return

  // --- First arrival flips Site → UnderConstruction ---
  if b.m_BuildState == Site → b.m_BuildState = UnderConstruction

  // --- Advance progress ---
  if b.m_BuildState == UnderConstruction:
      b.m_BuildProgress += delta_time / max(b.m_BuildTime, 0.001f)
      if b.m_BuildProgress >= 1.0f:
          b.m_BuildProgress = 1.0f
          b.m_BuildState = Constructed
      WriteBuildingVisualScale(building, b, bT, *bdef)
      setComponent(building, b); setComponent(building, bT)

  // --- Worker done when the building is constructed ---
  if b.m_BuildState == Constructed:
      cmd.m_State = Idle; cmd.m_TargetBuildingEntity = {}
      setComponent(worker, cmd)

Multiple workers: all of them in Building state at the approach advance progress — they stack (N × dt / m_BuildTime). The Site → UnderConstruction flip happens once (first arrival). The range check + re-path means a worker nudged away (e.g. pushed off the approach) walks back instead of building from afar.
3. Node-depleted retarget + StartGoingToResource helper
Helper — KLS_CommandSystem::StartGoingToResource
cpp

bool StartGoingToResource(KLSC_UnitCommand& cmd, const KLSC_Unit& unit,
                          const KLSC_Transform& transform, KLS_Entity resourceEntity);

Does: read resource's KLSC_Transform → resPos; approach cell via FindNearestFreeCell around resPos (full-nav-cell footprint wr = NAV_GRID_CELL_SIZE_UNITS / 2, unit-blocked callback); FindPath(worker start → approach); on success set m_Destination = approach, m_Path/m_PathLength/m_CurrentPathIndex = (len>1)?1:len, m_GatherPhase = GoingToResource, m_TargetResourceEntity = resourceEntity, m_GatherTimer = 0. Returns false if no path.

Used by (replaces the four duplicated blocks):

    ProcessCommands Gather branch

    Depositing → GoingToResource leg

    ReturningToDropOff's debug-only branch (KLS_AOE_DEBUG_DEPOSIT_WITHOUT_DROPOFF)

    node-depleted retarget (new)

UpdateGathering → Harvesting — node depleted

Current code destroys the node when m_RemainingAmount <= 0. Change to:

    Before destroying: capture nodePos (from the resource's KLSC_Transform), nodeType = node.m_Type.

    Destroy the node (release m_OccupancyReservation, destroyEntity).

    Retarget: KLS_Entity next = KLS_WorldQuery::FindNearestResource(m_World, nodePos, nodeType, k_GatherRetargetRadius) with k_GatherRetargetRadius = 15.0f.

    If next.isValid():

        keep m_CarriedAmount / m_CarriedType;

        if (StartGoingToResource(cmd, unit, transform, next)) return; — worker walks to the new node's approach and harvests there.

        (If StartGoingToResource fails → fall through to the fallback below.)

    Fallback (no retarget node, or no path): carried > 0 → ReturningToDropOff; else Idle / GatherPhase = None.

The retarget is the "until depleted" semantics: a gather order doesn't complete at the first depleted node — it hops to the next nearby node of the same type; it completes only when there's no retarget node / no path and the worker ends Idle (with whatever fallback).
4. Command queue (per-unit pending orders)

Built after construction + retarget (same session or next — the design is fixed so it plugs in).
Types — KLS_AOE_ECS.h
cpp

struct KLS_UnitOrder
{
    enum class Type : uint8_t { Move, Stop, Gather, Patrol, Build };
    Type m_Type = Type::Move;
    KLS::KLS_WorldPos m_TargetPos = {};    // Move / Patrol A
    KLS::KLS_WorldPos m_TargetPos2 = {};   // Patrol B
    KLS_Entity m_TargetEntity = {};        // Gather (node) / Build (building) / Attack (target)
};

struct KLSC_UnitCommandQueue
{
    static constexpr uint8_t MAX_PENDING = 8;
    KLS_UnitOrder m_Pending[MAX_PENDING];
    uint8_t m_Count = 0;
};

Both POD — valid components. New component KLSC_UnitCommandQueue on units. KLSC_UnitCommand stays the "current execution" (state, path, gather phase, carried, m_TargetBuildingEntity, …).
Issued command vs per-unit order

    KLS_Command — the transient issued message (entity list + payload + append flag). Non-POD, never a component. ProcessCommands distributes it: for each entity, replace (clear queue + abort current + drop carried + start order) or append (push KLS_UnitOrder onto the queue).

    KLS_UnitOrder — the per-unit pending order (POD).

    Current execution — still KLSC_UnitCommand.

API

All Queue*Command methods gain bool append = false:
cpp

void QueueMoveCommand(const std::vector<KLS_Entity>& entities, const KLS::KLS_WorldPos& target_pos, bool append = false);
void QueueGatherCommand(const std::vector<KLS_Entity>& entities, KLS_Entity resource_entity, bool append = false);
void QueueStopCommand(const std::vector<KLS_Entity>& entities);          // always replaces; shift ignored
void QueueBuildCommand(const std::vector<KLS_Entity>& entities, KLS_Entity building_entity, bool append = false);
void QueuePatrolCommand(...);   // later

KLS_Command gains bool m_Append = false;.
Semantics

    Replace (append == false): clear the unit's KLSC_UnitCommandQueue; abort current (m_State = Idle, clear path, clear gather/build state); drop carried (m_CarriedAmount = 0, m_CarriedType = None — carry marker hides via the existing sync); start the new order as the current command.

    Append (append == true): push the order onto KLSC_UnitCommandQueue (if m_Count == MAX_PENDING → warn, drop). If the unit is currently Idle, the advance step pops it next tick.

    Stop — always replace semantics: clear queue + abort + Idle; no payload; shift ignored.

    Train — building's KLSC_ProductionQueue; not a unit order; unchanged (the KLS_Command::Type::Train branch as-is — it pushes onto KLSC_ProductionQueue).

    Shift detection — ImGui::GetIO().KeyShift read at input time:

        Level_Game::onRMousePressed → append = ImGui::GetIO().KeyShift passed to QueueMoveCommand / QueueGatherCommand.

        OnCommandButtonClicked (Build / Train / …) → same: shift → append = true.

        Right-click on a building → set rally: not a unit order — unchanged (sets KLSC_ProductionQueue::m_RallyPoint).

Advancement — AdvanceCommandQueues() (in Tick, after ProcessCommands, before the state machines)

For each unit with KLSC_UnitCommandQueue:
text

if current command is Idle (m_State == Idle) and queue.m_Count > 0:
    pop the front KLS_UnitOrder
    StartOrder(cmd, unit, transform, order)   // shared helper — same logic as the corresponding ProcessCommands branch:
        Move    → StartMove(cmd, unit, transform, targetPos)          (formation = single slot; group formation handled at issue time — each unit's order carries its own slot)
        Gather  → StartGoingToResource(cmd, unit, transform, targetResource)
        Build   → approach-cell + FindPath + set Building state + m_TargetBuildingEntity
        Stop    → Idle (shouldn't be queued — Stop always replaces; skip)

StartOrder is the single entry point for "begin this order for this unit" — used by ProcessCommands (for replace) and the advance step (for pop). Refactor ProcessCommands branches into these StartMove / StartGoingToResource / StartBuildOrder helpers so the logic isn't duplicated between issue-time and pop-time.

Group formation: GenerateGridFormation is computed once per issued Move command (in QueueMoveCommand / ProcessCommands at issue time — each unit's slot is written into its own KLS_UnitOrder::m_TargetPos before pushing). So a queued Move order carries that unit's specific slot — no formation recomputation at pop time.
Order completion → next

The state machines already go to KLS_UnitState::Idle when an order completes:

    Move: arrives → Idle.

    Gather: node depleted → retarget → (no more nodes) → ReturningToDropOff if carried → after deposit, GoingToResource to same node if still has resources — note: with retarget, the gather order is "until depleted" across the area; it completes (Idle) when there's no retarget node + no carried → Idle. Then advance pops the next order.

    Build: building Constructed → Idle.

    Patrol: never completes (loops) — terminal; next queued order never runs while patrolling.

The advance step runs each tick; when a unit goes Idle, the next tick it pops the next queued order. (One-tick latency — fine.)
5. HUD (KLS_AOE_GameHud)

    Selection panel: Group gains float m_BuildProgress and uint8_t m_BuildState (filled from the entity's KLSC_Building when building groups). For a building group:

        Site → ImGui::Text("Waiting for builder")

        UnderConstruction → ImGui::ProgressBar(m_BuildProgress, ImVec2(64, 12))

        Constructed → nothing extra (as now)

    Command grid: if primaryBuildingDef and the primary selected building's KLSC_Building::m_BuildState != Constructed → ImGui::EndChild(); return; (no train buttons while unconstructed).

    Shift on command buttons: OnCommandButtonClicked passes append = ImGui::GetIO().KeyShift (queue pass).

6. Files checklist
File	Change
KLS_AOE_ECS.h	KLS_BuildingState; KLSC_Building + m_BuildState/m_BuildProgress/m_BuildTime; KLSC_UnitCommand + m_TargetBuildingEntity; (queue pass) KLS_UnitOrder, KLSC_UnitCommandQueue
KLS_AOE_CommandSystem.h	QueueBuildCommand(entities, building, append=false); KLS_Command::Type::Build + m_TargetBuildingEntity (+ m_Append in queue pass); UpdateBuilding(dt); WriteBuildingVisualScale(...); StartGoingToResource(...); StartBuildOrder(...); scale-fraction constants
KLS_AOE_CommandSystem.cpp	Build branch in ProcessCommands; UpdateBuilding; UpdateMovement guard + Building; UpdateGathering retarget; StartGoingToResource refactor (Gather / Depositing→GoingToResource / retarget / debug branch); Tick adds UpdateBuilding; UpdateProduction gate; WriteBuildingVisualScale; (queue pass) append handling, AdvanceCommandQueues, StartOrder/StartMove/StartBuildOrder helpers
KLS_AOE_WorldQuery.cpp	FindNearestDropOff predicate + Constructed gate
Level_Game_Creation.cpp	placeBuilding → returns KLS_Entity, site-state init, site scale
Level_Game_Events.cpp	HandleBuildingPlacementClick → QueueBuildCommand(m_SelectedUnits, building); (queue pass) shift detection in onRMousePressed
KLS_AOE_GameHud.cpp	selection panel progress / "Waiting for builder"; command grid gate; (queue pass) shift on command button click
KLS_AOE_GameDatabase.cpp	InitializeDefaults: TC m_BuildTime = 15.0f, Barracks 10.0f; Worker 1.0f, Soldier 3.0f; LoadFromFile reads build_time for units + buildings

No new files, no build-system changes.
7. Implementation order (start of next session)

    KLS_BuildingState + component fields + KLSC_UnitCommand::m_TargetBuildingEntity + scale constants.

    WriteBuildingVisualScale.

    placeBuilding → entity return, site init, site scale.

    QueueBuildCommand + ProcessCommands Build branch + UpdateBuilding + UpdateMovement guard + Tick order.

    HandleBuildingPlacementClick → queue build.

    Gates: UpdateProduction, FindNearestDropOff, HUD selection panel + command grid.

    InitializeDefaults build times + LoadFromFile build_time.

    Test: place TC → site stub appears (small), workers walk + build → grows → Constructed → TC trains; TC selection shows progress; TC can't train while unconstructed.

    StartGoingToResource refactor + UpdateGathering node-depleted retarget (15 m, same type).

    Test: gather a tree to depletion → worker hops to nearest tree of same type; continues until area exhausted → returns/deposits/Idle.

    Command queue pass: KLS_UnitOrder + KLSC_UnitCommandQueue; append flag on queue methods + m_Append on KLS_Command; replace vs append in ProcessCommands; AdvanceCommandQueues + StartOrder/StartMove/StartBuildOrder; shift in onRMousePressed + OnCommandButtonClicked; group formation at issue time.

    Test: shift+right-click queues; plain right-click replaces; gather until depleted then next; build then move; stop clears all.

Then later (separate): Patrol; KLS_CommandSystem variant-payload split; damage scale (needs health component); animations.

That's the full design — all decisions resolved.