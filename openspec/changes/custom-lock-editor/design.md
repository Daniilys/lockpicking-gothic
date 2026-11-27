# Design

## Context

The lock domain is already separated from raylib: `LockPreset` describes a lock and `LockGame` owns the live simulation. Built-in presets are immutable C data, while the UI selects them and initializes a game. The editor can reuse this model if custom definitions are converted into `LockPreset` values.

## Goals / Non-Goals

**Goals:**
- Edit 4-8 plate locks and their starting positions and relationship matrix.
- Revalidate immediately after every editor change.
- Randomize starting positions within `-3..3`.
- Persist custom locks beside the executable in JSON.
- Keep built-in presets and custom locks usable through the same play path.

**Non-Goals:**
- Cloud sync or cross-platform roaming storage.
- Editing skill tiers, pick counts, or durability.
- Editing lock names through a general text widget in the initial editor.
- Defining cyclic or conditional relationships beyond the existing `-1`, `0`, `+1` matrix.

## Decisions

### Solver

Use an iterative breadth-first search in the pure-C simulation module. Each BFS state is one position tuple; transitions apply a selected plate and direction using the same relationship matrix and atomic wall rule as gameplay. The search rejects states that would wall-collide and returns success only if it reaches the all-zero tuple.

This keeps validation independent from raylib and guarantees that the editor and player use exactly the same move semantics. Encoding states with a mixed-radix base-7 index supports bounded memory and a visited bitmap. For 8 plates, the worst-case state space is `7^8` configurations.

### Custom lock storage

Use a small project-owned JSON reader/writer for the fixed lock schema instead of introducing a JSON dependency. The file will be a top-level array or object containing an array of custom lock records. Invalid records will be skipped individually, and I/O errors will be reported to the UI.

The exact executable-relative path is resolved through raylib's `GetApplicationDirectory()` and stored as `custom_locks.json`.

### Editor integration

The editor will operate on an in-memory `LockPreset`, initialized with valid defaults. Save, play, and reset actions copy that definition into `LockGame` or the custom-lock collection. Every edit mutates the draft and calls the validator immediately, which keeps solver feedback synchronous and deterministic.

The existing preset selector will include built-in presets followed by valid custom locks loaded from JSON.

### API shape

The core module will expose a validator and a random-start helper that do not depend on raylib:

- `bool sim_validate_preset(const LockPreset *preset);`
- `void sim_randomize_initial_pins(LockPreset *preset);`

The editor remains responsible for raylib controls, JSON I/O, and status rendering.

## Risks / Trade-offs

- [Full-state BFS may be expensive for an 8-plate unsolvable matrix] -> Continue iteratively and stop as soon as zero is reached; consider yielding or bounding editor validation only if profiling shows UI stalls.
- [A hand-written JSON reader may accept invalid input inconsistently] -> Validate every field and range, reject malformed records, and keep JSON handling isolated in a small module with round-trip tests.
- [Executable-relative storage permissions vary by installation] -> Make file failures explicit in the UI and keep the in-memory draft usable for the current session.
- [Random starting positions can remain unsolvable] -> Randomization updates the live draft and runs the same validator, so the red label appears immediately.

## Migration Plan

No migration is needed for existing built-in presets. Custom-lock JSON is additive and missing or invalid files leave built-in behavior unchanged. If a future schema version is added, unknown fields will be ignored and required fields will be range-checked.
