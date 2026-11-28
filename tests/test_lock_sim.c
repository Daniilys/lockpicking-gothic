#include "lock_sim.h"
#include "presets.h"
#include "custom_locks.h"

#ifdef NDEBUG
#undef NDEBUG
#endif

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    int plate;
    int delta;
} TestMove;

static void apply_sequence(LockGame *game, const TestMove *moves, int count)
{
    for (int i = 0; i < count; ++i) {
        sim_select_plate(game, moves[i].plate);
        assert(sim_apply_move(game, moves[i].delta));
        assert(!game->history[game->history_cursor - 1].hit_wall);
    }
}

static void test_presets_solve_without_walls(void)
{
    static const TestMove guard_moves[] = {
        { 0, 1 }, { 1, 1 }, { 2, -1 }, { 2, -1 }
    };
    static const TestMove merchant_moves[] = {
        { 1, 1 }, { 2, 1 }, { 2, 1 }, { 0, -1 }, { 0, -1 },
        { 3, 1 }, { 3, 1 }
    };
    static const TestMove magistrate_moves[] = {
        { 1, -1 }, { 1, -1 }, { 2, 1 },
        { 4, 1 }, { 4, 1 }, { 4, 1 }, { 5, -1 }, { 5, -1 }
    };
    static const TestMove old_camp_moves[] = {
        { 6, -1 }, { 5, -1 }, { 4, -1 }, { 3, -1 },
        { 2, -1 }, { 1, -1 }, { 0, -1 }
    };
    const TestMove *sequences[PRESET_COUNT] = {
        NULL, guard_moves, merchant_moves, magistrate_moves, old_camp_moves
    };
    const int sequence_lengths[PRESET_COUNT] = {
        0,
        (int)(sizeof(guard_moves) / sizeof(guard_moves[0])),
        (int)(sizeof(merchant_moves) / sizeof(merchant_moves[0])),
        (int)(sizeof(magistrate_moves) / sizeof(magistrate_moves[0])),
        (int)(sizeof(old_camp_moves) / sizeof(old_camp_moves[0]))
    };

    for (int preset_index = 0; preset_index < PRESET_COUNT; ++preset_index) {
        LockGame game;
        sim_init(&game, presets_get(preset_index), SKILL_TRAINED, 5);
        if (preset_index == 0) {
            for (int plate = 0; plate < game.preset.plate_count; ++plate) {
                sim_select_plate(&game, plate);
                while (game.current.pins[plate] != TARGET_POS) {
                    const int delta = game.current.pins[plate] < TARGET_POS ? 1 : -1;
                    assert(sim_apply_move(&game, delta));
                    assert(!game.history[game.history_cursor - 1].hit_wall);
                }
            }
        } else {
            apply_sequence(&game, sequences[preset_index], sequence_lengths[preset_index]);
        }
        assert(game.current.is_unlocked);
        for (int plate = 0; plate < game.preset.plate_count; ++plate) {
            assert(game.current.pins[plate] == TARGET_POS);
        }
    }
}

static void test_atomic_wall_and_pick_break(void)
{
    LockPreset preset = { 0 };
    preset.name = "Wall test";
    preset.plate_count = 4;
    preset.initial_pins[0] = MAX_POS - 1;
    for (int i = 0; i < preset.plate_count; ++i) preset.initial_links[i][i] = 1;
    preset.initial_links[0][1] = -1;

    LockGame game;
    sim_init(&game, &preset, SKILL_UNTRAINED, 2);
    assert(sim_apply_move(&game, 1));
    const int8_t before[MAX_PLATES] = { MAX_POS, -1 };
    assert(memcmp(game.current.pins, before, sizeof(before)) == 0);

    assert(sim_apply_move(&game, 1));
    const MoveRecord *record = &game.history[1];
    assert(record->hit_wall);
    assert(record->broke_pick);
    assert(memcmp(record->state_before.pins, before, sizeof(before)) == 0);
    assert(memcmp(game.current.pins, before, sizeof(before)) == 0);
    assert(memcmp(record->state_after.pins, before, sizeof(before)) == 0);
    assert(game.current.strain == 0);
    assert(game.current.picks_remaining == 1);
}

static void test_master_history_round_trip(void)
{
    LockPreset preset = { 0 };
    preset.name = "Master history";
    preset.plate_count = 4;
    preset.initial_pins[0] = MAX_POS;
    for (int i = 0; i < preset.plate_count; ++i) preset.initial_links[i][i] = 1;
    preset.initial_links[0][1] = 1;

    LockGame game;
    LockSnapshot snapshots[11];
    sim_init(&game, &preset, SKILL_MASTER, 3);
    snapshots[0] = game.current;
    for (int step = 0; step < 10; ++step) {
        assert(sim_apply_move(&game, 1));
        assert(game.history[step].hit_wall);
        snapshots[step + 1] = game.current;
    }
    assert(game.history[4].broke_pick);
    assert(game.history[4].severed_src == 0);
    assert(game.history[4].severed_dst == 1);
    assert(game.history[9].broke_pick);

    for (int step = 9; step >= 0; --step) {
        assert(sim_undo(&game));
        assert(memcmp(&game.current, &snapshots[step], sizeof(LockSnapshot)) == 0);
    }
    for (int step = 0; step < 10; ++step) {
        assert(sim_redo(&game));
        assert(memcmp(&game.current, &snapshots[step + 1], sizeof(LockSnapshot)) == 0);
    }
}

static void test_branch_truncation_and_reset(void)
{
    LockGame game;
    sim_init(&game, presets_get(0), SKILL_TRAINED, 5);
    sim_select_plate(&game, 0);
    for (int i = 0; i < 4; ++i) assert(sim_apply_move(&game, 1));
    assert(sim_undo(&game));
    assert(sim_undo(&game));
    assert(sim_undo(&game));
    assert(game.history_cursor == 1);
    assert(sim_apply_move(&game, -1));
    assert(game.history_cursor == 2);
    assert(game.history_count == 2);

    game.current.strain = 2;
    game.current.picks_remaining = 1;
    sim_reset_soft(&game);
    assert(game.current.strain == 0);
    assert(game.current.picks_remaining == 1);
    assert(game.history_cursor == 0 && game.history_count == 0);
    sim_reset_full(&game, 5);
    assert(game.current.picks_remaining == 5);
}

static void test_skill_durability_and_sandbox(void)
{
    LockPreset preset = { 0 };
    preset.name = "Durability test";
    preset.plate_count = 4;
    preset.initial_pins[0] = MAX_POS;
    for (int i = 0; i < preset.plate_count; ++i) preset.initial_links[i][i] = 1;
    preset.initial_links[0][1] = 1;

    LockGame game;
    sim_init(&game, &preset, SKILL_TRAINED, 2);
    for (int hit = 0; hit < 3; ++hit) assert(sim_apply_move(&game, 1));
    assert(game.history[2].broke_pick);
    assert(game.current.pins[0] == MAX_POS);
    assert(game.current.picks_remaining == 1);
    assert(game.current.links[0][1] == 1);

    game.sandbox_mode = true;
    for (int hit = 0; hit < 3; ++hit) assert(sim_apply_move(&game, 1));
    assert(game.history[5].broke_pick);
    assert(game.current.picks_remaining == 1);
    assert(!game.current.is_failed);

    sim_init(&game, &preset, SKILL_MASTER, 1);
    for (int hit = 0; hit < 5; ++hit) assert(sim_apply_move(&game, 1));
    assert(game.history[4].broke_pick);
    assert(game.current.picks_remaining == 0);
    assert(game.current.is_failed);
    assert(game.current.links[0][1] == 0);
}

static void test_history_capacity(void)
{
    LockGame game;
    sim_init(&game, presets_get(0), SKILL_TRAINED, 5);
    sim_select_plate(&game, 0);
    for (int move = 0; move < MAX_HISTORY + 1; ++move) {
        assert(sim_apply_move(&game, move % 2 == 0 ? 1 : -1));
    }
    assert(game.history_count == MAX_HISTORY);
    assert(game.history_cursor == MAX_HISTORY);
    assert(game.history[0].step_index == 2);
    assert(game.history[MAX_HISTORY - 1].step_index == MAX_HISTORY);
}

static void test_custom_preset_validation(void)
{
    LockPreset preset = { 0 };
    preset.name = "Custom validation";
    preset.plate_count = 4;
    for (int i = 0; i < preset.plate_count; ++i) {
        preset.initial_links[i][i] = 1;
    }

    assert(sim_validate_preset(&preset));
    preset.initial_pins[0] = 2;
    preset.initial_pins[1] = -1;
    assert(sim_validate_preset(&preset));

    for (int i = 0; i < preset.plate_count; ++i) {
        preset.initial_pins[i] = 0;
    }
    assert(sim_validate_preset(&preset));

    preset.initial_pins[0] = 4;
    assert(!sim_validate_preset(&preset));
    preset.initial_pins[0] = 0;
    preset.plate_count = 3;
    assert(!sim_validate_preset(&preset));

    for (int i = 0; i < PRESET_COUNT; ++i) {
        assert(sim_validate_preset(presets_get(i)));
    }

    LockPreset random = { 0 };
    random.plate_count = 8;
    sim_randomize_initial_pins(&random);
    for (int i = 0; i < random.plate_count; ++i) {
        assert(random.initial_pins[i] >= MIN_POS);
        assert(random.initial_pins[i] <= MAX_POS);
    }
}

static void test_custom_locks_json(void)
{
    const char *path = "/tmp/lockpicking-gothic-custom-test.json";
    LockPreset lock = { 0 };
    lock.name = "JSON Chest";
    lock.plate_count = 4;
    lock.initial_pins[0] = -2;
    lock.initial_pins[1] = 1;
    lock.initial_pins[2] = 3;
    lock.initial_pins[3] = -1;
    for (int i = 0; i < lock.plate_count; ++i) {
        lock.initial_links[i][i] = 1;
    }

    assert(custom_locks_save(path, &lock, 1));
    LockPreset loaded[MAX_CUSTOM_LOCKS];
    memset(loaded, 0, sizeof(loaded));
    assert(custom_locks_load(path, loaded, MAX_CUSTOM_LOCKS) == 1);
    assert(strcmp(loaded[0].name, lock.name) == 0);
    assert(loaded[0].plate_count == lock.plate_count);
    assert(memcmp(loaded[0].initial_pins, lock.initial_pins,
                  sizeof(lock.initial_pins)) == 0);
    assert(memcmp(loaded[0].initial_links, lock.initial_links,
                  sizeof(lock.initial_links)) == 0);

    FILE *file = fopen(path, "wb");
    assert(file != NULL);
    fputs("{\"not\":\"a lock array\"}", file);
    fclose(file);
    assert(custom_locks_load(path, loaded, MAX_CUSTOM_LOCKS) == 0);

    remove(path);
    assert(custom_locks_load(path, loaded, MAX_CUSTOM_LOCKS) == 0);
}

int main(void)
{
    test_presets_solve_without_walls();
    test_atomic_wall_and_pick_break();
    test_master_history_round_trip();
    test_branch_truncation_and_reset();
    test_skill_durability_and_sandbox();
    test_history_capacity();
    test_custom_preset_validation();
    test_custom_locks_json();
    puts("All lock simulation tests passed.");
    return 0;
}
