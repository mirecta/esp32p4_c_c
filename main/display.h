#pragma once

#include "esp_err.h"
#include "esp_lcd_panel_ops.h"

#define LCD_H_RES  480
#define LCD_V_RES  800

// Bring up MIPI-DSI bus, LDO, DBI IO, and ST7701S panel.
// Returns the panel handle via panel_out. Call once at startup.
esp_err_t display_init(esp_lcd_panel_handle_t *panel_out);

// Push an RGB565 bitmap region to the panel (synchronous, CPU copy).
// data must point to (x_end-x_start)*(y_end-y_start)*2 bytes in PSRAM.
esp_err_t display_draw_bitmap(esp_lcd_panel_handle_t panel,
                              int x_start, int y_start,
                              int x_end,   int y_end,
                              const void  *data);
