#pragma once
#include "esp_lcd_types.h"
#include "esp_err.h"

esp_err_t korvo_display_init(esp_lcd_panel_handle_t panel);
void korvo_display_will_update(int x, int y, int w, int h);
