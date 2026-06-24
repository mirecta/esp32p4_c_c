// PPA-accelerated render path for ESP32-P4.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include "esp_heap_caps.h"
#include "esp_cache.h"
#include "driver/ppa.h"
#include "esp_log.h"

static const char* TAG = "ppa_render";

static constexpr uint32_t PHY_W = 480;
static constexpr uint32_t PHY_H = 800;

static ppa_client_handle_t s_ppa_client     = nullptr;
static uint16_t*           s_interbuf       = nullptr;
static uint32_t            s_interbuf_bytes = 0;
static uint16_t            s_palette[256]   = {};

extern "C" void ppa_render_init(uint16_t* /*physfb*/)
{
    s_interbuf_bytes = 640 * 480 * sizeof(uint16_t);
    s_interbuf = (uint16_t*)heap_caps_malloc(s_interbuf_bytes,
                                              MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
    if (!s_interbuf) { ESP_LOGE(TAG, "interbuf alloc failed"); return; }

    ppa_client_config_t cfg = {};
    cfg.oper_type = PPA_OPERATION_SRM;
    esp_err_t err = ppa_register_client(&cfg, &s_ppa_client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ppa_register_client: %s", esp_err_to_name(err));
        s_ppa_client = nullptr;
    }
    ESP_LOGI(TAG, "PPA SRM ready");
}

extern "C" void ppa_set_palette(const uint8_t* rgb6)
{
    // Don't apply an all-zero palette: game uses it to blank screen during transitions,
    // but it leaves us with no colors for the next frame. Keep the last valid LUT.
    bool all_zero = true;
    for (int i = 0; i < 256; i++) {
        if (rgb6[i*3] || rgb6[i*3+1] || rgb6[i*3+2]) { all_zero = false; break; }
    }
    if (all_zero) {
        printf("[pal] skipping all-zero palette, keeping last valid\n");
        return;
    }

    for (int i = 0; i < 256; i++) {
        uint16_t r6 = rgb6[i*3  ] & 0x3F;
        uint16_t g6 = rgb6[i*3+1] & 0x3F;
        uint16_t b6 = rgb6[i*3+2] & 0x3F;
        uint16_t r5 = r6 >> 1;
        uint16_t b5 = b6 >> 1;
        s_palette[i] = (r5 << 11) | (g6 << 5) | b5;
    }
}

extern "C" void ppa_render_frame(const uint8_t* pixels, int src_w, int src_h,
                                  uint16_t* physfb,
                                  void (*draw_bitmap)(int x, int y, int w, int h, const uint16_t* buf))
{
    if (!s_interbuf || src_w <= 0 || src_h <= 0) return;

    // Stage 1: CPU 8bpp → RGB565
    const int npix = src_w * src_h;
    for (int i = 0; i < npix; i++)
        s_interbuf[i] = s_palette[pixels[i]];

    esp_cache_msync(s_interbuf, (size_t)npix * sizeof(uint16_t),
                    ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);

    // Stage 2: PPA scale + 90° CCW rotate → physfb
    float sx = (float)PHY_H / src_w;
    float sy = (float)PHY_W / src_h;
    float scale = sx < sy ? sx : sy;

    uint32_t out_pic_w = (uint32_t)(src_h * scale + 0.5f);
    uint32_t out_pic_h = (uint32_t)(src_w * scale + 0.5f);
    uint32_t off_x = (PHY_W - out_pic_w) / 2;
    uint32_t off_y = (PHY_H - out_pic_h) / 2;

    if (!s_ppa_client) { draw_bitmap(0, 0, PHY_W, PHY_H, physfb); return; }

    ppa_srm_oper_config_t srm = {};
    srm.in.buffer         = s_interbuf;
    srm.in.pic_w          = (uint32_t)src_w;
    srm.in.pic_h          = (uint32_t)src_h;
    srm.in.block_w        = (uint32_t)src_w;
    srm.in.block_h        = (uint32_t)src_h;
    srm.in.block_offset_x = 0;
    srm.in.block_offset_y = 0;
    srm.in.srm_cm         = PPA_SRM_COLOR_MODE_RGB565;

    srm.out.buffer         = physfb;
    srm.out.buffer_size    = PHY_W * PHY_H * sizeof(uint16_t);
    srm.out.pic_w          = PHY_W;
    srm.out.pic_h          = PHY_H;
    srm.out.block_offset_x = off_x;
    srm.out.block_offset_y = off_y;
    srm.out.srm_cm         = PPA_SRM_COLOR_MODE_RGB565;

    srm.rotation_angle = PPA_SRM_ROTATION_ANGLE_90;
    srm.scale_x        = scale;
    srm.scale_y        = scale;
    srm.rgb_swap       = false;
    srm.byte_swap      = false;
    srm.mode           = PPA_TRANS_MODE_BLOCKING;

    esp_err_t err = ppa_do_scale_rotate_mirror(s_ppa_client, &srm);
    if (err != ESP_OK) { ESP_LOGE(TAG, "ppa srm: %s", esp_err_to_name(err)); return; }

    draw_bitmap(0, 0, (int)PHY_W, (int)PHY_H, physfb);
}
