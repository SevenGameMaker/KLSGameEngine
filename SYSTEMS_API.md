# System API

## Registration

Override `bool registerSystems(KLS_SystemRegistrar&, std::string&)` in an application or level. The application hook runs in `postCreate` after engine services are ready. The level hook runs after `load` and is released before `unload`. Return false with an error to reject registration.

```cpp
bool MyApp::registerSystems(KLS::core::KLS_SystemRegistrar& systems, std::string& error)
{
    systems.add(std::make_shared<MyUpdateSystem>(this));
    return true;
}
```

Use `systems.add(system, KLS_RenderPreparationScope::SCENE)` or `VIEW` for preparation systems, and `systems.add(renderer)` for renderer modules. Registration installs the entire owner set atomically. Keep references in the level only when needed for access. Do not retain world pointers across level changes.

## Fixed updates

Register simulation systems with `systems.add(system, KLS_SystemPhase::FIXED_UPDATE, { "Predecessor" })` to run them in ordered fixed steps before variable `UPDATE` systems. Configure the step with `getSystemManager().setFixedStepSeconds(seconds)` during application creation. The default is 1/60 second. The manager accumulates elapsed time and runs the entire fixed schedule once per step. Each step has its own packet store. Packets do not cross phases.

Use the matching phase for name-based state requests, or use a system handle. The registration snapshot includes `m_Phase` for simulation systems. Paused simulation stepping advances by one configured fixed interval. Disabling or pausing every fixed system clears the accumulated remainder on the next update.

## Typed data

Override `describeDataflow` to declare `produces<T>()`, `require<T>()`, `optional<T>()`, or `appends<T>()`. The scheduler orders systems by packet type. Explicit `after` names provide ordering hints where no packet expresses the relationship. A missing required input suspends the consumer. Optional inputs can be absent. An executed producer with no items still publishes a valid empty channel.

Simulation callbacks access frame-owned packets through `context.m_Data`. Render preparation callbacks receive the packet store directly. Publish with `emplace<T>()` or `submit()` and read with `get<T>()`. Do not retain packet spans after the callback or use them across frames. Scene packets are shared read-only with view preparation. Simulation and rendering have separate packet stores.

A fallback system declares one `fallbackProduces<T>()`. It runs when the primary has not supplied that packet. Mesh visibility includes a no-cull fallback. Multiple ordinary producers require explicit append semantics.

## Runtime

Use `getSystemManager()` and its queued `requestAddSystem`, `requestRemoveSystem`, `requestSystemEnabled`, `requestSystemPaused`, preparation and renderer equivalents. Requests take effect at a frame boundary. Queue complete owned sets with `requestReplaceOwnerSet`. A true return from a queueing method means the request was accepted for processing. Invalid candidate sets are rejected at commit and logged.

`getRegisteredSystems()` returns a snapshot of committed registrations, including disabled and waiting systems. The readiness flag describes the current committed schedule. Request state changes on the application thread.

HelloWorld exposes the controls under the Windows menu. F10 restores the ImGui preparation system and renderer if disabled. Simulation pause keeps the UI and rendering active.
