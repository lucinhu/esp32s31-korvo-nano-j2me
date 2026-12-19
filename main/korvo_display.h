#pragma once
#include "esp_lcd_types.h"
#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

esp_err_t korvo_display_init(esp_lcd_panel_handle_t panel);
void korvo_display_will_update(int x, int y, int w, int h);
bool korvo_display_argb565(uint16_t *dst, const uint32_t *src, int width, int height);
