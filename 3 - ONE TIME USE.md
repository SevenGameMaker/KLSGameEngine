# KLSGameEngine — Initial AI Setup and Codebase Audit

## Purpose

Perform the initial setup of the AI development environment for KLSGameEngine.

This is a one-time task. Its purpose is to establish a reliable understanding of the existing codebase, preserve our approved engineering decisions, document the actual architecture, and create a prioritized development plan.

The objective is to allow future AI sessions to continue development independently without repeatedly rediscovering the repository, revisiting settled decisions, or unnecessarily consuming tokens.

## 1. Required Instructions and Documentation

Before inspecting or modifying anything, read these two documents completely:

1. `1 - DESIGN.md`
2. `2 - CODEBASE_AUDIT.md`

Follow both documents.

`1 - DESIGN.md` establishes the engineering requirements, architectural direction, coding conventions, and authority granted to AI assistants.

`2 - CODEBASE_AUDIT.md` establishes the detailed inspection requirements, audit scope, documentation requirements, and completion criteria.

These documents are authoritative for this initial setup.

Do not substitute assumptions, previous AI descriptions, or undocumented preferences for their contents.

## 2. Inspect the Repository

Perform the comprehensive codebase audit specified in `2 - CODEBASE_AUDIT.md`.

Inspect the actual repository, including:

- Source code and headers.
- Solutions, projects, and build configuration.
- External dependencies.
- Subsystem implementations and integration points.
- Ownership and resource lifetimes.
- Initialization, shutdown, and error handling.
- Threading and synchronization.
- Rendering and platform architecture.
- Asset management and GPU resource management.
- ECS, levels, and runtime.
- Editor integration and test coverage.
- Performance, reliability, and maintainability concerns.

Understand the actual implementation before making architectural recommendations.

Do not assume that existing documentation accurately describes the current code.

**The audit is inspection-only. Do not modify source code, project files, build files, or existing documentation during the audit.**

## 3. Establish the Project Reference Documents

After completing the audit, create the following three files using the findings from the repository inspection and previously approved engineering decisions.

### `4 - DECISIONS.md`

Establish the consolidated record of approved engineering decisions.

- Recover decisions from `1 - DESIGN.md`, available conversation history, and existing project documentation.
- Record approved requirements, conventions, architecture boundaries, ownership, lifecycle, performance, rendering, platform, and testing decisions.
- Include important rationale where useful.
- Identify superseded decisions.
- Clearly distinguish approved decisions from recommendations and unresolved questions.
- Do not invent approvals.

This becomes the authoritative reference for what we have agreed to build and how it should be built.

### `5 - ARCHITECTURE.md`

Document the actual architecture discovered during the audit.

- Describe the repository and project organization.
- Document major subsystems and their responsibilities.
- Explain dependencies and integration points.
- Document ownership, lifetimes, initialization, shutdown, and threading.
- Describe asset management, rendering, platform, ECS, levels, and editor architecture.
- Identify incomplete, missing, obsolete, or planned functionality.
- Distinguish actual implementation from approved future architecture.

This becomes the authoritative reference for understanding how the engine currently works.

### `6 - PROGRESS.md`

Establish the current project status and prioritized development path.

- Document implementation status for major subsystems.
- Identify completed, partial, missing, and unverified capabilities.
- Record confirmed defects and technical debt.
- Identify dependencies and blockers.
- Establish practical development milestones in dependency order.
- Identify the recommended first implementation milestone and next logical tasks.
- Record validation and testing requirements.
- Identify unresolved architectural questions that require user approval.

Use the status classifications defined in `2 - CODEBASE_AUDIT.md`.

This becomes the authoritative reference for current progress and development priorities.

## 4. Documentation Quality Requirements

The three documents must work together without unnecessarily duplicating information.

Use these responsibilities consistently:

| Document | Primary responsibility |
|---|---|
| `4 - DECISIONS.md` | What we have approved and agreed upon |
| `5 - ARCHITECTURE.md` | What currently exists and how it works |
| `6 - PROGRESS.md` | What is complete, what remains, and what comes next |

Keep the documents concise but sufficiently detailed to support independent future development.

Use concrete source files, class names, functions, and project references when documenting implementation details.

Clearly distinguish:

- Existing implementation.
- Approved requirements.
- Proposed improvements.
- Unresolved decisions.
- Planned functionality.

Do not document a proposed feature as implemented.

Do not mark functionality COMPLETE without appropriate evidence and validation.

Do not create additional documentation files. Use only the established project documents.

## 5. Development Roadmap

Use the audit findings and approved engineering direction to establish a sensible implementation order.

Prioritize:

1. Critical correctness, reliability, and resource-lifetime problems.
2. Core architecture and subsystem ownership.
3. Core services, platform, and job system.
4. Asset management and resource pipelines.
5. Renderer architecture and GPU resource management.
6. ECS, levels, runtime, and editor integration.
7. Performance improvements and capability expansion.
8. Additional validation and testing.

This is a suggested organizational order, not an instruction to ignore actual dependencies discovered during the audit.

Use engineering judgment to establish the most practical sequence.

Do not introduce unnecessary projects, abstractions, dependencies, or major refactoring without a demonstrated benefit.

## 6. Important Restrictions

During this initial setup:

- Do not modify source code.
- Do not modify project or build files.
- Do not install, download, or add external dependencies.
- Do not change approved architectural decisions.
- Do not treat recommendations as approved decisions.
- Do not create additional documentation files.
- Do not repeatedly ask questions about decisions already established in `1 - DESIGN.md` or available conversation history.
- Do not claim builds or tests were performed unless they were actually executed.
- Do not invent implementation details or benchmark results.

If important information cannot be verified, document the limitation rather than guessing.

If an unresolved decision genuinely requires user approval, record it with a recommended solution and a concise explanation.

## 7. Completion

The initial setup is complete when:

- The comprehensive repository audit has been performed.
- `4 - DECISIONS.md` has been established.
- `5 - ARCHITECTURE.md` has been established.
- `6 - PROGRESS.md` has been established.
- The current implementation and approved engineering direction are clearly distinguished.
- A prioritized development roadmap has been established.
- The next logical implementation milestone has been identified.

Provide a concise completion summary containing:

- The overall condition of the codebase.
- The most important findings.
- The three documents created.
- Any unresolved decisions requiring approval.
- The recommended first implementation milestone.
- Any build or test validation actually performed.

**Stop after completing the initial setup. Do not begin implementation.**

## 8. Future Development Sessions

The initial setup must not be repeated.

For all subsequent development sessions, use `7 - STARTUP.md`.

Future sessions must use:

- `1 - DESIGN.md` for engineering requirements and AI authority.
- `4 - DECISIONS.md` for approved decisions.
- `5 - ARCHITECTURE.md` for actual architecture, consulting relevant sections as needed.
- `6 - PROGRESS.md` for current implementation status and priorities.
- `7 - STARTUP.md` for session startup instructions.

Do not routinely reread `2 - CODEBASE_AUDIT.md` or `3 - ONE TIME USE.md`.

Do not repeat the comprehensive audit unless explicitly requested.

Maintain the three project reference documents as development progresses.

The goal is continuous, independent, efficient development of KLSGameEngine with minimal unnecessary user interaction.