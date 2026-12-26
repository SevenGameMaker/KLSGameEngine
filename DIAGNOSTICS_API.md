# Diagnostics API

`KLS_Application::getDiagnostics()` exposes the engine-owned service. Collection works without ImGui. Call `DrawDiagnosticsImGui` during an ImGui frame to show the optional shared panel.

## Collection levels

- Off returns an empty snapshot and stops recording.
- Basic collects counters, events, and system state.
- Timing adds CPU and GPU durations and bounded sample histories.
- Detailed adds per-system input and output packet counts to Timing.

The default is Basic. Use `setLevel` to change it at runtime. The legacy `setVerbose(true)` enables Timing and periodic render summaries.

## Recording

Register a metric once and cache its ID. IDs remain valid until the service is destroyed, including after a reset.

```cpp
auto& diagnostics = app.getDiagnostics();
const auto timer = diagnostics.registerMetric("Game", "Update",
    KLS::core::KLS_DiagnosticUnit::MILLISECONDS, KLS::core::KLS_DiagnosticDomain::CPU);
{
    KLS::core::KLS_DiagnosticScope scope(&diagnostics, timer, frameIndex);
    // Work
}
```

Use `record(id, value, frameIndex)` for gauges and counters sampled per frame. Averages and maxima cover samples since reset. Percentiles cover the most recent 600 samples. GPU frame indices refer to the submission that completed, which can be older than the current frame.

Events retain the most recent 256 entries. Add application-specific events with `event`. Use `resetMetrics` to reset all metrics or a category prefix. Event history is unaffected.

## Providers and threading

Metric registration, recording and events are synchronized. Snapshots with engine providers must be requested on the application thread. Providers run synchronously while the provider registry is locked. Do not add or remove providers from a provider callback. Remove a provider before destroying anything it references.

```cpp
auto provider = diagnostics.addProvider([](KLS::core::KLS_DiagnosticSnapshot& snapshot)
{
    // Append application-specific diagnostic system information.
});
diagnostics.removeProvider(provider);
```

System state and dependency descriptions are computed from the committed schedule. Execution and skip counts are per registration and include fixed steps and per-view preparation calls. Renderer timing covers individual module callbacks as well as the separate overall frame graph metric. Renderer calls can include graph contribution and per-view updates. Asset catalog queries remain in the asset manager because they expose domain-specific records.

## Example panels

In AOE, press F8 to toggle Engine Diagnostics. The window opens by default. The F9 systems window also has an Engine diagnostics checkbox. In HelloWorld, use Windows > Engine diagnostics. Collection level and metric reset are available in the shared panel.

## Pipeline graph

The shared Engine Diagnostics window includes a Pipeline Graph tab powered by Dear ImGui Node Editor. Use the phase filter and Fit graph to navigate. Node positions can be dragged for the current session. Connections are read-only. Green links indicate a ready producer and consumer in the committed schedule, and grey links indicate an unavailable path. This graph displays declared typed dependencies. Select a node to inspect its most recently observed execution, CPU timing and packet counts, and to request enable or pause changes when the application supplies a system manager. Changes take effect at the next system-manager commit boundary. Detailed collection is required for packet samples. Counts sum across invocations in the recorded frame, including fixed steps and views. Output counts are increases in channel size during the callback. A link shows the producer's sampled output, which may be shared by multiple consumers. The recorded frame may be older than the current frame when a system does not run. Explicit ordering constraints are not represented as links. IDs are deterministic for a system's phase, owner and name within a build, and packet IDs depend on compiler type names.

The addon is loaded from `_Externals/ImGui-Node-editor/imgui-node-editor-master`. Set `KLS_EXT_NODE_EDITOR` when configuring CMake if it is installed elsewhere.

### Graph navigation

Select a node and enable **Focus neighbors** to show its direct producers and consumers across phases. Choosing a phase exits neighborhood focus. Expand **Connections** in the node inspector to navigate to either endpoint. Hover or select a link to see its packet type, schedule availability and most recently sampled producer output. Link counts describe producer output and do not establish delivery to a particular consumer. Editor IDs remain deterministic when systems are added or removed. Node positions and the canvas view are saved between sessions.

### Layout storage

The default layout file is `KLS_PipelineGraph.json` in the working directory. Call `KLS::core::SetDiagnosticsGraphLayoutFile("MyGame_PipelineGraph.json")` before the graph is first drawn to select a file. Pass an empty string to disable persistence. AOE and HelloWorld use separate files. Positions for temporarily absent systems are retained. Layout files are local developer preferences and can be removed to restore the automatic layout. The panel reports read and write failures.

Invalid layout files are preserved and saving is disabled until the file is moved or removed and the application restarts. The layout storage is independently covered by CoreValidation.
