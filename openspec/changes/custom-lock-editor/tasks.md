# Tasks

## 1. Core validation and randomization

- [x] 1.1 Add pure-C custom-preset validation and random-start APIs to `lock_sim`; verify solvable and unsolvable configurations with focused unit tests.
- [x] 1.2 Implement wall-free breadth-first validation for 4-8 plate presets; verify every built-in preset remains solvable and unsolvable matrices are rejected.
- [x] 1.3 Add validation tests for zero-position locks and invalid plate counts; run `ctest --test-dir build --output-on-failure`.

## 2. JSON persistence

- [x] 2.1 Add project-owned JSON loading and writing for custom lock records in the executable-relative `custom_locks.json`; verify valid, missing, and malformed file behavior.
- [x] 2.2 Add JSON round-trip unit tests for names, plate counts, starting positions, and relationship matrices; run `ctest --test-dir build --output-on-failure`.
- [x] 2.3 Integrate startup loading and save error reporting without affecting built-in presets; verify launch and save behavior.

## 3. In-game editor

- [x] 3.1 Add an editor view for plate count, pin positions, and relationship values; verify all controls update the draft lock.
- [x] 3.2 Add a randomize-starting-positions action; verify every randomized position is within `-3..3` and live validation runs.
- [x] 3.3 Add success and red unsolvable labels after every edit; verify the displayed status matches solver results.
- [x] 3.4 Add custom lock selection, save, and play actions; verify a saved custom lock initializes the existing lock simulation correctly.

## 4. Integration verification

- [x] 4.1 Update project documentation for custom lock creation and executable-relative JSON storage; verify documented controls and file location.
- [x] 4.2 Run the complete build with `-Wall -Wextra -Wpedantic -Werror` and all tests; verify compilation and test success.
