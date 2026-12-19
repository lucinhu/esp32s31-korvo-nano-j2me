#pragma once
#include "launcher_layout.h"
#include <stdbool.h>
#include <stdint.h>

#define UI_BG 0x0863
#define UI_TEXT 0xe77e
#define UI_MUTED 0x8d36
#define UI_ACCENT 0x4eb8

typedef struct { const char *label; int key, x, y, w, h; } launcher_button;
extern const launcher_button launcher_buttons[];
extern const unsigned launcher_button_count;

void launcher_ui_game(int width, int height, bool fps, bool pixel_perfect, bool ppa_scale);
void launcher_ui_key(unsigned index, bool pressed);
void launcher_ui_fps(bool enabled);
void launcher_ui_scale(int width, int height, bool pixel_perfect, bool ppa_scale);
void launcher_ui_volume(int volume);
void launcher_ui_menu_begin(const char *storage, unsigned count, bool fps);
void launcher_ui_menu_row(unsigned row, unsigned index, const char *title);
typedef struct {
    bool parallel, simd, ppafill, ppa_scale;
    bool pixel_perfect, fps;
    int jit_mode;          /* 0 off, 1 execute, 2 probe */
    bool jit_internal;
    int width, height, volume;
} launcher_settings_state;

void launcher_ui_menu_end(unsigned page, unsigned pages, int width, int height, bool pixel_perfect);
void launcher_ui_settings(const launcher_settings_state *state);
