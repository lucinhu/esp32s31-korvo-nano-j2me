#pragma once
#include <stdbool.h>
#include <stddef.h>

#define LAUNCHER_VIEW_W 392
#define LAUNCHER_VIEW_H 432
#define LAUNCHER_VIEW_TOP 44
#define LAUNCHER_FPS_X 672
#define LAUNCHER_FPS_Y 6
#define LAUNCHER_FPS_W 116
#define LAUNCHER_FPS_H 32
#define LAUNCHER_MENU_X 12
#define LAUNCHER_MENU_Y 6
#define LAUNCHER_MENU_W 112
#define LAUNCHER_MENU_H 32
#define LAUNCHER_ROW_Y 90
#define LAUNCHER_ROW_STEP 48
#define LAUNCHER_ROW_H 42
#define LAUNCHER_NAV_Y 394
#define LAUNCHER_NAV_H 48
#define LAUNCHER_SCALE_X 520
#define LAUNCHER_SCALE_Y 6
#define LAUNCHER_SCALE_W 140
#define LAUNCHER_SCALE_H 32
#define LAUNCHER_MENU_SCALE_X 556
#define LAUNCHER_MENU_SCALE_Y 450
#define LAUNCHER_MENU_SCALE_W 224
#define LAUNCHER_MENU_SCALE_H 26
#define LAUNCHER_SETUP_X 520
#define LAUNCHER_SETUP_Y 6
#define LAUNCHER_SETUP_W 140
#define LAUNCHER_SETUP_H 32
#define LAUNCHER_SETTINGS_CARD_X0 20
#define LAUNCHER_SETTINGS_CARD_Y0 88
#define LAUNCHER_SETTINGS_CARD_W 372
#define LAUNCHER_SETTINGS_CARD_H 54
#define LAUNCHER_SETTINGS_COL_GAP 16
#define LAUNCHER_SETTINGS_ROW_GAP 8
#define LAUNCHER_SETTINGS_BACK_X 20
#define LAUNCHER_SETTINGS_BACK_Y 412
#define LAUNCHER_SETTINGS_BACK_W 180
#define LAUNCHER_SETTINGS_BACK_H 48
#define LAUNCHER_SETTINGS_VOL_MINUS_DX 196
#define LAUNCHER_SETTINGS_VOL_VALUE_DX 242
#define LAUNCHER_SETTINGS_VOL_PLUS_DX 304
#define LAUNCHER_SETTINGS_VOL_VALUE_W 60
#define LAUNCHER_SETTINGS_VOL_BTN_W 44
#define LAUNCHER_SETTINGS_VOL_BTN_Y 9
#define LAUNCHER_SETTINGS_VOL_BTN_H 36

enum {
    LAUNCHER_SET_PARALLEL = 0,
    LAUNCHER_SET_SIMD,
    LAUNCHER_SET_PPAFILL,
    LAUNCHER_SET_PPASCALE,
    LAUNCHER_SET_JIT,
    LAUNCHER_SET_JITMEM,
    LAUNCHER_SET_SCALE,
    LAUNCHER_SET_RES,
    LAUNCHER_SET_FPS,
    LAUNCHER_SET_VOLUME,
    LAUNCHER_SET_COUNT
};

typedef struct { int x, y, w, h; } launcher_rect;

static inline launcher_rect launcher_setting_card(int index)
{
    int col = index & 1, row = index >> 1;
    return (launcher_rect){
        LAUNCHER_SETTINGS_CARD_X0 + col * (LAUNCHER_SETTINGS_CARD_W + LAUNCHER_SETTINGS_COL_GAP),
        LAUNCHER_SETTINGS_CARD_Y0 + row * (LAUNCHER_SETTINGS_CARD_H + LAUNCHER_SETTINGS_ROW_GAP),
        LAUNCHER_SETTINGS_CARD_W, LAUNCHER_SETTINGS_CARD_H
    };
}

/* Largest integer scale that fits the game viewport. */
static inline int launcher_pixel_scale(int width, int height)
{
    if (width <= 0 || height <= 0) return 0;
    int scale_x = LAUNCHER_VIEW_W / width;
    int scale_y = LAUNCHER_VIEW_H / height;
    return scale_x < scale_y ? scale_x : scale_y;
}

/* Choose the largest PPA SRM scale n + k/16 that fits the game viewport.
 * The S31 PPA scaling register has a 4-bit fraction and computes the output
 * size as n*size + (k*size)/16 using integer division. */
static inline launcher_rect launcher_game_rect_scale(int width, int height,
                                                     bool pixel_perfect,
                                                     bool ppa_scale,
                                                     int *scale_int,
                                                     int *scale_frac)
{
    if (scale_int) *scale_int = 0;
    if (scale_frac) *scale_frac = 0;
    if (width <= 0 || height <= 0) return (launcher_rect){0};
    if (pixel_perfect) {
        int scale = launcher_pixel_scale(width, height);
        /* The launcher's supported 64..320 dimensions always fit at 1x. */
        if (scale < 1) return (launcher_rect){0};
        int w = width * scale, h = height * scale;
        if (scale_int) *scale_int = ppa_scale ? scale : 0;
        if (scale_frac) *scale_frac = 0;
        return (launcher_rect){(800 - w) / 2,
            LAUNCHER_VIEW_TOP + (LAUNCHER_VIEW_H - h) / 2, w, h};
    }
    if (ppa_scale) {
        int best_n = 0, best_k = 0, best_rank = -1, best_w = 0, best_h = 0;
        for (int n = 1; n <= 8; ++n) {
            for (int k = 0; k < 16; ++k) {
                int w = width * n + (width * k) / 16;
                int h = height * n + (height * k) / 16;
                if (w > LAUNCHER_VIEW_W || h > LAUNCHER_VIEW_H) continue;
                int rank = n * 16 + k;
                if (rank > best_rank) {
                    best_rank = rank; best_n = n; best_k = k;
                    best_w = w; best_h = h;
                }
            }
        }
        if (best_rank >= 0) {
            if (scale_int) *scale_int = best_n;
            if (scale_frac) *scale_frac = best_k;
            return (launcher_rect){(800 - best_w) / 2,
                LAUNCHER_VIEW_TOP + (LAUNCHER_VIEW_H - best_h) / 2, best_w, best_h};
        }
    }
    int w = LAUNCHER_VIEW_W, h = height * LAUNCHER_VIEW_W / width;
    if (h > LAUNCHER_VIEW_H) { h = LAUNCHER_VIEW_H; w = width * h / height; }
    return (launcher_rect){(800 - w) / 2,
        LAUNCHER_VIEW_TOP + (LAUNCHER_VIEW_H - h) / 2, w, h};
}

static inline launcher_rect launcher_game_rect(int width, int height, bool pixel_perfect)
{
    return launcher_game_rect_scale(width, height, pixel_perfect, false, NULL, NULL);
}
