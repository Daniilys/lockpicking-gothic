#include "raylib.h"

#include "lock_sim.h"
#include "presets.h"
#include "custom_locks.h"

#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720
#define INITIAL_PICKS 5
#define HISTORY_ROWS 18

static const Color COLOR_BG = { 24, 27, 33, 255 };
static const Color COLOR_PANEL = { 35, 40, 48, 255 };
static const Color COLOR_PANEL_LIGHT = { 48, 55, 65, 255 };
static const Color COLOR_GOLD = { 236, 190, 92, 255 };
static const Color COLOR_GREEN = { 46, 204, 113, 255 };
static const Color COLOR_BLUE = { 93, 109, 126, 255 };
static const Color COLOR_RED = { 214, 75, 70, 255 };
static const Color COLOR_MUTED = { 155, 163, 174, 255 };

static Rectangle ui_viewport(void)
{
    const float scale_x = (float)GetScreenWidth() / (float)SCREEN_WIDTH;
    const float scale_y = (float)GetScreenHeight() / (float)SCREEN_HEIGHT;
    const float scale = fminf(scale_x, scale_y);
    const float width = (float)SCREEN_WIDTH * scale;
    const float height = (float)SCREEN_HEIGHT * scale;
    return (Rectangle){
        ((float)GetScreenWidth() - width) / 2.0f,
        ((float)GetScreenHeight() - height) / 2.0f,
        width,
        height
    };
}

static Vector2 ui_mouse_position(void)
{
    const Rectangle viewport = ui_viewport();
    const Vector2 mouse = GetMousePosition();
    return (Vector2){
        (mouse.x - viewport.x) * (float)SCREEN_WIDTH / viewport.width,
        (mouse.y - viewport.y) * (float)SCREEN_HEIGHT / viewport.height
    };
}

typedef struct {
    Sound move;
    Sound aligned;
    Sound wall;
    Sound broken;
    Sound unlock;
    bool ready;
} GameSounds;

static void write_u16(unsigned char *bytes, unsigned int value)
{
    bytes[0] = (unsigned char)(value & 0xffU);
    bytes[1] = (unsigned char)((value >> 8U) & 0xffU);
}

static void write_u32(unsigned char *bytes, unsigned int value)
{
    bytes[0] = (unsigned char)(value & 0xffU);
    bytes[1] = (unsigned char)((value >> 8U) & 0xffU);
    bytes[2] = (unsigned char)((value >> 16U) & 0xffU);
    bytes[3] = (unsigned char)((value >> 24U) & 0xffU);
}

static Sound make_tone(float frequency, float end_frequency, float seconds,
                       float amplitude, bool noise, bool major_chord)
{
    const unsigned int sample_rate = 22050;
    const unsigned int samples = (unsigned int)(sample_rate * seconds);
    const unsigned int data_size = samples * 2U;
    const unsigned int file_size = 44U + data_size;
    unsigned char *wav = calloc(file_size, 1U);
    if (wav == NULL) {
        return (Sound){ 0 };
    }

    memcpy(wav, "RIFF", 4);
    write_u32(wav + 4, file_size - 8U);
    memcpy(wav + 8, "WAVEfmt ", 8);
    write_u32(wav + 16, 16U);
    write_u16(wav + 20, 1U);
    write_u16(wav + 22, 1U);
    write_u32(wav + 24, sample_rate);
    write_u32(wav + 28, sample_rate * 2U);
    write_u16(wav + 32, 2U);
    write_u16(wav + 34, 16U);
    memcpy(wav + 36, "data", 4);
    write_u32(wav + 40, data_size);

    double phase = 0.0;
    double chord_phases[3] = { 0.0, 0.0, 0.0 };
    float previous_noise = 0.0f;
    uint32_t noise_state = 0x6d2b79f5U;
    const float chord_frequencies[3] = { 523.25f, 659.25f, 783.99f };
    for (unsigned int i = 0; i < samples; ++i) {
        const float progress = (float)i / (float)samples;
        const float current_frequency = frequency + (end_frequency - frequency) * progress;
        const float envelope = (1.0f - progress) * amplitude;
        float signal = sinf((float)phase);
        if (major_chord) {
            signal = 0.0f;
            for (int note = 0; note < 3; ++note) {
                const float note_start = (float)note * 0.22f;
                const float note_envelope = fmaxf(0.0f, fminf(1.0f, (progress - note_start) * 8.0f));
                signal += sinf((float)chord_phases[note]) * note_envelope / 3.0f;
                chord_phases[note] += (double)(2.0f * PI * chord_frequencies[note] /
                                               (float)sample_rate);
            }
        }
        if (noise) {
            noise_state ^= noise_state << 13U;
            noise_state ^= noise_state >> 17U;
            noise_state ^= noise_state << 5U;
            const float white_noise = (float)(noise_state & 0xffffU) / 32767.5f - 1.0f;
            signal += (white_noise - previous_noise) * 0.22f;
            previous_noise = white_noise;
        }
        const int16_t sample = (int16_t)(signal * envelope * 32767.0f);
        write_u16(wav + 44U + i * 2U, (uint16_t)sample);
        phase += (double)(2.0f * PI * current_frequency / (float)sample_rate);
    }

    Wave wave = LoadWaveFromMemory(".wav", wav, (int)file_size);
    Sound sound = (Sound){ 0 };
    if (wave.data != NULL) {
        sound = LoadSoundFromWave(wave);
        UnloadWave(wave);
    }
    free(wav);
    return sound;
}

static GameSounds load_sounds(void)
{
    GameSounds sounds = { 0 };
    sounds.move = make_tone(600.0f, 520.0f, 0.04f, 0.35f, true, false);
    sounds.aligned = make_tone(880.0f, 880.0f, 0.14f, 0.45f, false, false);
    sounds.wall = make_tone(140.0f, 95.0f, 0.16f, 0.65f, false, false);
    sounds.broken = make_tone(900.0f, 180.0f, 0.22f, 0.7f, false, false);
    sounds.unlock = make_tone(523.25f, 1046.5f, 0.42f, 0.5f, false, true);
    sounds.ready = true;
    return sounds;
}

static void unload_sounds(GameSounds *sounds)
{
    if (!sounds->ready) {
        return;
    }
    UnloadSound(sounds->move);
    UnloadSound(sounds->aligned);
    UnloadSound(sounds->wall);
    UnloadSound(sounds->broken);
    UnloadSound(sounds->unlock);
    sounds->ready = false;
}

static bool button_sized(Rectangle bounds, const char *label, bool enabled, Color accent,
                         int font_size)
{
    const Vector2 mouse = ui_mouse_position();
    const bool hovered = CheckCollisionPointRec(mouse, bounds);
    const Color fill = !enabled ? COLOR_PANEL : (hovered ? COLOR_PANEL_LIGHT : COLOR_PANEL);
    DrawRectangleRounded(bounds, 0.18f, 6, fill);
    DrawRectangleRoundedLines(bounds, 0.18f, 6, enabled && hovered ? accent : (Color){ 74, 82, 93, 255 });
    const int text_width = MeasureText(label, font_size);
    DrawText(label, (int)(bounds.x + (bounds.width - text_width) / 2.0f),
             (int)(bounds.y + (bounds.height - font_size) / 2.0f),
             font_size, enabled ? RAYWHITE : COLOR_MUTED);
    return enabled && hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

static bool button(Rectangle bounds, const char *label, bool enabled, Color accent)
{
    return button_sized(bounds, label, enabled, accent, 16);
}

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

static int max_strain(SkillTier skill)
{
    if (skill == SKILL_MASTER) return 5;
    if (skill == SKILL_TRAINED) return 3;
    return 1;
}

static void draw_lock(const LockGame *game, float *visual_positions, float delta_time,
                      float shake, float flash_time, int flash_plate)
{
    const Rectangle canvas = { 32, 82, 800, 536 };
    DrawRectangleRounded(canvas, 0.025f, 8, COLOR_PANEL);
    DrawText("LOCK MECHANISM", 54, 100, 18, COLOR_GOLD);

    const float slot_spacing = 78.0f;
    const float center_x = 447.0f + shake;
    const float top_y = 160.0f;
    const float row_spacing = 61.0f;
    for (int slot = MIN_POS; slot <= MAX_POS; ++slot) {
        const float x = center_x + (float)slot * slot_spacing;
        DrawLineEx((Vector2){ x, top_y - 12.0f },
                   (Vector2){ x, top_y + row_spacing * (float)game->preset.plate_count - 12.0f },
                   slot == TARGET_POS ? 3.0f : 1.0f,
                   slot == TARGET_POS ? (Color){ 236, 190, 92, 130 } : (Color){ 98, 107, 118, 100 });
        DrawText(TextFormat("%+d", slot), (int)x - 11, 132, 15,
                 slot == TARGET_POS ? COLOR_GOLD : COLOR_MUTED);
    }

    for (int i = 0; i < game->preset.plate_count; ++i) {
        const int row = game->preset.plate_count - 1 - i;
        const float y = top_y + row_spacing * (float)row;
        const float target = (float)game->current.pins[i];
        const float blend = 1.0f - expf(-delta_time / 0.12f);
        visual_positions[i] += (target - visual_positions[i]) * blend;
        DrawText(TextFormat("PLATE %d", i + 1), 56, (int)y - 11, 15,
                 i == game->active_plate ? COLOR_GOLD : COLOR_MUTED);
        DrawLineEx((Vector2){ 180, y + 7 }, (Vector2){ 712, y + 7 }, 2.0f,
                   (Color){ 82, 91, 102, 255 });
        const float x = center_x + visual_positions[i] * slot_spacing;
        const Color pin_color = i == flash_plate && flash_time > 0.0f ? COLOR_RED :
                                (game->current.pins[i] == TARGET_POS ? COLOR_GREEN : COLOR_BLUE);
        DrawRectangleRounded((Rectangle){ x - 25, y - 11, 50, 36 }, 0.18f, 6, pin_color);
        DrawRectangleRoundedLines((Rectangle){ x - 25, y - 11, 50, 36 }, 0.18f, 6,
                                  i == game->active_plate ? COLOR_GOLD : (Color){ 28, 33, 40, 255 });
        DrawText(TextFormat("%+d", game->current.pins[i]), (int)x - 8, (int)y - 4, 17, RAYWHITE);
        if (i == game->active_plate) {
            DrawTriangle((Vector2){ x, y - 18 }, (Vector2){ x - 7, y - 28 },
                         (Vector2){ x + 7, y - 28 }, COLOR_GOLD);
        }
    }

    if (game->reveal_links) {
        for (int src = 0; src < game->preset.plate_count; ++src) {
            for (int dst = 0; dst < game->preset.plate_count; ++dst) {
                const int link = game->current.links[src][dst];
                if (src == dst || link == 0) continue;
                const int src_row = game->preset.plate_count - 1 - src;
                const int dst_row = game->preset.plate_count - 1 - dst;
                const Vector2 start = { 748.0f, top_y + row_spacing * (float)src_row + 31.0f };
                const Vector2 end = { 778.0f, top_y + row_spacing * (float)dst_row + 31.0f };
                const Vector2 control = { 815.0f, (start.y + end.y) / 2.0f };
                const Color color = link > 0 ? (Color){ 71, 151, 221, 175 } :
                                               (Color){ 214, 75, 91, 175 };
                Vector2 previous = start;
                for (int segment = 1; segment <= 8; ++segment) {
                    const float t = (float)segment / 8.0f;
                    const float inverse = 1.0f - t;
                    const Vector2 point = {
                        inverse * inverse * start.x + 2.0f * inverse * t * control.x + t * t * end.x,
                        inverse * inverse * start.y + 2.0f * inverse * t * control.y + t * t * end.y
                    };
                    DrawLineEx(previous, point, 2.0f, color);
                    previous = point;
                }
                const float dx = end.x - control.x;
                const float dy = end.y - control.y;
                const float length = sqrtf(dx * dx + dy * dy);
                const Vector2 direction = { dx / length, dy / length };
                const Vector2 perpendicular = { -direction.y, direction.x };
                const Vector2 base = { end.x - direction.x * 8.0f, end.y - direction.y * 8.0f };
                DrawTriangle(end,
                             (Vector2){ base.x + perpendicular.x * 4.0f,
                                        base.y + perpendicular.y * 4.0f },
                             (Vector2){ base.x - perpendicular.x * 4.0f,
                                        base.y - perpendicular.y * 4.0f }, color);
            }
        }
    }
}

static void draw_history(LockGame *game, int *scroll)
{
    const Rectangle panel = { 850, 82, 398, 536 };
    DrawRectangleRounded(panel, 0.04f, 8, COLOR_PANEL);
    DrawText(TextFormat("MOVE HISTORY  (%d / %d)", game->history_cursor, game->history_count),
             870, 100, 17, COLOR_GOLD);
    DrawText("Click a row to inspect that point in time", 870, 123, 13, COLOR_MUTED);

    const int total_rows = game->history_count + 1;
    const int max_scroll = total_rows > HISTORY_ROWS ? total_rows - HISTORY_ROWS : 0;
    if (*scroll > max_scroll) *scroll = max_scroll;
    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f && CheckCollisionPointRec(ui_mouse_position(),
                                                 (Rectangle){ 864, 146, 370, 432 })) {
        *scroll -= (int)wheel * 3;
        if (*scroll < 0) *scroll = 0;
        if (*scroll > max_scroll) *scroll = max_scroll;
    }

    for (int visible = 0; visible < HISTORY_ROWS; ++visible) {
        const int index = *scroll + visible;
        if (index >= total_rows) break;
        const Rectangle row = { 866, 148.0f + 23.0f * (float)visible, 365, 21 };
        const bool active = index == game->history_cursor;
        const bool future = index > game->history_cursor;
        const Color text_color = future ? (Color){ 126, 133, 143, 255 } : RAYWHITE;
        if (active) DrawRectangleRounded(row, 0.16f, 4, (Color){ 93, 75, 42, 255 });
        if (index == 0) {
            DrawText("0: [Initial State]", (int)row.x + 8, (int)row.y + 3, 14,
                     active ? COLOR_GOLD : text_color);
        } else {
            const MoveRecord *record = &game->history[index - 1];
            const char *direction = record->delta < 0 ? "LEFT" : "RIGHT";
            const char *suffix = record->broke_pick ? "  BREAK!" : (record->hit_wall ? "  WALL!" : "");
            DrawText(TextFormat("%d: P%d %s%s", index, record->plate_index + 1, direction, suffix),
                     (int)row.x + 8, (int)row.y + 3, 14,
                     active ? COLOR_GOLD : text_color);
        }
        if (CheckCollisionPointRec(ui_mouse_position(), row) &&
            IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            (void)sim_jump_to_history(game, index);
        }
    }
}

static void draw_bottom(const LockGame *game)
{
    DrawRectangle(0, 636, SCREEN_WIDTH, 84, (Color){ 18, 21, 26, 255 });
    const int max_value = max_strain(game->skill);
    DrawText(TextFormat("STRAIN  %d / %d", game->current.strain, max_value),
             42, 653, 16, RAYWHITE);
    DrawRectangleRounded((Rectangle){ 42, 680, 300, 16 }, 0.4f, 6, COLOR_PANEL_LIGHT);
    const float ratio = (float)game->current.strain / (float)max_value;
    if (ratio > 0.0f) {
        DrawRectangleRounded((Rectangle){ 42, 680, 300.0f * ratio, 16 }, 0.4f, 6,
                             ratio >= 0.67f ? COLOR_RED : COLOR_GOLD);
    }
    DrawText(game->sandbox_mode ? "LOCKPICKS  INFINITE" :
             TextFormat("LOCKPICKS  %d", game->current.picks_remaining),
             380, 660, 17, COLOR_MUTED);
    if (game->current.is_unlocked) {
        DrawText("LOCK OPENED", 800, 654, 30, COLOR_GREEN);
    } else if (game->current.is_failed) {
        DrawText("OUT OF LOCKPICKS", 790, 654, 26, COLOR_RED);
    } else {
        DrawText("Select a plate, then work each pin toward the center.", 720, 660, 16,
                 COLOR_MUTED);
    }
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
    GameSounds sounds = load_sounds();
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
        if (button((Rectangle){ 318, 12, 38, 40 }, "<", true, COLOR_GOLD)) {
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
        if (button((Rectangle){ 570, 12, 38, 40 }, ">", true, COLOR_GOLD)) {
            select_preset(&game, &preset_index, preset_index + 1,
                          custom_locks, custom_count);
            history_scroll = 0;
            was_unlocked = false;
            was_wall = false;
            for (int i = 0; i < game.preset.plate_count; ++i) {
                visual_positions[i] = (float)game.current.pins[i];
            }
        }
        if (button((Rectangle){ 610, 12, 38, 40 }, "E", true, COLOR_GOLD)) {
            editor_mode = !editor_mode;
            draft_valid = sim_validate_preset(&draft);
        }

        const char *skill_name = game.skill == SKILL_MASTER ? "Master" :
                                 game.skill == SKILL_TRAINED ? "Trained" : "Untrained";
        if (button((Rectangle){ 660, 12, 142, 40 }, TextFormat("SKILL  %s", skill_name),
                   true, COLOR_GOLD)) {
            sim_set_skill(&game, (SkillTier)((game.skill + 1) % 3));
        }
        if (button((Rectangle){ 814, 12, 118, 40 },
                   game.sandbox_mode ? "SANDBOX ON" : "SANDBOX OFF", true, COLOR_GOLD)) {
            game.sandbox_mode = !game.sandbox_mode;
        }
        if (button((Rectangle){ 944, 12, 130, 40 },
                   game.reveal_links ? "LINKS ON [V]" : "LINKS OFF [V]", true, COLOR_GOLD)) {
            game.reveal_links = !game.reveal_links;
        }
        DrawText("TAB: sandbox", 1090, 25, 13, COLOR_MUTED);

        const float shake = shake_time > 0.0f ? sinf(shake_time * 90.0f) * shake_time * 22.0f : 0.0f;
        if (editor_mode) {
            DrawRectangleRounded((Rectangle){ 32, 82, 800, 536 }, 0.025f, 8, COLOR_PANEL);
            DrawText("CUSTOM LOCK EDITOR", 54, 100, 18, COLOR_GOLD);
            DrawText("PLATES", 54, 132, 15, RAYWHITE);
            if (button((Rectangle){ 130, 124, 34, 30 }, "-", draft.plate_count > 4, COLOR_GOLD)) {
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
            if (button((Rectangle){ 202, 124, 34, 30 }, "+", draft.plate_count < MAX_PLATES, COLOR_GOLD)) {
                draft.plate_count++;
                for (int i = 0; i < draft.plate_count; ++i) {
                    draft.initial_links[i][i] = 1;
                }
                draft_valid = sim_validate_preset(&draft);
            }

            for (int i = 0; i < draft.plate_count; ++i) {
                const float y = 164.0f + (float)i * 34.0f;
                DrawText(TextFormat("PIN %d", i + 1), 54, (int)y + 7, 14, RAYWHITE);
                if (button((Rectangle){ 132, y, 34, 30 }, "-", draft.initial_pins[i] > MIN_POS, COLOR_GOLD)) {
                    draft.initial_pins[i]--;
                    draft_valid = sim_validate_preset(&draft);
                }
                DrawText(TextFormat("%+d", draft.initial_pins[i]), 178, (int)y + 8, 16, RAYWHITE);
                if (button((Rectangle){ 214, y, 34, 30 }, "+", draft.initial_pins[i] < MAX_POS, COLOR_GOLD)) {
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
                    } else if (button_sized(bounds, label, true, link > 0 ? COLOR_BLUE :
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

            if (button((Rectangle){ 650, 124, 150, 34 }, "Randomize Pins", true, COLOR_GOLD)) {
                sim_randomize_initial_pins(&draft);
                draft_valid = sim_validate_preset(&draft);
                snprintf(save_message, sizeof(save_message), "Positions randomized");
            }
            if (button((Rectangle){ 650, 166, 150, 34 }, "Save JSON", true, COLOR_GOLD)) {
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
            if (button((Rectangle){ 650, 208, 150, 34 }, "Play Lock", draft_valid, COLOR_GREEN)) {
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

        if (button((Rectangle){ 870, 576, 104, 30 }, "Undo (Z)",
                   game.history_cursor > 0, COLOR_GOLD)) {
            (void)sim_undo(&game);
            was_unlocked = game.current.is_unlocked;
        }
        if (button((Rectangle){ 980, 576, 104, 30 }, "Redo (Y)",
                   game.history_cursor < game.history_count, COLOR_GOLD)) {
            (void)sim_redo(&game);
            was_unlocked = game.current.is_unlocked;
        }
        if (button((Rectangle){ 1090, 576, 138, 30 }, "Soft Reset (R)", true, COLOR_GOLD)) {
            sim_reset_soft(&game);
            was_unlocked = false;
            was_wall = false;
        }
        if (button((Rectangle){ 870, 610, 190, 24 }, "Full Reset (Shift+R)", true, COLOR_GOLD)) {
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

    unload_sounds(&sounds);
    CloseAudioDevice();
    UnloadRenderTexture(ui_target);
    CloseWindow();
    return 0;
}
