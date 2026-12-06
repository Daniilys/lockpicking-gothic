#ifndef UI_H
#define UI_H

#include "raylib.h"

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720

extern const Color COLOR_BG;
extern const Color COLOR_PANEL;
extern const Color COLOR_PANEL_LIGHT;
extern const Color COLOR_GOLD;
extern const Color COLOR_GREEN;
extern const Color COLOR_BLUE;
extern const Color COLOR_RED;
extern const Color COLOR_MUTED;

Rectangle ui_viewport(void);
Vector2 ui_mouse_position(void);
bool ui_button_sized(Rectangle bounds, const char *label, bool enabled, Color accent,
                     int font_size);
bool ui_button(Rectangle bounds, const char *label, bool enabled, Color accent);

#endif
