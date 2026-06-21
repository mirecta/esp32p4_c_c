// MIPI-DSI panel bringup for JC4880P443C (ST7701S, 480x800 portrait).
// Translated from angry-game-p4/firmware/src/display.rs.
//
// Pin map:
//   GPIO 23 — LCD backlight (active high)
//   GPIO  5 — LCD reset     (active low)
//   LDO ch3 @ 2500mV → VDD_MIPI_DPHY

#include "display.h"

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7701.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"

static const char *TAG = "display";

#define LCD_BACKLIGHT_GPIO  23
#define LCD_RESET_GPIO       5
#define DSI_PHY_LDO_CHAN     3
#define DSI_PHY_LDO_MV    2500

// ---------------------------------------------------------------------------
// Vendor-specific init sequence for JC4880P443C (39 commands).
// The generic esp_lcd_st7701 component defaults differ in C0/C1/C2/B0/B1
// and produce a black screen on this panel. Source: angry-game-p4 display.rs
// which was taken from vendor's esp_lcd_st7701 v1.1.3 local copy.
// ---------------------------------------------------------------------------

static const uint8_t D_FF1[] = {0x77,0x01,0x00,0x00,0x13};
static const uint8_t D_EF1[] = {0x08};
static const uint8_t D_FF2[] = {0x77,0x01,0x00,0x00,0x10};
static const uint8_t D_C0[]  = {0x63,0x00};
static const uint8_t D_C1[]  = {0x0D,0x02};
static const uint8_t D_C2[]  = {0x10,0x08};
static const uint8_t D_CC[]  = {0x10};
static const uint8_t D_B0[]  = {0x80,0x09,0x53,0x0C,0xD0,0x07,0x0C,0x09,
                                 0x09,0x28,0x06,0xD4,0x13,0x69,0x2B,0x71};
static const uint8_t D_B1[]  = {0x80,0x94,0x5A,0x10,0xD3,0x06,0x0A,0x08,
                                 0x08,0x25,0x03,0xD3,0x12,0x66,0x6A,0x0D};
static const uint8_t D_FF3[] = {0x77,0x01,0x00,0x00,0x11};
static const uint8_t D_B0b[] = {0x5D};
static const uint8_t D_B1b[] = {0x58};
static const uint8_t D_B2[]  = {0x87};
static const uint8_t D_B3[]  = {0x80};
static const uint8_t D_B5[]  = {0x4E};
static const uint8_t D_B7[]  = {0x85};
static const uint8_t D_B8[]  = {0x21};
static const uint8_t D_B9[]  = {0x10,0x1F};
static const uint8_t D_BB[]  = {0x03};
static const uint8_t D_BC[]  = {0x00};
static const uint8_t D_C1b[] = {0x78};
static const uint8_t D_C2b[] = {0x78};
static const uint8_t D_D0[]  = {0x88};
static const uint8_t D_E0[]  = {0x00,0x3A,0x02};
static const uint8_t D_E1[]  = {0x04,0xA0,0x00,0xA0,0x05,0xA0,0x00,0xA0,0x00,0x40,0x40};
static const uint8_t D_E2[]  = {0x30,0x00,0x40,0x40,0x32,0xA0,0x00,0xA0,
                                 0x00,0xA0,0x00,0xA0,0x00};
static const uint8_t D_E3[]  = {0x00,0x00,0x33,0x33};
static const uint8_t D_E4[]  = {0x44,0x44};
static const uint8_t D_E5[]  = {0x09,0x2E,0xA0,0xA0,0x0B,0x30,0xA0,0xA0,
                                 0x05,0x2A,0xA0,0xA0,0x07,0x2C,0xA0,0xA0};
static const uint8_t D_E6[]  = {0x00,0x00,0x33,0x33};
static const uint8_t D_E7[]  = {0x44,0x44};
static const uint8_t D_E8[]  = {0x08,0x2D,0xA0,0xA0,0x0A,0x2F,0xA0,0xA0,
                                 0x04,0x29,0xA0,0xA0,0x06,0x2B,0xA0,0xA0};
static const uint8_t D_EB[]  = {0x00,0x00,0x4E,0x4E,0x00,0x00,0x00};
static const uint8_t D_EC[]  = {0x08,0x01};
static const uint8_t D_ED[]  = {0xB0,0x2B,0x98,0xA4,0x56,0x7F,0xFF,0xFF,
                                 0xFF,0xFF,0xF7,0x65,0x4A,0x89,0xB2,0x0B};
static const uint8_t D_EF2[] = {0x08,0x08,0x08,0x45,0x3F,0x54};
static const uint8_t D_FF4[] = {0x77,0x01,0x00,0x00,0x00};
static const uint8_t D_11[]  = {0x00};
static const uint8_t D_29[]  = {0x00};

#define C(cmd, buf, delay)  {(cmd), (buf), sizeof(buf), (delay)}

static const st7701_lcd_init_cmd_t s_init_cmds[] = {
    C(0xFF, D_FF1,  0),
    C(0xEF, D_EF1,  0),
    C(0xFF, D_FF2,  0),
    C(0xC0, D_C0,   0),
    C(0xC1, D_C1,   0),
    C(0xC2, D_C2,   0),
    C(0xCC, D_CC,   0),
    C(0xB0, D_B0,   0),
    C(0xB1, D_B1,   0),
    C(0xFF, D_FF3,  0),
    C(0xB0, D_B0b,  0),
    C(0xB1, D_B1b,  0),
    C(0xB2, D_B2,   0),
    C(0xB3, D_B3,   0),
    C(0xB5, D_B5,   0),
    C(0xB7, D_B7,   0),
    C(0xB8, D_B8,   0),
    C(0xB9, D_B9,   0),
    C(0xBB, D_BB,   0),
    C(0xBC, D_BC,   0),
    C(0xC1, D_C1b,  0),
    C(0xC2, D_C2b,  0),
    C(0xD0, D_D0,   0),
    C(0xE0, D_E0,   0),
    C(0xE1, D_E1,   0),
    C(0xE2, D_E2,   0),
    C(0xE3, D_E3,   0),
    C(0xE4, D_E4,   0),
    C(0xE5, D_E5,   0),
    C(0xE6, D_E6,   0),
    C(0xE7, D_E7,   0),
    C(0xE8, D_E8,   0),
    C(0xEB, D_EB,   0),
    C(0xEC, D_EC,   0),
    C(0xED, D_ED,   0),
    C(0xEF, D_EF2,  0),
    C(0xFF, D_FF4,  0),
    C(0x11, D_11,  120),  // SLPOUT — wait 120ms
    C(0x29, D_29,   20),  // DISPON — wait 20ms
};
#undef C

#define INIT_CMDS_COUNT  (sizeof(s_init_cmds) / sizeof(s_init_cmds[0]))

// ---------------------------------------------------------------------------

esp_err_t display_init(esp_lcd_panel_handle_t *panel_out)
{
    static esp_ldo_channel_handle_t ldo    = NULL;
    static esp_lcd_dsi_bus_handle_t dsi    = NULL;
    static esp_lcd_panel_io_handle_t io    = NULL;

    // 1. Backlight on
    gpio_config_t bk = {
        .pin_bit_mask = 1ULL << LCD_BACKLIGHT_GPIO,
        .mode         = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&bk), TAG, "backlight gpio_config");
    ESP_RETURN_ON_ERROR(gpio_set_level(LCD_BACKLIGHT_GPIO, 1), TAG, "backlight set");
    ESP_LOGI(TAG, "backlight on (GPIO %d)", LCD_BACKLIGHT_GPIO);

    // 2. Power MIPI-DSI PHY
    esp_ldo_channel_config_t ldo_cfg = {
        .chan_id    = DSI_PHY_LDO_CHAN,
        .voltage_mv = DSI_PHY_LDO_MV,
    };
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_cfg, &ldo), TAG, "LDO acquire");
    ESP_LOGI(TAG, "MIPI PHY LDO ch%d @ %d mV", DSI_PHY_LDO_CHAN, DSI_PHY_LDO_MV);

    // 3. MIPI-DSI bus — use PLL_F20M explicitly; pre-v3 silicon aborts with DEFAULT (= XTAL)
    esp_lcd_dsi_bus_config_t bus_cfg = {
        .bus_id            = 0,
        .num_data_lanes    = 2,
        .phy_clk_src       = MIPI_DSI_PHY_PLLREF_CLK_SRC_PLL_F20M,
        .lane_bit_rate_mbps = 500,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_cfg, &dsi), TAG, "new_dsi_bus");

    // 4. DBI panel IO (command channel)
    esp_lcd_dbi_io_config_t dbi_cfg = {
        .virtual_channel = 0,
        .lcd_cmd_bits    = 8,
        .lcd_param_bits  = 8,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(dsi, &dbi_cfg, &io), TAG, "new_panel_io_dbi");

    // 5. DPI panel config — 480x800 RGB565 @ 60Hz
    // Macro name says "480_360" but h=480, v=800 is correct for this panel
    esp_lcd_dpi_panel_config_t dpi_cfg = ST7701_480_360_PANEL_60HZ_DPI_CONFIG(LCD_COLOR_PIXEL_FORMAT_RGB565);
    dpi_cfg.flags.use_dma2d = false;  // synchronous CPU copy; no completion semaphore needed

    // 6. Vendor config with our panel-specific init sequence
    st7701_vendor_config_t vendor = {
        .init_cmds      = s_init_cmds,
        .init_cmds_size = INIT_CMDS_COUNT,
        .mipi_config    = {
            .dsi_bus    = dsi,
            .dpi_config = &dpi_cfg,
        },
        .flags = { .use_mipi_interface = 1 },
    };

    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num     = LCD_RESET_GPIO,
        .rgb_ele_order      = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel     = 16,
        .vendor_config      = &vendor,
    };

    // 7. Create, reset, init, display on
    esp_lcd_panel_handle_t panel;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7701(io, &panel_cfg, &panel), TAG, "new_panel_st7701");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel),        TAG, "panel_reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel),         TAG, "panel_init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel, true), TAG, "disp_on");
    ESP_LOGI(TAG, "panel ON — %dx%d RGB565", LCD_H_RES, LCD_V_RES);

    *panel_out = panel;
    return ESP_OK;
}

esp_err_t display_draw_bitmap(esp_lcd_panel_handle_t panel,
                              int x_start, int y_start,
                              int x_end,   int y_end,
                              const void  *data)
{
    return esp_lcd_panel_draw_bitmap(panel, x_start, y_start, x_end, y_end, data);
}
