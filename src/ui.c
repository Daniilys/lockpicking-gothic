#include "ui.h"

#include <math.h>

const Color COLOR_BG = { 24, 27, 33, 255 };
const Color COLOR_PANEL = { 35, 40, 48, 255 };
const Color COLOR_PANEL_LIGHT = { 48, 55, 65, 255 };
const Color COLOR_GOLD = { 236, 190, 92, 255 };
const Color COLOR_GREEN = { 46, 204, 113, 255 };
const Color COLOR_BLUE = { 93, 109, 126, 255 };
const Color COLOR_RED = { 214, 75, 70, 255 };
const Color COLOR_MUTED = { 155, 163, 174, 255 };

Rectangle ui_viewport(void)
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

Vector2 ui_mouse_position(void)
{
    const Rectangle viewport = ui_viewport();
    const Vector2 mouse = GetMousePosition();
    return (Vector2){
        (mouse.x - viewport.x) * (float)SCREEN_WIDTH / viewport.width,
        (mouse.y - viewport.y) * (float)SCREEN_HEIGHT / viewport.height
    };
}

bool ui_button_sized(Rectangle bounds, const char *label, bool enabled, Color accent,
                     int font_size)
{
    const Vector2 mouse = ui_mouse_position();
    const bool hovered = CheckCollisionPointRec(mouse, bounds);
    const Color fill = !enabled ? COLOR_PANEL : (hovered ? COLOR_PANEL_LIGHT : COLOR_PANEL);
    DrawRectangleRounded(bounds, 0.18f, 6, fill);
    DrawRectangleRoundedLines(bounds, 0.18f, 6,
                              enabled && hovered ? accent : (Color){ 74, 82, 93, 255 });
    const int text_width = MeasureText(label, font_size);
    DrawText(label, (int)(bounds.x + (bounds.width - text_width) / 2.0f),
             (int)(bounds.y + (bounds.height - font_size) / 2.0f),
             font_size, enabled ? RAYWHITE : COLOR_MUTED);
    return enabled && hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

bool ui_button(Rectangle bounds, const char *label, bool enabled, Color accent)
{
    return ui_button_sized(bounds, label, enabled, accent, 16);
}
