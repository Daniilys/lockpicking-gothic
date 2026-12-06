#include "raylib.h"

#include "lock_sim.h"
#include "presets.h"
#include "custom_locks.h"
#include "draw.h"
#include "sound.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define INITIAL_PICKS 5

static void select_preset(LockGame *game, int *preset_index, int next_index,
                          const LockPreset *custom_locks, int custom_count)
{
    const int total = PRESET_COUNT + custom_count;
    const int wrapped = (next_index + total) % total;
    *preset_index = wrapped;
    const SkillTier skill = game->skill;
    const bool sandbox = game->sandbox_mode;
    const bool reveal = game->reveal_links;
    const LockPreset *preset = wrapped < PRESET_COUNT ?
                               presets_get(wrapped) : &custom_locks[wrapped - PRESET_COUNT];
    sim_init(game, preset, skill, INITIAL_PICKS);
    game->sandbox_mode = sandbox;
    game->reveal_links = reveal;
}

static void handle_move(LockGame *game, GameSounds *sounds, int delta,
                        bool *was_unlocked, bool *was_wall, int *flash_plate)
{
    if (!sim_apply_move(game, delta)) {
        return;
    }
    const MoveRecord *record = &game->history[game->history_cursor - 1];
    if (record->hit_wall) {
        *was_wall = true;
        for (int i = 0; i < game->preset.plate_count; ++i) {
            const int position = record->state_before.pins[i] +
                                 delta * record->state_before.links[record->plate_index][i];
            if (record->state_before.links[record->plate_index][i] != 0 &&
                (position < MIN_POS || position > MAX_POS)) {
                *flash_plate = i;
                break;
            }
        }
        PlaySound(sounds->wall);
        if (record->broke_pick) {
            PlaySound(sounds->broken);
        }
    } else {
        PlaySound(sounds->move);
        bool aligned = false;
        for (int i = 0; i < game->preset.plate_count; ++i) {
            if (record->state_before.pins[i] != TARGET_POS &&
                record->state_after.pins[i] == TARGET_POS) {
                aligned = true;
            }
        }
        if (aligned) {
            PlaySound(sounds->aligned);
        }
    }
    if (!*was_unlocked && game->current.is_unlocked) {
        PlaySound(sounds->unlock);
    }
    *was_unlocked = game->current.is_unlocked;
}

int main(void)
{
    LockGame game;
    int preset_index = 0;
    LockPreset custom_locks[MAX_CUSTOM_LOCKS];
    memset(custom_locks, 0, sizeof(custom_locks));
    char custom_locks_path[1024];
    snprintf(custom_locks_path, sizeof(custom_locks_path), "%scustom_locks.json",
             GetApplicationDirectory());
    int custom_count = custom_locks_load(custom_locks_path, custom_locks, MAX_CUSTOM_LOCKS);
    LockPreset draft = { 0 };
    draft.name = "Custom Lock";
    draft.plate_count = 4;
    for (int i = 0; i < draft.plate_count; ++i) {
        draft.initial_links[i][i] = 1;
    }
    bool editor_mode = false;
    bool draft_valid = sim_validate_preset(&draft);
    char save_message[64] = "";
    int history_scroll = 0;
    float visual_positions[MAX_PLATES] = { 0 };
    float shake_time = 0.0f;
    float flash_time = 0.0f;
    int flash_plate = -1;
    bool was_unlocked = false;
    bool was_wall = false;

    sim_init(&game, presets_get(preset_index), SKILL_UNTRAINED, INITIAL_PICKS);
    for (int i = 0; i < game.preset.plate_count; ++i) {
        visual_positions[i] = (float)game.current.pins[i];
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Gothic Lockpicking");
    SetWindowMinSize(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2);
    RenderTexture2D ui_target = LoadRenderTexture(SCREEN_WIDTH, SCREEN_HEIGHT);
    SetTextureFilter(ui_target.texture, TEXTURE_FILTER_BILINEAR);
    InitAudioDevice();
    GameSounds sounds = sound_load();
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        const float delta_time = GetFrameTime();
        if (shake_time > 0.0f) shake_time -= delta_time;
        if (flash_time > 0.0f) flash_time -= delta_time;
        const bool control = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
        const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);

        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) sim_cycle_plate(&game, 1);
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) sim_cycle_plate(&game, -1);
        for (int key = KEY_ONE; key <= KEY_EIGHT; ++key) {
            if (IsKeyPressed(key)) sim_select_plate(&game, key - KEY_ONE);
        }
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
            handle_move(&game, &sounds, -1, &was_unlocked, &was_wall, &flash_plate);
        }
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
            handle_move(&game, &sounds, 1, &was_unlocked, &was_wall, &flash_plate);
        }
        if ((control && IsKeyPressed(KEY_Z)) ||
            (!control && !shift && IsKeyPressed(KEY_Z))) {
            (void)sim_undo(&game);
            was_unlocked = game.current.is_unlocked;
        }
        if ((control && shift && IsKeyPressed(KEY_Z)) ||
            (control && IsKeyPressed(KEY_Y)) ||
            (!control && IsKeyPressed(KEY_Y))) {
            (void)sim_redo(&game);
            was_unlocked = game.current.is_unlocked;
        }
        if (IsKeyPressed(KEY_R)) {
            if (shift) sim_reset_full(&game, INITIAL_PICKS);
            else sim_reset_soft(&game);
            was_unlocked = false;
            was_wall = false;
        }
        if (IsKeyPressed(KEY_V)) game.reveal_links = !game.reveal_links;
        if (IsKeyPressed(KEY_TAB)) game.sandbox_mode = !game.sandbox_mode;

        BeginTextureMode(ui_target);
        ClearBackground(COLOR_BG);

        DrawRectangle(0, 0, SCREEN_WIDTH, 64, (Color){ 18, 21, 26, 255 });
        DrawText("GOTHIC  /  LOCKPICKING", 28, 21, 20, COLOR_GOLD);
        if (ui_button((Rectangle){ 318, 12, 38, 40 }, "<", true, COLOR_GOLD)) {
            select_preset(&game, &preset_index, preset_index - 1,
                          custom_locks, custom_count);
            history_scroll = 0;
            was_unlocked = false;
            was_wall = false;
            for (int i = 0; i < game.preset.plate_count; ++i) {
                visual_positions[i] = (float)game.current.pins[i];
            }
        }
        DrawText(game.preset.name, 364, 23, 16, RAYWHITE);
        if (ui_button((Rectangle){ 570, 12, 38, 40 }, ">", true, COLOR_GOLD)) {
            select_preset(&game, &preset_index, preset_index + 1,
                          custom_locks, custom_count);
            history_scroll = 0;
            was_unlocked = false;
            was_wall = false;
            for (int i = 0; i < game.preset.plate_count; ++i) {
                visual_positions[i] = (float)game.current.pins[i];
            }
        }
        if (ui_button((Rectangle){ 610, 12, 38, 40 }, "E", true, COLOR_GOLD)) {
            editor_mode = !editor_mode;
            draft_valid = sim_validate_preset(&draft);
        }

        const char *skill_name = game.skill == SKILL_MASTER ? "Master" :
                                 game.skill == SKILL_TRAINED ? "Trained" : "Untrained";
        if (ui_button((Rectangle){ 660, 12, 142, 40 }, TextFormat("SKILL  %s", skill_name),
                      true, COLOR_GOLD)) {
            sim_set_skill(&game, (SkillTier)((game.skill + 1) % 3));
        }
        if (ui_button((Rectangle){ 814, 12, 118, 40 },
                      game.sandbox_mode ? "SANDBOX ON" : "SANDBOX OFF", true, COLOR_GOLD)) {
            game.sandbox_mode = !game.sandbox_mode;
        }
        if (ui_button((Rectangle){ 944, 12, 130, 40 },
                      game.reveal_links ? "LINKS ON [V]" : "LINKS OFF [V]", true, COLOR_GOLD)) {
            game.reveal_links = !game.reveal_links;
        }
        DrawText("TAB: sandbox", 1090, 25, 13, COLOR_MUTED);

        const float shake = shake_time > 0.0f ? sinf(shake_time * 90.0f) * shake_time * 22.0f : 0.0f;
        if (editor_mode) {
            DrawRectangleRounded((Rectangle){ 32, 82, 800, 536 }, 0.025f, 8, COLOR_PANEL);
            DrawText("CUSTOM LOCK EDITOR", 54, 100, 18, COLOR_GOLD);
            DrawText("PLATES", 54, 132, 15, RAYWHITE);
            if (ui_button((Rectangle){ 130, 124, 34, 30 }, "-", draft.plate_count > 4, COLOR_GOLD)) {
                draft.plate_count--;
                for (int i = draft.plate_count; i < MAX_PLATES; ++i) {
                    draft.initial_pins[i] = 0;
                    for (int j = 0; j < MAX_PLATES; ++j) {
                        draft.initial_links[i][j] = 0;
                        draft.initial_links[j][i] = 0;
                    }
                }
                for (int i = 0; i < draft.plate_count; ++i) {
                    draft.initial_links[i][i] = 1;
                }
                draft_valid = sim_validate_preset(&draft);
            }
            DrawText(TextFormat("%d", draft.plate_count), 176, 131, 16, RAYWHITE);
            if (ui_button((Rectangle){ 202, 124, 34, 30 }, "+", draft.plate_count < MAX_PLATES, COLOR_GOLD)) {
                draft.plate_count++;
                for (int i = 0; i < draft.plate_count; ++i) {
                    draft.initial_links[i][i] = 1;
                }
                draft_valid = sim_validate_preset(&draft);
            }

            for (int i = 0; i < draft.plate_count; ++i) {
                const float y = 164.0f + (float)i * 34.0f;
                DrawText(TextFormat("PIN %d", i + 1), 54, (int)y + 7, 14, RAYWHITE);
                if (ui_button((Rectangle){ 132, y, 34, 30 }, "-", draft.initial_pins[i] > MIN_POS, COLOR_GOLD)) {
                    draft.initial_pins[i]--;
                    draft_valid = sim_validate_preset(&draft);
                }
                DrawText(TextFormat("%+d", draft.initial_pins[i]), 178, (int)y + 8, 16, RAYWHITE);
                if (ui_button((Rectangle){ 214, y, 34, 30 }, "+", draft.initial_pins[i] < MAX_POS, COLOR_GOLD)) {
                    draft.initial_pins[i]++;
                    draft_valid = sim_validate_preset(&draft);
                }
            }

            const float pin_list_bottom =
                164.0f + 34.0f * (float)(draft.plate_count - 1) + 30.0f;
            const float relations_y = fmaxf(300.0f, pin_list_bottom + 12.0f);
            DrawText("RELATIONS", 54, (int)relations_y, 15, RAYWHITE);
            const float matrix_x = 54.0f;
            const float matrix_y = relations_y + 26.0f;
            const float available_height = 618.0f - matrix_y;
            const float cell = fminf(29.0f, available_height / (float)draft.plate_count);
            const float cell_size = cell - 2.0f;
            const int cell_font_size = cell < 24.0f ? 12 : 16;
            for (int src = 0; src < draft.plate_count; ++src) {
                DrawText(TextFormat("S%d", src + 1), (int)(matrix_x - 2.0f),
                         (int)(matrix_y + (float)src * cell +
                               (cell - 12.0f) / 2.0f), 12, COLOR_MUTED);
                for (int dst = 0; dst < draft.plate_count; ++dst) {
                    const Rectangle bounds = {
                        matrix_x + 28.0f + (float)dst * cell,
                        matrix_y + (float)src * cell,
                        cell_size, cell_size
                    };
                    const int link = draft.initial_links[src][dst];
                    const char *label = link == 1 ? "+" : (link == -1 ? "-" : "0");
                    if (src == dst) {
                        DrawRectangleRounded(bounds, 0.12f, 4, (Color){ 93, 75, 42, 255 });
                        const int text_width = MeasureText(label, cell_font_size);
                        DrawText(label,
                                 (int)(bounds.x + (bounds.width - (float)text_width) / 2.0f),
                                 (int)(bounds.y + (bounds.height - (float)cell_font_size) / 2.0f),
                                 cell_font_size, COLOR_GOLD);
                    } else if (ui_button_sized(bounds, label, true, link > 0 ? COLOR_BLUE :
                                                       (link < 0 ? COLOR_RED : COLOR_GOLD),
                                                       cell_font_size)) {
                        draft.initial_links[src][dst] =
                            link == 0 ? 1 : (link == 1 ? -1 : 0);
                        draft.initial_links[dst][src] =
                            draft.initial_links[dst][src];
                        draft.initial_links[src][src] = 1;
                        draft.initial_links[dst][dst] = 1;
                        draft_valid = sim_validate_preset(&draft);
                    }
                }
            }

            if (ui_button((Rectangle){ 650, 124, 150, 34 }, "Randomize Pins", true, COLOR_GOLD)) {
                sim_randomize_initial_pins(&draft);
                draft_valid = sim_validate_preset(&draft);
                snprintf(save_message, sizeof(save_message), "Positions randomized");
            }
            if (ui_button((Rectangle){ 650, 166, 150, 34 }, "Save JSON", true, COLOR_GOLD)) {
                int replace = -1;
                for (int i = 0; i < custom_count; ++i) {
                    if (strcmp(custom_locks[i].name, draft.name) == 0) {
                        replace = i;
                        break;
                    }
                }
                if (replace >= 0) {
                    custom_locks[replace] = draft;
                } else if (custom_count < MAX_CUSTOM_LOCKS) {
                    custom_locks[custom_count++] = draft;
                } else {
                    snprintf(save_message, sizeof(save_message), "Custom lock limit reached");
                }
                if (replace >= 0 || custom_count > 0) {
                    if (custom_locks_save(custom_locks_path, custom_locks, custom_count)) {
                        snprintf(save_message, sizeof(save_message), "Saved: custom_locks.json");
                    } else {
                        snprintf(save_message, sizeof(save_message), "Save failed");
                    }
                }
            }
            if (ui_button((Rectangle){ 650, 208, 150, 34 }, "Play Lock", draft_valid, COLOR_GREEN)) {
                sim_init(&game, &draft, game.skill, INITIAL_PICKS);
                game.sandbox_mode = false;
                editor_mode = false;
                preset_index = PRESET_COUNT;
                was_unlocked = false;
                was_wall = false;
            }
            DrawText(draft_valid ? "SOLVABLE" : "UNSOLVABLE", 650, 252, 18,
                     draft_valid ? COLOR_GREEN : COLOR_RED);
            if (save_message[0] != '\0') {
                DrawText(save_message, 650, 278, 14, COLOR_MUTED);
            }

            DrawRectangleRounded((Rectangle){ 850, 82, 398, 536 }, 0.04f, 8, (Color){ 35, 40, 48, 255 });
            DrawText("EDITOR NOTES", 870, 100, 17, COLOR_GOLD);
            DrawText("0: no movement", 870, 140, 15, RAYWHITE);
            DrawText("+: moves with source", 870, 162, 15, RAYWHITE);
            DrawText("-: moves against source", 870, 184, 15, RAYWHITE);
        } else {
            draw_lock(&game, visual_positions, delta_time, shake, flash_time, flash_plate);
            draw_history(&game, &history_scroll);
        }

        if (ui_button((Rectangle){ 870, 576, 104, 30 }, "Undo (Z)",
                      game.history_cursor > 0, COLOR_GOLD)) {
            (void)sim_undo(&game);
            was_unlocked = game.current.is_unlocked;
        }
        if (ui_button((Rectangle){ 980, 576, 104, 30 }, "Redo (Y)",
                      game.history_cursor < game.history_count, COLOR_GOLD)) {
            (void)sim_redo(&game);
            was_unlocked = game.current.is_unlocked;
        }
        if (ui_button((Rectangle){ 1090, 576, 138, 30 }, "Soft Reset (R)", true, COLOR_GOLD)) {
            sim_reset_soft(&game);
            was_unlocked = false;
            was_wall = false;
        }
        if (ui_button((Rectangle){ 870, 610, 190, 24 }, "Full Reset (Shift+R)", true, COLOR_GOLD)) {
            sim_reset_full(&game, INITIAL_PICKS);
            was_unlocked = false;
            was_wall = false;
        }
        DrawText("W/S: plate   A/D or arrows: move   1-8: select", 878, 541, 13, COLOR_MUTED);
        DrawText("V: reveal links     Z/Y: undo/redo     R: reset", 878, 557, 13, COLOR_MUTED);
        draw_bottom(&game);
        EndTextureMode();
        BeginDrawing();
        ClearBackground(COLOR_BG);
        const Rectangle viewport = ui_viewport();
        DrawTexturePro(ui_target.texture,
                       (Rectangle){ 0, 0, (float)SCREEN_WIDTH, -(float)SCREEN_HEIGHT },
                       viewport, (Vector2){ 0, 0 }, 0.0f, RAYWHITE);
        EndDrawing();

        if (was_wall) {
            shake_time = 0.2f;
            flash_time = 0.2f;
            was_wall = false;
        }
    }

    sound_unload(&sounds);
    CloseAudioDevice();
    UnloadRenderTexture(ui_target);
    CloseWindow();
    return 0;
}
