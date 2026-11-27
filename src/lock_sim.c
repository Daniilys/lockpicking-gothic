#include "lock_sim.h"

#include <stdlib.h>
#include <string.h>

static int skill_max_strain(SkillTier skill)
{
    switch (skill) {
    case SKILL_UNTRAINED:
        return 1;
    case SKILL_TRAINED:
        return 3;
    case SKILL_MASTER:
        return 5;
    }
    return 1;
}

static bool is_solved(const LockGame *game)
{
    for (int i = 0; i < game->preset.plate_count; ++i) {
        if (game->current.pins[i] != TARGET_POS) {
            return false;
        }
    }
    return true;
}

static uint64_t state_count(int plate_count)
{
    uint64_t count = 1;
    for (int i = 0; i < plate_count; ++i) {
        count *= 7U;
    }
    return count;
}

static uint64_t encode_state(const LockPreset *preset, const int positions[MAX_PLATES])
{
    uint64_t index = 0;
    uint64_t place = 1;
    for (int i = 0; i < preset->plate_count; ++i) {
        index += (uint64_t)(positions[i] - MIN_POS) * place;
        place *= 7U;
    }
    return index;
}

static void decode_state(const LockPreset *preset, uint64_t index, int positions[MAX_PLATES])
{
    for (int i = 0; i < preset->plate_count; ++i) {
        positions[i] = (int)(index % 7U) + MIN_POS;
        index /= 7U;
    }
}

bool sim_validate_preset(const LockPreset *preset)
{
    if (preset == NULL || preset->plate_count < 4 || preset->plate_count > MAX_PLATES) {
        return false;
    }

    for (int i = 0; i < preset->plate_count; ++i) {
        if (preset->initial_pins[i] < MIN_POS || preset->initial_pins[i] > MAX_POS) {
            return false;
        }
        for (int j = 0; j < preset->plate_count; ++j) {
            if (preset->initial_links[i][j] < -1 || preset->initial_links[i][j] > 1) {
                return false;
            }
        }
        if (preset->initial_links[i][i] != 1) {
            return false;
        }
    }

    const uint64_t count = state_count(preset->plate_count);
    unsigned char *visited = (unsigned char *)calloc((size_t)count, sizeof(*visited));
    uint64_t *queue = (uint64_t *)malloc((size_t)count * sizeof(*queue));
    if (visited == NULL || queue == NULL) {
        free(visited);
        free(queue);
        return false;
    }

    int start[MAX_PLATES];
    for (int i = 0; i < preset->plate_count; ++i) {
        start[i] = preset->initial_pins[i];
    }
    int target[MAX_PLATES];
    for (int i = 0; i < preset->plate_count; ++i) {
        target[i] = TARGET_POS;
    }

    const uint64_t start_index = encode_state(preset, start);
    const uint64_t target_index = encode_state(preset, target);
    if (start_index == target_index) {
        free(visited);
        free(queue);
        return true;
    }

    visited[start_index] = 1;
    queue[0] = start_index;
    uint64_t head = 0;
    uint64_t tail = 1;
    bool solvable = false;

    while (head < tail) {
        const uint64_t current_index = queue[head++];
        int positions[MAX_PLATES];
        decode_state(preset, current_index, positions);

        for (int src = 0; src < preset->plate_count && !solvable; ++src) {
            for (int delta = -1; delta <= 1 && !solvable; delta += 2) {
                int next[MAX_PLATES];
                memcpy(next, positions, sizeof(next));
                bool hit_wall = false;

                for (int dst = 0; dst < preset->plate_count; ++dst) {
                    const int movement = delta * preset->initial_links[src][dst];
                    next[dst] += movement;
                    if (movement != 0 &&
                        (next[dst] < MIN_POS || next[dst] > MAX_POS)) {
                        hit_wall = true;
                    }
                }
                if (hit_wall) {
                    continue;
                }

                const uint64_t next_index = encode_state(preset, next);
                if (next_index == target_index) {
                    solvable = true;
                    break;
                }
                if (!visited[next_index]) {
                    visited[next_index] = 1;
                    queue[tail++] = next_index;
                }
            }
        }
    }

    free(visited);
    free(queue);
    return solvable;
}

void sim_randomize_initial_pins(LockPreset *preset)
{
    if (preset == NULL || preset->plate_count < 1 || preset->plate_count > MAX_PLATES) {
        return;
    }
    for (int i = 0; i < MAX_PLATES; ++i) {
        if (i >= preset->plate_count) {
            break;
        }
        preset->initial_pins[i] = (int8_t)(rand() % (MAX_POS - MIN_POS + 1) + MIN_POS);
    }
}

static void record_move(LockGame *game, MoveRecord *record)
{
    if (game->history_cursor < game->history_count) {
        game->history_count = game->history_cursor;
    }

    if (game->history_count == MAX_HISTORY) {
        memmove(&game->history[0], &game->history[1],
                sizeof(game->history[0]) * (MAX_HISTORY - 1));
        --game->history_cursor;
        --game->history_count;
    }

    record->step_index = game->history_cursor + 1;
    game->history[game->history_cursor] = *record;
    ++game->history_cursor;
    ++game->history_count;
}

void sim_init(LockGame *game, const LockPreset *preset, SkillTier skill, int initial_picks)
{
    if (game == NULL || preset == NULL) {
        return;
    }

    memset(game, 0, sizeof(*game));
    game->preset = *preset;
    if (game->preset.plate_count < 1 || game->preset.plate_count > MAX_PLATES) {
        game->preset.plate_count = 0;
        return;
    }
    if (skill < SKILL_UNTRAINED || skill > SKILL_MASTER) {
        skill = SKILL_UNTRAINED;
    }
    game->skill = skill;
    game->active_plate = 0;
    game->current.picks_remaining = initial_picks < 0 ? 0 : initial_picks;
    memcpy(game->current.pins, preset->initial_pins, sizeof(game->current.pins));
    memcpy(game->current.links, preset->initial_links, sizeof(game->current.links));
}

void sim_select_plate(LockGame *game, int plate_index)
{
    if (game != NULL && plate_index >= 0 && plate_index < game->preset.plate_count) {
        game->active_plate = plate_index;
    }
}

void sim_cycle_plate(LockGame *game, int direction)
{
    if (game == NULL || game->preset.plate_count <= 0 || direction == 0) {
        return;
    }

    const int count = game->preset.plate_count;
    game->active_plate = (game->active_plate + (direction > 0 ? 1 : count - 1)) % count;
}

bool sim_apply_move(LockGame *game, int delta)
{
    if (game == NULL || (delta != -1 && delta != 1) ||
        game->preset.plate_count <= 0 || game->current.is_unlocked ||
        game->current.is_failed) {
        return false;
    }

    MoveRecord record = { 0 };
    record.plate_index = game->active_plate;
    record.delta = delta;
    record.severed_src = -1;
    record.severed_dst = -1;
    record.state_before = game->current;

    int next_positions[MAX_PLATES];
    bool hit_wall = false;
    for (int i = 0; i < game->preset.plate_count; ++i) {
        const int movement = delta * game->current.links[game->active_plate][i];
        next_positions[i] = game->current.pins[i] + movement;
        if (movement != 0 && (next_positions[i] < MIN_POS || next_positions[i] > MAX_POS)) {
            hit_wall = true;
        }
    }
    record.hit_wall = hit_wall;

    if (hit_wall) {
        ++game->current.strain;
        if (game->current.strain >= skill_max_strain(game->skill)) {
            record.broke_pick = true;
            game->current.strain = 0;

            if (!game->sandbox_mode) {
                --game->current.picks_remaining;
            }

            if (game->skill == SKILL_UNTRAINED) {
                memcpy(game->current.pins, game->preset.initial_pins,
                       sizeof(game->current.pins));
            } else if (game->skill == SKILL_MASTER) {
                for (int src = 0; src < game->preset.plate_count; ++src) {
                    for (int dst = 0; dst < game->preset.plate_count; ++dst) {
                        if (src != dst && game->current.links[src][dst] != 0) {
                            game->current.links[src][dst] = 0;
                            record.severed_src = src;
                            record.severed_dst = dst;
                            src = game->preset.plate_count;
                            break;
                        }
                    }
                }
            }

            if (!game->sandbox_mode && game->current.picks_remaining <= 0) {
                game->current.picks_remaining = 0;
                game->current.is_failed = true;
            }
        }
    } else {
        for (int i = 0; i < game->preset.plate_count; ++i) {
            game->current.pins[i] = (int8_t)next_positions[i];
        }
        game->current.is_unlocked = is_solved(game);
    }

    record.state_after = game->current;
    record_move(game, &record);
    return true;
}

bool sim_undo(LockGame *game)
{
    if (game == NULL || game->history_cursor <= 0) {
        return false;
    }
    --game->history_cursor;
    game->current = game->history[game->history_cursor].state_before;
    return true;
}

bool sim_redo(LockGame *game)
{
    if (game == NULL || game->history_cursor >= game->history_count) {
        return false;
    }
    game->current = game->history[game->history_cursor].state_after;
    ++game->history_cursor;
    return true;
}

bool sim_jump_to_history(LockGame *game, int target_cursor)
{
    if (game == NULL || target_cursor < 0 || target_cursor > game->history_count) {
        return false;
    }
    while (game->history_cursor > target_cursor) {
        (void)sim_undo(game);
    }
    while (game->history_cursor < target_cursor) {
        (void)sim_redo(game);
    }
    return true;
}

void sim_reset_soft(LockGame *game)
{
    if (game == NULL || game->preset.plate_count <= 0) {
        return;
    }
    memcpy(game->current.pins, game->preset.initial_pins, sizeof(game->current.pins));
    memcpy(game->current.links, game->preset.initial_links, sizeof(game->current.links));
    game->current.strain = 0;
    game->current.is_unlocked = false;
    game->current.is_failed = false;
    game->history_cursor = 0;
    game->history_count = 0;
}

void sim_reset_full(LockGame *game, int initial_picks)
{
    if (game == NULL) {
        return;
    }
    sim_reset_soft(game);
    game->current.picks_remaining = initial_picks < 0 ? 0 : initial_picks;
}

void sim_set_skill(LockGame *game, SkillTier skill)
{
    if (game != NULL && skill >= SKILL_UNTRAINED && skill <= SKILL_MASTER) {
        game->skill = skill;
    }
}
