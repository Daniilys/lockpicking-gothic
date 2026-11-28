# Software Requirements Specification: Gothic Remake Lockpicking Simulator (C + raylib)

## 1. Project Overview & Target Tech Stack
* **Language:** C (C11 standard, `-std=c11 -Wall -Wextra -Werror`)
* **Graphics / Audio / Input Library:** `raylib` (v5.0+)
* **Architecture Requirement:** Strict separation between **Simulation Logic** (pure C, zero `raylib` dependencies) and **Presentation / IO Layer** (`raylib` rendering, input polling, audio).
* **Deliverable Structure:**
  * `src/lock_sim.h` & `src/lock_sim.c` (Pure C lock mechanics, solver/validator, and history management)
  * `src/presets.h` & `src/presets.c` (Built-in deterministic lock definitions)
  * `src/main.c` (`raylib` window, input handling, UI layout, visual feedback, and audio)
  * `Makefile` / `CMakeLists.txt` for single-command compilation.

---

## 2. Domain Model & Exact Mathematical Rules

### 2.1 Lock Geometry & Coordinates
* **Plate Count ($N$):** Configurable integer where $4 \le N \le 8$ (`MAX_PLATES = 8`).
* **Slot Axis:** Discrete integer range $[-3, +3]$ (`MIN_POS = -3`, `MAX_POS = 3`, total 7 slots per plate).
* **Target / Aligned Position:** `TARGET_POS = 0` (center slot).
* **Win Condition:** The lock is solved (`is_unlocked == true`) if and only if for every $i \in [0, N-1]$, `pins[i] == 0`.

### 2.2 Plate Coupling Matrix
* Each lock defines an $N \times N$ coupling matrix `int8_t links[MAX_PLATES][MAX_PLATES]` where `links[src][dst]` belongs to $\{-1, 0, +1\}$:
  * `0` (`LINK_NONE`): Moving plate `src` does not affect plate `dst`.
  * `+1` (`LINK_WITH`): Moving plate `src` by $\Delta \in \{-1, +1\}$ attempts to move plate `dst` by $+\Delta$.
  * `-1` (`LINK_AGAINST`): Moving plate `src` by $\Delta \in \{-1, +1\}$ attempts to move plate `dst` by $-\Delta$.
* **Diagonal Rule:** For all $i \in [0, N-1]$, `links[i][i] = +1` (the selected plate always attempts to move by $\Delta$).

### 2.3 Atomic Move Resolution Algorithm
When the player selects `active_plate` ($p \in [0, N-1]$) and applies direction $\Delta \in \{-1, +1\}$:
1. **Compute Intended Deltas:**
   For each plate $i \in [0, N-1]$:
   $$\delta_i = \Delta \times \text{links}[p][i]$$
   $$\text{next\_pos}[i] = \text{pins}[i] + \delta_i$$
2. **Boundary Validation (All-or-Nothing vs. Clamped Rule — Use Strict Atomic Validation):**
   * Check if **any** affected plate ($\delta_i \neq 0$) would exceed bounds: $\text{next\_pos}[i] < -3$ or $\text{next\_pos}[i] > +3$.
   * **If Wall Collision Occurs (`hit_wall == true`):**
     * **No plates move:** `pins` array remains completely unchanged, including every plate coupled to the selected plate.
     * Increment `strain` by `1`.
     * Trigger visual shake + wall-hit audio cue.
     * Record the failed move in history with `hit_wall = true` and `pins_after == pins_before`.
     * A pick breaking from accumulated strain does not change any pin positions.
   * **If Valid Move (`hit_wall == false`):**
     * Commit `pins[i] = next_pos[i]` for all $i \in [0, N-1]$.
     * Check if all `pins[i] == 0`; if true, set `is_unlocked = true`.
     * Record move in history with `hit_wall = false`.

### 2.4 Skill Tiers & Pick Durability
Define `enum SkillTier { SKILL_UNTRAINED = 0, SKILL_TRAINED = 1, SKILL_MASTER = 2 }`:
* **`SKILL_UNTRAINED`:**
  * `max_strain = 1` (pick breaks on the 1st wall collision).
  * On pick break: `picks_remaining--`, `strain = 0`, and all plates stay at their current positions.
* **`SKILL_TRAINED`:**
  * `max_strain = 3` (pick breaks on the 3rd wall collision).
  * On pick break: `picks_remaining--`, `strain = 0`, plates **stay** at their current positions.
* **`SKILL_MASTER`:**
  * `max_strain = 5` (pick breaks on the 5th wall collision).
  * On pick break: `picks_remaining--`, `strain = 0`, plates **stay** at their current positions, AND one active off-diagonal link (`links[src][dst] != 0` where `src != dst`) is permanently severed (set to `0`) to ease the lock.
* **Out of Picks:** If `picks_remaining == 0`, set `is_failed = true` (unless Sandbox/Practice Mode is active, where picks are infinite).

---

## 3. History, Undo, Redo, and Reset Specifications

### 3.1 Exact History Stack Semantics
* **Capacity:** Fixed ring/linear buffer `MAX_HISTORY = 256` entries (`MoveRecord`).
* **State Pointers:**
  * `history_cursor` ($0 \le \text{cursor} \le \text{history\_count}$): Number of currently applied moves.
    * `cursor == 0` represents the initial lock state before any moves.
    * `cursor == history_count` represents the latest move (no redo steps available).
  * `history_count`: Total valid moves stored in the timeline.
* **Recording a Move (`sim_apply_move`):**
  * If `history_cursor < history_count`, **truncate redo branch** by setting `history_count = history_cursor`.
  * If `history_count == MAX_HISTORY`, shift elements left by 1 (`memmove`) and decrement `history_cursor`.
  * Write `MoveRecord` at `entries[history_cursor]`, then increment both `history_cursor` and `history_count`.
* **Undo (`sim_undo`):**
  * Precondition: `history_cursor > 0`.
  * Decrement `history_cursor`.
  * Restore `pins`, `links` (in case a Master pick break severed a link), `strain`, `picks_remaining`, `is_unlocked`, and `is_failed` directly from `entries[history_cursor].state_before`.
* **Redo (`sim_redo`):**
  * Precondition: `history_cursor < history_count`.
  * Restore `pins`, `links`, `strain`, `picks_remaining`, `is_unlocked`, and `is_failed` directly from `entries[history_cursor].state_after`.
  * Increment `history_cursor`.
* **Reset Actions:**
  * **Soft Reset (`sim_reset_soft`):** Restores `pins` to `initial_pins`, `links` to `initial_links`, `strain = 0`, `is_unlocked = false`, `is_failed = false`, and resets `history_cursor = 0`, `history_count = 0` (preserves selected preset and skill tier).
  * **Full Session Reset (`sim_reset_full`):** Performs Soft Reset and restores `picks_remaining` to initial stock (e.g., `5`).

---

## 4. Exact C Data Structures (`src/lock_sim.h`)

```c
#ifndef LOCK_SIM_H
#define LOCK_SIM_H

#include <stdbool.h>
#include <stdint.h>

#define MAX_PLATES 8
#define MIN_POS -3
#define MAX_POS 3
#define TARGET_POS 0
#define MAX_HISTORY 256

typedef enum {
    SKILL_UNTRAINED = 0,
    SKILL_TRAINED   = 1,
    SKILL_MASTER    = 2
} SkillTier;

typedef struct {
    int8_t pins[MAX_PLATES];
    int8_t links[MAX_PLATES][MAX_PLATES];
    int strain;
    int picks_remaining;
    bool is_unlocked;
    bool is_failed;
} LockSnapshot;

typedef struct {
    int step_index;             // 1-based move number
    int plate_index;            // Selected plate [0..plate_count-1]
    int delta;                  // -1 (Left) or +1 (Right)
    bool hit_wall;              // True if move collided with -3 or +3 boundary
    bool broke_pick;            // True if this move triggered a pick break
    int severed_src;            // -1 if none, else src plate of severed link
    int severed_dst;            // -1 if none, else dst plate of severed link
    LockSnapshot state_before;
    LockSnapshot state_after;
} MoveRecord;

typedef struct {
    const char *name;
    int plate_count;
    int8_t initial_pins[MAX_PLATES];
    int8_t initial_links[MAX_PLATES][MAX_PLATES];
} LockPreset;

typedef struct {
    LockPreset preset;
    SkillTier skill;
    bool sandbox_mode;          // Infinite picks + optional link visibility
    bool reveal_links;          // UI flag to render coupling lines/badges
    int active_plate;           // Currently highlighted plate [0..plate_count-1]
    LockSnapshot current;
    MoveRecord history[MAX_HISTORY];
    int history_cursor;
    int history_count;
} LockGame;

// Core Lifecycle & Actions
void sim_init(LockGame *game, const LockPreset *preset, SkillTier skill, int initial_picks);
void sim_select_plate(LockGame *game, int plate_index);
void sim_cycle_plate(LockGame *game, int direction); // -1 or +1 with wrap-around
bool sim_apply_move(LockGame *game, int delta);      // Returns true if state changed/recorded
bool sim_undo(LockGame *game);
bool sim_redo(LockGame *game);
bool sim_jump_to_history(LockGame *game, int target_cursor);
void sim_reset_soft(LockGame *game);
void sim_reset_full(LockGame *game, int initial_picks);
void sim_set_skill(LockGame *game, SkillTier skill);

#endif // LOCK_SIM_H
```

---

## 5. Built-in Presets & Solvability Requirements (`src/presets.c`)

Provide **at least 5 deterministic presets**, each verified solvable from `initial_pins` to `[0, 0, ..., 0]` without hitting walls:
1. **"Tutorial Chest" (4 Plates):** Unlinked (`links` = identity matrix). Initial pins: `[-2, +1, +3, -1]`.
2. **"Guard's Footlocker" (4 Plates):** One `LINK_WITH` (`0 -> 1`) and one `LINK_AGAINST` (`2 -> 3`). Initial pins: `[-1, -2, +2, -2]`.
3. **"Merchant's Strongbox" (5 Plates):** Chain couplings (`0 -> 1` WITH, `1 -> 2` AGAINST, `3 -> 4` WITH). Initial pins: `[+2, +1, -1, -2, -2]`.
4. **"Magistrate's Vault" (6 Plates):** Bidirectional and asymmetric couplings. Initial pins: `[-2, +2, -1, +1, -3, +2]`.
5. **"Old Camp Treasury" (7 Plates):** Complex multi-plate network testing Undo/Redo planning.

---

## 6. raylib UI, Input Mapping, and Visual/Audio Requirements (`src/main.c`)

### 6.1 Window & Layout
* **Window Resolution:** `1280 x 720` (resizable disabled or proportional scaling, 60 FPS target via `SetTargetFPS(60)`).
* **Screen Regions:**
  1. **Top Bar (`y: 0..64`):** Preset selector (`< Preset >`), Skill Tier selector (`Untrained` / `Trained` / `Master`), Sandbox Toggle (`[S]`), and Reveal Links Toggle (`[V]`).
  2. **Main Lock Canvas (`x: 40..840, y: 80..620`):**
     * Render $N$ horizontal tracks representing plates `0` to `N-1`.
     * Draw 7 distinct vertical slot notches (`-3, -2, -1, 0, +1, +2, +3`) per track, highlighting slot `0` with a vertical gold/green alignment centerline.
     * Draw each pin/plate block centered at its current slot (interpolated smoothly over ~0.12s for visual polish while keeping simulation state discrete).
     * **Pin Color Coding:**
       * Active selected plate: Bright amber/gold border + selection indicator arrow.
       * Aligned at `0`: Emerald green fill (`#2ECC71`).
       * Unaligned: Steel gray/blue fill (`#5D6D7E`).
     * **Link Visualization (when `reveal_links == true`):** Draw curved arrows/connectors between `src` and `dst` plates colored blue (`+1` WITH) or crimson (`-1` AGAINST).
     * **Wall Collision Feedback:** Apply a damped horizontal screen/lock shake (`duration = 0.2s`) and flash the colliding pin red when `hit_wall == true`.
  3. **Right Side Panel — Move History & Controls (`x: 860..1240, y: 80..620`):**
     * Display header: `MOVE HISTORY (cursor / count)`.
     * Render a scrollable list of `MoveRecord` rows:
       * Row 0: `0: [Initial State]`
       * Row $k$: `k: P{plate+1} {LEFT/RIGHT} {WALL! / BREAK!}`
       * Highlight the active `history_cursor` row; dim rows beyond `history_cursor` (redoable future moves).
       * Clicking any row calls `sim_jump_to_history(game, row_index)`.
     * Action Buttons (clickable via mouse + keyboard shortcuts):
       * `[Undo (Z)]` (disabled if `history_cursor == 0`)
       * `[Redo (Y)]` (disabled if `history_cursor == history_count`)
       * `[Soft Reset (R)]`
       * `[Full Reset (Shift+R)]`
  4. **Bottom Status Bar (`y: 636..720`):**
     * Pick durability / strain bar (`Strain: X / max_strain`), Picks remaining counter, and banner overlay on `is_unlocked` ("LOCK OPENED") or `is_failed` ("OUT OF LOCKPICKS").

### 6.2 Keyboard Controls
| Key | Action |
| :--- | :--- |
| `UP` / `W` | Select previous plate (`sim_cycle_plate(game, -1)`) |
| `DOWN` / `S` | Select next plate (`sim_cycle_plate(game, +1)`) |
| `1`..`8` | Directly select plate `0`..`7` |
| `LEFT` / `A` | Apply move `delta = -1` |
| `RIGHT` / `D` | Apply move `delta = +1` |
| `Z` or `CTRL+Z` | Undo last move (`sim_undo`) |
| `Y` or `CTRL+Y` or `CTRL+SHIFT+Z` | Redo move (`sim_redo`) |
| `R` | Soft Reset (`sim_reset_soft`) |
| `SHIFT+R` | Full Reset (`sim_reset_full`) |
| `V` | Toggle `reveal_links` |
| `TAB` | Toggle `sandbox_mode` |

### 6.3 Procedural Audio (Zero External Asset Dependency)
* Synthesize short PCM audio buffers in memory at startup using `LoadWaveFromMemory` / `LoadSoundFromWave` (so the binary compiles and runs standalone without external `.wav` files):
  * **Move Click:** Short 40ms filtered noise + 600Hz click.
  * **Pin Aligned (`0`):** Crisp 880Hz chime.
  * **Wall Hit / Strain:** Low 140Hz metallic buzz/rattle.
  * **Pick Break:** Sharp transient snap + descending pitch.
  * **Unlock Success:** Ascending major triad chime.

---

## 7. Verification & Acceptance Criteria
Before completing implementation, the agent must verify:
1. **Clean Compilation:** Builds with zero warnings under `-Wall -Wextra -Werror`.
2. **State Integrity on Undo/Redo:** Performing 10 moves (including wall hits and a Master-tier link-severing pick break), undoing all 10 steps, and redoing all 10 steps produces bit-identical `LockSnapshot` states at every index.
3. **Branch Truncation:** Undoing 3 steps and executing a new move immediately clears the 3 previously undone steps (`history_count == history_cursor`).
4. **Preset Solvability:** Every built-in preset can be solved to `is_unlocked == true`.
5. **Resource Cleanup:** All generated `Sound` objects and the `raylib` window/audio device are properly unloaded before exit.