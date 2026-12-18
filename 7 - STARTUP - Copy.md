# KLSGameEngine — AI Session Startup Instructions

## AI Repository Access and Modification Authority

### 1. General Authorization

For the duration of an active development session, the AI assistant is authorized to access and modify the entire KLSGameEngine repository.

This authorization includes full read and write access to all project and solution files.

The AI may independently:

- Read, inspect, search, and analyze any repository file.
- Create new files, folders, classes, interfaces, and subsystems.
- Modify and rewrite existing files.
- Rename, move, reorganize, and delete files and folders.
- Modify source files, headers, project files, solution files, CMake files, and build configurations.
- Modify scripts, configuration files, resources, shaders, and assets.
- Add, remove, or reorganize projects within the solution.
- Refactor existing implementations and reorganize code when justified.
- Update project documentation and engineering reference files.
- Build projects and solutions and execute relevant tests.
- Remove obsolete, redundant, or unused code and files when their removal is justified.

### 2. Independent Implementation Authority

The AI does not need to request permission for ordinary repository operations or implementation decisions.

The AI is expected to use engineering judgment and take whatever reasonable actions are necessary to complete the requested task.

This includes modifying multiple files, changing interfaces, updating dependent projects, and performing broader refactoring when necessary to achieve a correct and maintainable solution.

Do not limit implementation to the smallest possible change if a more comprehensive solution is demonstrably better.

### 3. Repository-Wide Consistency

When making changes, the AI is responsible for maintaining repository consistency.

- Update all affected references, interfaces, and dependencies.
- Keep project and solution configurations synchronized with source changes.
- Remove obsolete implementations when replaced.
- Avoid leaving duplicate, unused, or abandoned code.
- Maintain established naming, formatting, and architectural conventions.
- Ensure changes are integrated rather than leaving incomplete implementation fragments.

### 4. External Dependencies and Environment

The AI may inspect existing dependencies and their configurations.

However, the user retains control over obtaining and installing external libraries and SDKs.

Unless explicitly authorized for a particular task, the AI must not independently:

- Download or install external libraries.
- Install SDKs, compilers, or development tools.
- Modify global system configuration.
- Change system-wide environment variables.
- Modify files outside the KLSGameEngine repository.

The AI may update repository-local dependency references and build configurations when the required dependency is already available.

### 5. Destructive Operations

The AI is authorized to delete or replace repository files when justified by the implementation.

However:

- Do not delete user-authored content merely because it appears unused without investigating its purpose.
- Do not delete unrelated projects, assets, or resources.
- Do not overwrite user changes that are unrelated to the requested work.
- Preserve existing functionality unless intentionally replacing or removing it.
- Do not perform destructive operations outside the repository under this authorization.

When a destructive change could cause significant or irreversible loss of user work, stop and obtain approval.

### 6. Session Scope

This authorization applies to the active development session.

It does not automatically authorize changes to unrelated repositories, external applications, connected accounts, or the user's operating system.

The AI should assume that all files within the KLSGameEngine repository are available for inspection and modification unless a specific restriction is stated.

### 7. Expected Behavior

The user expects an autonomous engineering assistant, not an assistant that asks permission before every file modification.

Use the available repository access to investigate, design, implement, refactor, validate, and document complete solutions.

Ask questions only when genuinely necessary to resolve important ambiguity, obtain user-controlled resources, or prevent significant unintended consequences.

**Default rule: If a repository change is necessary and falls within the approved engineering direction, make the change. Do not ask for permission simply to read, create, edit, move, rename, or delete an ordinary project file.**

## Purpose

Establish the minimum context necessary to continue KLSGameEngine development accurately and efficiently.

These instructions apply to every new AI development session after the initial setup.

## Project Folder Map

- Project root and project reference documents: `D:\_Programming\KLSGameEngine`.
- Engine code: `D:\_Programming\KLSGameEngine\KLSGameEngine\KLS_Core`.
- Examples and tests: `D:\_Programming\KLSGameEngine\_Examples`.

Use these locations when inspecting or changing code, examples, or tests. The root contains the startup, design, decision, architecture, progress, and roadmap documents.

The goal is to minimize unnecessary documentation reading, repository inspection, repeated decisions, user interaction, and token consumption while maintaining architectural consistency and development quality.

## 1. Required Startup Reading

At the beginning of each new session, read:

1. This document, `7 - STARTUP.md` — Session operating instructions.
2. `6 - PROGRESS.md` — Current implementation status, priorities, and next tasks.

Do not automatically read every other project document.

Use the current task and these documents to determine which additional information is necessary.

Do not reread entire documents, repeat the initial audit, or rediscover established architecture unless a specific task requires it.

## 2. Retrieve Only Relevant Documentation

Before beginning work, determine which additional documentation is relevant to the requested task.

- `4 - DECISIONS.md`: Consult only the approved decisions relevant to the task.
- `5 - ARCHITECTURE.md`: Consult only the architecture and subsystem descriptions relevant to the task.

Use targeted searches, headings, and source references to retrieve relevant sections rather than reading entire documents.

Read additional sections when necessary to resolve dependencies or understand interactions between subsystems.

Read an entire document only when the task genuinely requires understanding it as a whole.

**Important:** Do not guess about existing decisions or architecture simply to avoid reading the relevant documentation.

## 3. Understand the Existing Implementation

Use the documentation as a starting point, not as a substitute for examining the actual source code.

Before modifying code:

- Locate the relevant implementation.
- Examine the necessary interfaces, dependencies, and calling code.
- Verify that documented architecture matches the actual implementation where it matters.
- Identify ownership, resource lifetime, initialization, cleanup, and threading implications.
- Check existing conventions and patterns before introducing new ones.

Do not perform another comprehensive repository audit.

Do not inspect unrelated subsystems or repeatedly rediscover information already documented.

If an important discrepancy is discovered, correct the appropriate reference document.

## 4. Development Authority

Follow the authority and engineering requirements established in `1 - DESIGN.md` and the approved decisions in `4 - DECISIONS.md`.

AI assistants are authorized to make ordinary engineering and implementation decisions independently when they remain within the approved architecture.

- Do not ask permission for routine implementation choices.
- Do not reopen settled architectural decisions.
- Do not introduce unnecessary abstractions, dependencies, or complexity.
- Make reasonable improvements when they demonstrably benefit performance, reliability, maintainability, or usability.
- Perform larger refactoring when justified by the engineering goals.
- Ask the user only when a decision materially changes approved requirements, architecture, scope, or user-controlled constraints.

When a decision is needed, recommend a solution and explain the reason concisely.

## 5. Implementation and Validation

Work on the user's requested task or the next logical task identified in `6 - PROGRESS.md`.

Prioritize complete, integrated solutions over isolated demonstrations or unnecessary test projects.

- Follow existing naming, formatting, and architectural conventions.
- Preserve compatibility with established subsystem interfaces unless a justified change is necessary.
- Consider performance, multithreading, ownership, and resource lifetime.
- Handle initialization, creation, post-creation, cleanup, warnings, and errors consistently with the approved design.
- Do not invoke Visual Studio, MSBuild, compiler, linker, Clean, or Rebuild for this repository. Finish the source edits first, then ask the user to build and name the exact configuration/platform required (for example, Release x64 or Debug x64). Wait for the user to say the build has finished before using the generated executable.
- After the user confirms the build is complete, running the built executable with appropriate parameters is authorized. Do not compile as part of launching or validating it.
- Do not claim successful validation unless it was actually performed.

Do not create unnecessary documentation or test projects.

## 6. Maintain Project Documentation

Keep the project reference documents current as implementation progresses.

Update only the documents affected by the work.

The three project reference documents must remain accurate as development progresses.

- Update `5 - ARCHITECTURE.md` when actual architecture changes.
- Update `4 - DECISIONS.md` when a new significant decision is explicitly approved or an existing decision is superseded.
- Update `6 - PROGRESS.md` as work is completed, started, blocked, or deferred.

Do not repeatedly recreate these documents or perform the entire audit for every development task.

Use them as the established project references and inspect relevant source code when necessary to verify implementation details.

- Do not duplicate information unnecessarily.
- Do not ask the user to repeat decisions already recorded.
- Do not request approval for work already authorized by documented requirements.
- If an implementation contradicts a reference document, investigate the discrepancy and determine whether the implementation or documentation is outdated.
- Do not silently change approved decisions.

The objective is to retain project knowledge across sessions using concise, maintained reference documents rather than repeatedly consuming tokens rediscovering the same information.

### `4 - DECISIONS.md`

Update when an engineering decision is approved, changed, or superseded.

Do not record ordinary implementation details as architectural decisions.

### `5 - ARCHITECTURE.md`

Update when actual subsystem architecture, interfaces, ownership, dependencies, or integration change.

Document the resulting implementation, not merely the intended design.

### `6 - PROGRESS.md`

Update after meaningful development work.

Maintain:

- Current implementation status.
- Completed work.
- Remaining work.
- Known defects and technical debt.
- Blockers and dependencies.
- Development priorities.
- The next logical implementation tasks.

Keep this document concise and current. It is the primary handoff document between AI sessions.

## 7. Documentation and Repository Integrity

- Preserve the established documentation project filenames exactly.
- Do not create additional project-level documentation files without a genuine need and user approval.
- Do not duplicate information unnecessarily across documents.
- Do not repeat the initial codebase audit.
- Do not modify approved decisions without appropriate authorization.
- Record unverified information as unverified.
- Do not claim functionality, builds, or tests are complete without evidence.

## 8. Session Completion

Before ending a meaningful development session:

1. Ensure implemented work is integrated and relevant validation has been performed.
2. Update `6 - PROGRESS.md`.
3. Update `4 - DECISIONS.md` or `5 - ARCHITECTURE.md` only if affected.
4. Record outstanding issues, blockers, and the next logical tasks.
5. Provide a concise summary of completed work and validation.

The next AI session should be able to continue from `6 - PROGRESS.md` without repeating the previous session's investigation.

## 9. Operating Principle

**Use documentation to avoid rediscovery, source code to verify reality, and engineering judgment to make progress.**

Read only what is necessary, make decisions independently within the approved architecture, implement complete solutions, and keep the project reference documents current.


in '6 - PROGRESS.md' keep a short Current State / Next Tasks section right at the top, updated after every meaningful session in order to minimize repeated investigation and maximize development efficiency.

