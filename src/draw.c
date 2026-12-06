#include "draw.h"

#include "ui.h"

#include <math.h>

#define HISTORY_ROWS 18

static int max_strain(SkillTier skill)
{
    if (skill == SKILL_MASTER) return 5;
    if (skill == SKILL_TRAINED) return 3;
    return 1;
}

static void draw_pin(float x, float y, int value, bool active, bool flashing)
{
    const Color pin_color = flashing ? COLOR_RED : (value == TARGET_POS ? COLOR_GREEN : COLOR_BLUE);
    const Rectangle bounds = { x - 25, y - 11, 50, 36 };
    DrawRectangleRounded(bounds, 0.18f, 6, pin_color);
    DrawRectangleRoundedLines(bounds, 0.18f, 6,
                              active ? COLOR_GOLD : (Color){ 28, 33, 40, 255 });
    DrawText(TextFormat("%+d", value), (int)x - 8, (int)y - 4, 17, RAYWHITE);
    if (active) {
        DrawTriangle((Vector2){ x, y - 18 }, (Vector2){ x - 7, y - 28 },
                     (Vector2){ x + 7, y - 28 }, COLOR_GOLD);
    }
}

void draw_lock(const LockGame *game, float *visual_positions, float delta_time,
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
                   slot == TARGET_POS ? (Color){ 236, 190, 92, 130 } :
                                        (Color){ 98, 107, 118, 100 });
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
        draw_pin(x, y, game->current.pins[i], i == game->active_plate,
                 i == flash_plate && flash_time > 0.0f);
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

void draw_history(LockGame *game, int *scroll)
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
            const char *suffix = record->broke_pick ? "  BREAK!" :
                                 (record->hit_wall ? "  WALL!" : "");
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

void draw_bottom(const LockGame *game)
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
