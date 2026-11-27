# Proposal

## Why

The current lock experience is limited to five built-in presets whose geometry and starting positions are compiled into C. Users need a way to construct and test new lock configurations without rebuilding the application.

## What Changes

- Add an in-game custom lock editor for plate count, pin starting positions, and plate relationships.
- Add a random starting-position action for editable custom locks.
- Validate the lock after every edit and display a red unsolvable label or success state.
- Treat solvability as reachability of all pins at position zero using legal moves that do not collide with plate walls.
- Persist custom locks as JSON beside the executable and load them at startup.
- Allow custom locks to use the existing lock-play, reset, undo, redo, and skill behavior.

## Capabilities

### New Capabilities

- `custom-lock-editor`: Editing lock geometry, relationships, starting positions, randomization, and live validation in the raylib application.
- `custom-lock-persistence`: Loading and saving custom lock definitions in JSON beside the executable.

### Modified Capabilities

- None.

## Impact

- `src/lock_sim.h` and `src/lock_sim.c`: add reusable lock validation and custom lock initialization APIs.
- `src/main.c`: add editor controls, live status rendering, and JSON integration.
- `CMakeLists.txt`: add JSON parsing/writing support and test targets as needed.
- `tests/`: add validation, randomization, and JSON round-trip coverage.
