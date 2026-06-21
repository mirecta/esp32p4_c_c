#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "display.h"

static const char *TAG = "main";

// RGB565 color helpers — no byte-swap needed for ST7701 via MIPI-DSI on P4
#define RGB565(r5, g6, b5)  ((uint16_t)(((r5) << 11) | ((g6) << 5) | (b5)))
#define RED    RGB565(31,  0,  0)
#define GREEN  RGB565( 0, 63,  0)
#define BLUE   RGB565( 0,  0, 31)
#define WHITE  RGB565(31, 63, 31)
#define BLACK  RGB565( 0,  0,  0)
#define YELLOW RGB565(31, 63,  0)

static void fill_solid(uint16_t *fb, uint16_t color, int w, int h)
{
    int n = w * h;
    for (int i = 0; i < n; i++) fb[i] = color;
}

static void draw_color_bars(uint16_t *fb, int w, int h)
{
    static const uint16_t bars[] = {RED, GREEN, BLUE, YELLOW, WHITE, BLACK};
    int nb = sizeof(bars) / sizeof(bars[0]);
    int band = h / nb;
    for (int y = 0; y < h; y++) {
        uint16_t col = bars[(y / band) % nb];
        for (int x = 0; x < w; x++) fb[y * w + x] = col;
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "CNC ESP32-P4 starting");

    esp_lcd_panel_handle_t panel;
    ESP_ERROR_CHECK(display_init(&panel));

    // Allocate full-screen framebuffer in PSRAM
    size_t fb_bytes = LCD_H_RES * LCD_V_RES * sizeof(uint16_t);
    uint16_t *fb = heap_caps_malloc(fb_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
    if (!fb) {
        ESP_LOGE(TAG, "framebuffer alloc failed (%u bytes)", (unsigned)fb_bytes);
        return;
    }
    ESP_LOGI(TAG, "framebuffer: %u KB in PSRAM", (unsigned)(fb_bytes / 1024));

    // Test 1: color bars
    draw_color_bars(fb, LCD_H_RES, LCD_V_RES);
    display_draw_bitmap(panel, 0, 0, LCD_H_RES, LCD_V_RES, fb);
    ESP_LOGI(TAG, "color bars drawn");
    vTaskDelay(pdMS_TO_TICKS(2000));

    // Test 2: cycle solid colors
    static const uint16_t colors[] = {RED, GREEN, BLUE, WHITE, BLACK};
    int nc = sizeof(colors) / sizeof(colors[0]);
    for (int i = 0; i < nc; i++) {
        fill_solid(fb, colors[i], LCD_H_RES, LCD_V_RES);
        display_draw_bitmap(panel, 0, 0, LCD_H_RES, LCD_V_RES, fb);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    // Back to color bars and idle
    draw_color_bars(fb, LCD_H_RES, LCD_V_RES);
    display_draw_bitmap(panel, 0, 0, LCD_H_RES, LCD_V_RES, fb);
    ESP_LOGI(TAG, "LCD test done — idle");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
