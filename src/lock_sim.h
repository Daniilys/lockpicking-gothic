#ifndef LOCK_SIM_H
#define LOCK_SIM_H

#include <stdbool.h>
#include <stdint.h>

#define MAX_PLATES 8
#define MIN_POS (-3)
#define MAX_POS 3
#define TARGET_POS 0
#define MAX_HISTORY 256

typedef enum {
    SKILL_UNTRAINED = 0,
    SKILL_TRAINED = 1,
    SKILL_MASTER = 2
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
    int step_index;
    int plate_index;
    int delta;
    bool hit_wall;
    bool broke_pick;
    int severed_src;
    int severed_dst;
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
    bool sandbox_mode;
    bool reveal_links;
    int active_plate;
    LockSnapshot current;
    MoveRecord history[MAX_HISTORY];
    int history_cursor;
    int history_count;
} LockGame;

void sim_init(LockGame *game, const LockPreset *preset, SkillTier skill, int initial_picks);
void sim_select_plate(LockGame *game, int plate_index);
void sim_cycle_plate(LockGame *game, int direction);
bool sim_apply_move(LockGame *game, int delta);
bool sim_undo(LockGame *game);
bool sim_redo(LockGame *game);
bool sim_jump_to_history(LockGame *game, int target_cursor);
void sim_reset_soft(LockGame *game);
void sim_reset_full(LockGame *game, int initial_picks);
void sim_set_skill(LockGame *game, SkillTier skill);
bool sim_validate_preset(const LockPreset *preset);
void sim_randomize_initial_pins(LockPreset *preset);

#endif
