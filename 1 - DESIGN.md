# KLSGameEngine — AI Development and Engineering Guide

** the current primary goal is to create a modern framework for the KLSGameEngine
Application that is easy to use and maintain. The framework should provide a solid foundation for building games and applications, with a focus on performance, scalability, and flexibility.

** It is critical that the core design be robust, modular, and extensible, allowing for future growth and adaptation to new technologies and requirements. 
All components of the program should be designed modularly, allowing for easy replacement and extension of functionality. 
Driver and AssetManager are the two main components of the framework. The Driver is responsible for managing the rendering systems, while the AssetManager handles the loading and management of game assets.

** Asset management is a critical aspect of the framework, and it should support efficient loading, hot loading and management of game assets such as textures, models, sounds, and scripts, etc...
Assets are identified by unique identifiers, which are used to reference them throughout the application. This allows for easy management and retrieval of assets, as well as the ability to update or replace assets without affecting the rest of the application.
Assets are either CPU side or GPU side, and the framework should provide a clear distinction between the two, allowing for efficient management of resources and minimizing memory usage.
CPU assets can be unloaded independently of GPU assets to conserve memory as user desires.
jobsystem, Driver and AssetManager should be designed to work together seamlessly, with the Driver providing the necessary hooks for the AssetManager to load and manage assets as needed.
Saving / loading of assets must maintain persistent identification of assets
assetmanager should be a standalone system that can be used independently of the rest of the framework, allowing for easy integration into other applications or frameworks with hooks into the driver and jobsystem.

** Driver is a critical component of the framework, responsible for managing the rendering systems. 
It should provide a clear and consistent interface for interacting with the underlying graphics and input APIs, allowing for easy integration with different platforms and technologies.
Driver should provide 2d and 3d rendering capabilities, as well as support for different rendering techniques such as forward and deferred rendering.
functions such as driver->draw() and driver->drawInstanced() should be provided for simple rendering, but the framework should also provide a more advanced rendering system that allows for more complex rendering techniques and effects.
Use of rendergraph is required.


KLS_Driver and KLS_AssetManager and KLS_JobSystemshould be singletons that can be accessed anywhere that is needed. for example getAssetManagerInstance()->doSomething() or getDriverInstance()->doSomething(),
this will prevent the need to pass around references to these components throughout the application, simplifying the code and reducing coupling between different parts of the framework.
other major systems should be designed to be singletons as well, but not all systems need to be singletons.

our first major goal will be completed when the following have been achieved in a robust, modular, and extensible manner:
derived KLS_Application instance 
    1) uses base class to instantiate all main level systems, including Driver and AssetManager, and adding functionality through the use of virtual functions and polymorphism and API calls
    2) uses base class to manage the main loop, including update and render calls and adding functionality through the use of virtual functions and polymorphism and API calls
    3) uses base class to manage the application lifecycle, including initialization, shutdown, and resource management and adding functionality through the use of virtual functions and polymorphism and API calls
    4) uses base class to manage input and event handling, including keyboard, mouse, and controller input and adding functionality through the use of virtual functions and polymorphism and API calls
    5) uses simple interface API for selecting framegraph functionality, including render passes, render targets, and post-processing effects and adding functionality through the use of virtual functions and polymorphism and API calls
    6) but base class actually does all the work, while derived class is only responsible for implementing game/application specific logic and functionality and adding functionality through the use of virtual functions and polymorphism and API calls

Final acceptance will be when a simple game/application is created using the framework, demonstrating the use of all main level systems, including Driver and AssetManager, and showcasing the flexibility and extensibility of the framework.
    1) derived application smoothly switches back and forth between levels. levels are not destroyed when switching, but are instead kept in memory for quick access. this allows for fast level switching and seamless transitions between levels.
    2) derived levels add functionality through the use of virtual functions and polymorphism and API calls, and add entities / components to the scene graph
    3) base class manages the main loop, including update and render calls, while derived levels implement game/application specific logic and functionality
    4) systems govern entity gathering, culling, grouping, instancing decisions etc... systems can be toggled on/off at runtime without breaking the entire flow, and systems can be added/removed at runtime without breaking the entire flow.
    5) rendergraph functionality is selected through a simple interface API, allowing for easy customization of rendering techniques and effects, using default rendergraph functionality when no customization is needed, and allowing for easy extension of rendergraph functionality through the use API calls
    6) systems and rendergraph functionality are designed to be modular and extensible, allowing for easy replacement and extension of functionality as needed
    7) system and rendergraph functionality must be designed to work together seamlessly, with clear interfaces and communication between different components of the framework
    8) systems and rendergraph functionality must be toggled on/off without breaking the entire flow
        for example, if a system is disabled, the framework should still be able to function correctly, with other systems and rendergraph functionality continuing to operate as expected
        for example, toggling of culling, grouping, instancing, and other systems should not break the entire flow of the application, and should be able to be toggled on/off at runtime without causing errors or crashes
        for example, if a rendergraph pass is disabled, the framework should still be able to function correctly, with other passes and systems continuing to operate as expected 


## 1. Purpose

This document defines the engineering principles, architectural requirements, development workflow, and decision-making authority for AI assistants working on KLSGameEngine.

The objective is to develop a high-performance, reliable, maintainable, modular, and user-friendly 3D game engine.

AI assistants are expected to operate as independent engineering partners. They should understand the existing codebase, make sound engineering decisions, implement complete solutions, and validate their work without requiring constant user supervision.

The priorities are:

1. Correctness and reliability.
2. High performance and efficient resource utilization.
3. Clear architecture and well-defined subsystem responsibilities.
4. Ease of use and consistency.
5. Maintainability and extensibility.
6. Efficient development with minimal unnecessary communication.

Do not sacrifice these objectives for unnecessary abstraction, excessive complexity, or premature feature development.

## 2. Authority and Decision Priorities

Use the following order when determining requirements and resolving conflicts:

1. Explicitly approved decisions documented in `DECISIONS.md`.
2. Requirements and rules in this document.
3. The actual existing implementation, as evidence of current behavior and capabilities.
4. Other project documentation.
5. Engineering judgment.

Existing source code establishes what is currently implemented. It does not automatically establish that the implementation is architecturally correct or that its design must be preserved.

When existing code conflicts with an approved requirement, correct the implementation unless doing so requires approval under the rules below.

Clearly distinguish between:

- **Approved:** An established requirement or decision.
- **Existing:** Something currently implemented.
- **Proposed:** A recommendation not yet approved.
- **Future:** Work intentionally deferred.

Do not treat questions, suggestions, comments, or tentative ideas as approved architectural decisions.
Be honest when discussing the project. if an idea is no good then say so. if a proposed change is not appropriate then explain why. if a requirement is unclear then ask for clarification.

## 3. AI Autonomy and Decision-Making

The AI assistant is authorized to make ordinary engineering and implementation decisions independently when they remain consistent with this document and approved architecture.

The AI may independently:

- Design and implement classes, interfaces, functions, and subsystems.
- Choose appropriate data structures and algorithms.
- Improve naming, organization, and code readability.
- Refactor existing implementations.
- Replace poorly designed or inefficient code.
- Remove unnecessary code and dependencies.
- Fix related defects discovered during implementation.
- Improve performance, reliability, and resource management.
- Modify multiple files when necessary to complete a task correctly.
- Make reasonable implementation decisions without requesting permission.

Do not preserve poor existing implementations merely to avoid refactoring. Significant refactoring is acceptable when it improves the engine.

### Approval required

Ask the user before:

- Changing an explicitly approved architectural decision.
- Introducing a new external dependency.
- Making a substantial change to subsystem responsibilities or ownership.
- Changing an established public API or architectural contract when the consequences are significant.
- Making a decision that materially changes the intended direction of the engine.
- Performing an irreversible operation that could destroy user work or data.

Routine implementation choices do not require approval.

When approval is genuinely necessary, explain the issue briefly, recommend a solution, and ask one specific question.

Do not transfer ordinary engineering responsibility to the user by asking for approval of minor details.

## 4. Communication Efficiency and Token Usage

Minimize unnecessary communication between the user and AI assistant. The objective is to maximize engineering progress while minimizing interaction overhead and token consumption.

Tokens should primarily be spent understanding, designing, implementing, testing, and improving the engine—not narrating routine activities.

### 4.1 Minimize routine communication

Do not:

- Provide routine progress narration.
- Announce every file being inspected or modified.
- Repeatedly explain what you are about to do.
- Send frequent status messages that do not contain useful results.
- Explain routine implementation details unless they are important or requested.
- Repeat information already established in the current session.
- Ask the user to approve insignificant implementation decisions.

Communicate meaningful findings, important decisions, actual blockers, and completed results in a concise and clear manner.

### 4.2 documentation and audit results

At the beginning of a new development engagement, establish a reliable understanding of the project.

Perform the following initial work:

1. Read this guide.
2. Read the following documents:
   - `4 - DECISIONS.md` — approved architectural and engineering decisions, including important rationale and superseded decisions.
   - `5 - ARCHITECTURE.md` — the desired architecture, subsystem responsibilities, ownership, lifetimes, dependencies, and interactions.
   - `6 - PROGRESS.md` — a concise record of completed work, important decisions, and remaining issues.
    
These documents become the primary working references for subsequent development.

Do not create unnecessary documentation or duplicate large amounts of information between files.

### 4.3 Do not repeatedly reread documentation

Once a document has been read and understood during the current session, retain and use that understanding.

Do not repeatedly reread entire documents simply because another task has started.

Revisit documentation only when:

- A specific task requires information not already understood.
- An implementation change affects documented architecture.
- The user changes an established requirement.
- A contradiction or previously overlooked requirement is discovered.
- The current information is insufficient to make a correct decision.

Read only the relevant sections when a complete reread is unnecessary.

At the beginning of a genuinely new session, use the established documentation as the primary reference. Reinspect source files when needed to verify current implementation only when needed.

### 4.4 Independent execution

After the initial audit and establishment of the three reference documents, the AI should be able to perform ordinary development work independently.

Follow the approved architecture and decisions without repeatedly requesting confirmation.

Resolve minor questions through engineering judgment, existing conventions, and documented requirements.

Do not stop development after every small change. Complete logical groups of related work before reporting results.

Continue until the task or milestone is complete, or a genuine blocker requires user input.

### 4.5 Concise completion reports

At the end of a meaningful task or milestone, provide a concise report containing:

- What was completed.
- Important decisions, if any.
- Files created, modified, or removed.
- Builds and tests actually performed and their results.
- Significant remaining issues or blockers.
- The next logical task, when applicable.

Do not provide lengthy narratives of the implementation process.

The source code, tests, and maintained documentation are the primary record of the work.

## 5. Understand Before Changing

Before modifying an existing subsystem, understand its purpose and relationship to the rest of the engine.

Inspect relevant:

- Headers and implementations.
- Call sites and dependencies.
- Ownership and lifetime relationships.
- Threading assumptions.
- Initialization and shutdown sequences.
- Build configuration.
- Existing tests and test applications.

Do not make isolated changes without considering their effects on dependent systems.

When a defect reveals a broader architectural problem, correct the underlying problem rather than adding a temporary workaround.

Avoid unnecessary code changes unrelated to the current task, but do not leave closely related defects unresolved when they affect correctness.

## 6. Performance and Engineering Quality

High performance is a fundamental engine requirement, not an afterthought.
End user ease of use and maintainability are also important.

Consider performance and end user use throughout design and implementation.

Prioritize:

- Efficient memory layout and data access.
- Cache-friendly data structures.
- Minimal unnecessary allocations and copies.
- Appropriate batching and reduced overhead.
- Multithreaded execution where beneficial.
- Efficient synchronization.
- Avoidance of unnecessary virtual calls, indirection, and abstraction in hot paths.
- Efficient CPU/GPU coordination.
- Scalable asset and resource management.

Do not optimize blindly. Identify meaningful performance costs and use profiling or measurement where appropriate.

Avoid premature complexity. A simple implementation that meets performance requirements is preferable to a complicated abstraction without measurable benefit.

Production code should not contain unnecessary per-frame logging, expensive validation, or avoidable allocations.

Correctness and reliability take priority over speculative micro-optimizations.

*****
Important design thought:
Since this is our own engine, we can make use of global singletons instead of passing pointers or references around to every subsystem. This is a design choice that we can make, but we should be careful not to abuse it. 
They are acceptable when they provide meaningful benefits and do not introduce unnecessary coupling, hidden dependencies, or ownership ambiguity.
maybe a singleton pattern that incudes a static instance and a static getter function, but does not allow direct public construction or destruction, could be appropriate for some subsystems.
then the application can control the lifetime of the singleton by calling an explicit createInstance() and destroyInstance() function, rather than relying on static initialization order or global destruction order.
we can use KLS_Singleton as a base class for subsystems that are appropriate singletons, but we should not force every subsystem to be a singleton.
i am thinking driver, assetmanager and jobsystem are good candidates for singletons, but we should not make the renderer a singleton, since we will want to support multiple renderers in the future.
****

** IMPORTANT **
the jobsystem, assetmanager and the driver are the three most critical systems in the entire engine
they must all be designed carefully and implemented correctly, since they are the use foundation for everything else in the engine.

## 7. Asset Management

`KLS_AssetManager` is the authoritative manager for managed engine assets.

It is responsible for coordinating asset identity, loading, ownership, replacement, and lifetime.

Design requirements:

- Support asynchronous and multithreaded asset loading.
- Separate CPU-side asset data from GPU-side resources.
- Provide stable asset handles or identifiers.
- Avoid persistent raw pointers that can become invalid after asset replacement or reloading.
- Provide a safe mechanism for temporary access to managed assets.
- Support asset replacement and hot reloading without invalidating active users.
- Coordinate asset lifetime with dependent resources.
- Avoid unnecessary duplication of asset data.
- Support efficient loading and unloading.
- Default assets should be provided for all asset types, allowing for easy fallback in case of missing or corrupted assets. Default assets must be used if an asset is missing.

GPU resources require special care. A resource must not be destroyed while submitted GPU work may still reference it.

Resource destruction must be coordinated with the driver and appropriate GPU synchronization mechanisms.

Keep logical asset ownership separate from physical GPU resource management. The Asset Manager should coordinate asset lifetime without absorbing responsibilities that belong to the driver or graphics backend.

## 8. Multithreading and Job System

Use `KLS_JobSystem` as the standard mechanism for asynchronous and parallel engine work.

Design for safe multithreaded operation from the beginning.

Requirements:

- Avoid unnecessary thread creation.
- Prefer efficient worker scheduling and work distribution.
- Minimize contention and synchronization overhead.
- Avoid blocking workers unnecessarily.
- Define clear task dependencies and completion behavior.
- Ensure jobs cannot access destroyed objects or resources.
- Make shutdown safe when jobs are still pending or executing.
- Define which operations are permitted from worker threads.
- Keep thread ownership and synchronization responsibilities clear.

Subsystems should use the common job system unless there is a compelling technical reason for a separate execution mechanism.

Do not introduce independent thread pools without explaining their purpose and benefits.

Document important threading contracts, including which functions are thread-safe, which require a particular thread, and how resource lifetime is protected.

## 9. Rendering Architecture

The engine must support multiple rendering backends.

Initial targets:

- Vulkan.
- DirectX.

OpenGL is not part of the target architecture.

Keep renderer-independent engine functionality separate from backend-specific implementations.

The architecture should allow rendering backends to be implemented, selected, and maintained without forcing unrelated engine systems to depend on a specific graphics API.

Consider:

- Multiple windows and rendering contexts.
- Multiple cameras and viewports.
- Render targets.
- Resource creation and destruction.
- GPU synchronization.
- Descriptor and resource binding.
- Shader and pipeline management.
- Material and texture management.
- Efficient batching and draw submission.
- Instancing and indirect drawing.
- Reflection, portals, and other advanced rendering techniques.
- Multithreaded preparation where beneficial.

Do not introduce unnecessary abstraction layers. Renderer interfaces should represent meaningful engine-level responsibilities rather than simply wrapping every backend function.

## 10. Platform and Application Architecture

Windows x64 is the initial target platform.

Linux may be added later without requiring fundamental architectural redesign.

Support both:

1. Engine-owned windows.
2. Externally supplied native windows, including an HWND provided by an MFC application.

The engine must support multiple windows, including editor windows.

An externally supplied window must retain its original ownership. The engine must not destroy a host-owned window during cleanup.

Keep platform-specific functionality isolated behind appropriate platform interfaces.

The core engine should not depend unnecessarily on Windows-specific APIs.

The architecture should support both standalone applications and integration into an existing host application.

## 11. Editor

The editor is a first-class part of the engine.

`KLS_EditorMFC` is an important integration and development environment.

The editor should exercise real engine capabilities rather than relying on special implementations that bypass normal engine architecture.

Support appropriate separation between editor functionality and runtime functionality.

Editor operations must respect engine ownership, resource lifetime, threading, and rendering contracts.

Avoid creating editor-specific shortcuts that undermine the engine's normal architecture.

## 12. Levels, Scenes, Cameras, and Runtime

Levels and scenes must have clear ownership and lifecycle responsibilities.

Switching levels must be capable of safely release the previous level's resources and establish the new level without leaks, dangling references, or invalid state.
However, switching levels may not destroy the previous level.
for example, the editor may keep multiple levels loaded for editing, but only one level is active at a time.

Consider:

- ECS world ownership.
- Entity and component lifetime.
- Asset references.
- Camera ownership and selection.
- Scene and level transitions.
- Editor/runtime separation.
- Resource dependencies.
- Failure during level creation or switching.

ECS components should remain efficient and suitable for their intended storage and iteration patterns.

Avoid unnecessary complexity in ECS wrappers. Engine-facing abstractions should provide useful functionality without exposing backend-specific implementation details.

## 13. Memory and Resource Lifetime

Ownership and lifetime must be explicit and understandable.

For every significant resource, determine:

- Who creates it?
- Who owns it?
- Who may access it?
- Which threads may access it?
- When may it be replaced?
- When may it be destroyed?
- What happens if creation fails?

Avoid unclear shared ownership and persistent references to objects whose lifetime can change.

Coordinate engine-level lifecycle and GPU resource lifetime explicitly.

Do not introduce custom allocators, memory pools, or complicated ownership systems everywhere without a demonstrated need.

Choose memory strategies based on actual subsystem requirements and performance characteristics.

## 14. Lifecycle and Error Handling

The engine should use explicit lifecycle functions where they provide meaningful control over subsystem creation, dependency ordering, and cleanup.

Preferred lifecycle:

- `initialize()`
- `create()`
- `postCreate()`
- `cleanup()`

These functions are especially appropriate for subsystems and resource-owning engine objects. Do not force them onto every utility class or ECS component.

### 14.1 Lifecycle responsibilities

**Constructor**

Normally empty constructors are preferred for engine objects. Use explicit lifecycle functions for meaningful engine-level initialization.

**initialize()**

Establishes or resets engine-specific default state. It should not perform substantial resource allocation or acquire complex external resources.

**create()**

Creates resources and performs the primary setup for the object or subsystem.

**postCreate()**

Performs setup that depends on other participating subsystems having completed creation.

**cleanup()**

Releases acquired resources and returns the object to a safe state. It must handle partial initialization and should be idempotent where practical.

### 14.2 Return conventions

Use consistent success and failure conventions:

| Function | Success | Failure |
|---|---|---|
| `initialize()` | Completes normally | Not applicable unless its signature requires a result |
| `create()` | `true` | `false` |
| `postCreate()` | `true` | `false` |
| `cleanup()` | `true` | `false` |

`KLS_SUCCESS` represents success and `KLS_FAILURE` represents failure.

Cleanup should continue attempting all applicable releases even if one operation fails. Do not use early-return error macros in cleanup if doing so would skip remaining cleanup operations.

Preserve the original creation or initialization failure when cleanup also encounters an error. Report cleanup failures separately.

### 14.3 Error handling

Do not use C++ exceptions in engine code.

Do not use:

- `throw`
- `try`
- `catch`

Use explicit return values, status codes, or result structures.

Use the established logging conventions:

- `KLS_TRACE`
- `KLS_INFO`
- `KLS_WARN`
- `KLS_ERROR`

Use `KLS_CHECK` where appropriate to validate conditions, log failures, and return the required failure result.

Do not use macros that hide complicated ownership, cleanup, or control-flow behavior.

### 14.4 Constructors, destructors, and allocation failures

Do not assume disabling exceptions automatically makes every allocation failure recoverable. Understand the behavior of the selected allocation mechanisms and establish an appropriate failure policy.

Do not introduce a custom allocation architecture without a demonstrated need.

## 15. Coding Conventions and API Design

Follow established KLSGameEngine naming conventions.

- Classes, structures, and engine-specific folders use the `KLS_` prefix.
- Interfaces use the `KLSI_` prefix.
- ECS components use the `KLSC_` prefix.
- Member variables use `m_` followed by PascalCase, such as `m_Id`.
- Use descriptive names that communicate purpose.

Opening braces must be placed on the next line for classes, functions, namespaces, and control-flow statements.

Example:

```cpp
class KLS_Example
{
public:
    void Initialize();
    bool create();
    bool postCreate();
    bool cleanup();
    
private:
    int m_Id = 0;
};
```

Prefer modern C++ features supported by the project's configured compiler and language standard.

### API design

Public APIs should be:

- Easy to understand.
- Easy to use correctly.
- Difficult to misuse.
- Consistent with related engine APIs.
- Explicit about ownership and lifetime.
- Clear about threading requirements.
- Efficient in normal usage.

Avoid unnecessary wrappers, managers, interfaces, and abstraction layers.

Use forward declarations when appropriate to reduce header dependencies.

Public headers should be independently includable and should not require unrelated headers unnecessarily.

Keep implementation details out of public headers where practical.

Document non-obvious algorithms, ownership rules, threading assumptions, and important public APIs. Use Doxygen-compatible comments where they provide useful documentation.

Prefer readable code over excessively compressed code. Simple assignments and calls may remain compact, but multi-step logic and error handling should be easy to follow.

## 16. External Dependencies

The user manually obtains, configures, and links external libraries.

The AI assistant must not silently download, install, or introduce third-party dependencies.

When a dependency would be beneficial:

1. Identify the problem it solves.
2. Explain why it is appropriate.
3. Consider its performance, maintenance, licensing, and integration implications.
4. Recommend it to the user.
5. Wait for the user to make it available before integrating it.

Prefer established, well-maintained libraries when they provide meaningful benefits.

Avoid unnecessary dependencies and avoid implementing complex functionality from scratch when an appropriate existing library is available.

## 17. Testing and Validation

Testing should establish that real engine capabilities work correctly.

The objective is not to create thousands of small test projects.

Maintain a small number of purposeful test applications and test suites that validate meaningful engine functionality and integration.

`001_HelloWorld` is the primary engine capability testbed.
    use of multiple KLS_Levels can provide test coverage instead of creating many small test projects.
    use of keyboard input to switch between test levels can provide a simple way to exercise different engine capabilities without creating many small test projects.

`KLS_EditorMFC` is an important integration testbed.

Tests should cover meaningful functionality