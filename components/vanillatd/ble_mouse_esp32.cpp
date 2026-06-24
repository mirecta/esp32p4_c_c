// BLE HID mouse driver for ESP32-P4 + C6 co-processor.
// Scans, connects to the first HID mouse it finds, subscribes to reports,
// and feeds movement/button events directly into the game input system.

extern "C" {
#include "nvs_flash.h"
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/util/util.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
}

// Game input APIs (defined in video_esp32.cpp and wwkeyboard_esp32.cpp)
extern void Move_Video_Mouse(float xrel, float yrel);
extern void Get_Video_Mouse(int& x, int& y);
extern "C" void inject_mouse_message(unsigned short vk_key, int x, int y, bool release);
extern "C" void rust_key_push(unsigned short key, bool release);

#define VK_LBUTTON 0x01
#define VK_RBUTTON 0x02
#define VK_MBUTTON 0x03
#define KN_ESC     0x1B

static const char* TAG = "ble_mouse";
static uint8_t     s_own_addr_type;

// ---------------------------------------------------------------------------
// Connection / GATT state

static uint16_t   s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static ble_addr_t s_target_addr;
static bool       s_found_target;
static uint16_t   s_hid_start;
static uint16_t   s_hid_end;

#define MAX_REPORTS 8
static struct {
    uint16_t def_handle;
    uint16_t val_handle;
    uint16_t cccd_handle;
} s_rpt[MAX_REPORTS];
static int s_rpt_count;
static int s_dsc_idx;
static int s_sub_idx;

// ---------------------------------------------------------------------------
// Forward declarations

static int  gap_cb(struct ble_gap_event* ev, void* arg);
static void start_scan(void);
static void do_connect(void);
static int  on_svc_disc(uint16_t conn_handle, const struct ble_gatt_error* err,
                        const struct ble_gatt_svc* svc, void* arg);
static int  on_chr_disc(uint16_t conn_handle, const struct ble_gatt_error* err,
                        const struct ble_gatt_chr* chr, void* arg);
static int  on_dsc_disc(uint16_t conn_handle, const struct ble_gatt_error* err,
                        uint16_t chr_val_handle, const struct ble_gatt_dsc* dsc, void* arg);
static void subscribe_next(uint16_t conn_handle);
static int  on_sub_write(uint16_t conn_handle, const struct ble_gatt_error* err,
                         struct ble_gatt_attr* attr, void* arg);

// ---------------------------------------------------------------------------
// HID report → game events

// 6-byte packed report: [btn(8), X(12), Y(12), wheel(8), pan(8)]
static void dispatch_hid_report(const uint8_t* d, uint16_t len)
{
    if (len < 5) return;

    uint8_t btn = d[0];
    int16_t dx  = (int16_t)((uint16_t)d[1] | ((uint16_t)(d[2] & 0x0F) << 8));
    if (dx & 0x800) dx |= (int16_t)0xF000;
    int16_t dy  = (int16_t)(((uint16_t)(d[2] >> 4) & 0x0F) | ((uint16_t)d[3] << 4));
    if (dy & 0x800) dy |= (int16_t)0xF000;
    int8_t  whl = (int8_t)d[4];

    if (dx || dy)
        Move_Video_Mouse((float)dx, (float)dy);

    static uint8_t prev_btn = 0;
    uint8_t changed = btn ^ prev_btn;
    if (changed) {
        int mx, my;
        Get_Video_Mouse(mx, my);
        // Middle button → ESC key (opens in-game menu)
        if (changed & 0x04)
            rust_key_push(KN_ESC, !(btn & 0x04));

        static const struct { uint8_t mask; unsigned short vk; } btns[2] = {
            { 0x01, VK_LBUTTON },
            { 0x02, VK_RBUTTON },
        };
        for (int i = 0; i < 2; i++) {
            if (changed & btns[i].mask)
                inject_mouse_message(btns[i].vk, mx, my, !(btn & btns[i].mask));
        }
        prev_btn = btn;
    }

    (void)whl;   /* scroll not used by TD */
}

// ---------------------------------------------------------------------------
// Advertising helper

static bool adv_has_hid(const uint8_t* data, uint8_t len)
{
    struct ble_hs_adv_fields f;
    if (ble_hs_adv_parse_fields(&f, data, len) != 0) return false;
    for (int i = 0; i < f.num_uuids16; i++)
        if (BLE_UUID16(&f.uuids16[i])->value == 0x1812) return true;
    return false;
}

// ---------------------------------------------------------------------------
// Scan

static void start_scan(void)
{
    struct ble_gap_disc_params dp = {};
    dp.passive           = 0;
    dp.filter_duplicates = 0;
    int rc = ble_gap_disc(s_own_addr_type, 5000, &dp, gap_cb, NULL);
    if (rc != 0) ESP_LOGW(TAG, "scan start rc=%d", rc);
    else         ESP_LOGI(TAG, "scanning for HID mouse…");
}

// ---------------------------------------------------------------------------
// Connect

static void do_connect(void)
{
    if (s_conn_handle != BLE_HS_CONN_HANDLE_NONE) return;
    ESP_LOGI(TAG, "connecting %02x:%02x:%02x:%02x:%02x:%02x",
             s_target_addr.val[5], s_target_addr.val[4], s_target_addr.val[3],
             s_target_addr.val[2], s_target_addr.val[1], s_target_addr.val[0]);
    int rc = ble_gap_connect(s_own_addr_type, &s_target_addr, 30000, NULL, gap_cb, NULL);
    if (rc != 0) {
        ESP_LOGW(TAG, "connect rc=%d", rc);
        s_found_target = false;
        start_scan();
    }
}

// ---------------------------------------------------------------------------
// Service discovery

static int on_svc_disc(uint16_t conn_handle, const struct ble_gatt_error* err,
                       const struct ble_gatt_svc* svc, void* arg)
{
    if (err->status == 0 && svc) {
        if (ble_uuid_u16(&svc->uuid.u) == 0x1812) {
            s_hid_start = svc->start_handle;
            s_hid_end   = svc->end_handle;
        }
    } else if (err->status == BLE_HS_EDONE) {
        if (s_hid_start)
            ble_gattc_disc_all_chrs(conn_handle, s_hid_start, s_hid_end, on_chr_disc, NULL);
        else
            ESP_LOGW(TAG, "no HID service");
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Characteristic discovery

static int on_chr_disc(uint16_t conn_handle, const struct ble_gatt_error* err,
                       const struct ble_gatt_chr* chr, void* arg)
{
    if (err->status == 0 && chr) {
        uint16_t u16 = ble_uuid_u16(&chr->uuid.u);
        if (u16 == 0x2A4D && s_rpt_count < MAX_REPORTS) {
            s_rpt[s_rpt_count].def_handle  = chr->def_handle;
            s_rpt[s_rpt_count].val_handle  = chr->val_handle;
            s_rpt[s_rpt_count].cccd_handle = 0;
            s_rpt_count++;
        }
    } else if (err->status == BLE_HS_EDONE) {
        ESP_LOGI(TAG, "%d report chrs found", s_rpt_count);
        if (s_rpt_count > 0) {
            s_dsc_idx = 0;
            uint16_t end = (s_rpt_count > 1) ? s_rpt[1].def_handle - 1 : s_hid_end;
            ble_gattc_disc_all_dscs(conn_handle, s_rpt[0].val_handle + 1, end,
                                    on_dsc_disc, NULL);
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Descriptor discovery — locate CCCD (0x2902) for each Report chr

static int on_dsc_disc(uint16_t conn_handle, const struct ble_gatt_error* err,
                       uint16_t /*chr_val_handle*/, const struct ble_gatt_dsc* dsc, void* arg)
{
    if (err->status == 0 && dsc) {
        if (ble_uuid_u16(&dsc->uuid.u) == 0x2902 && s_rpt[s_dsc_idx].cccd_handle == 0)
            s_rpt[s_dsc_idx].cccd_handle = dsc->handle;
    } else if (err->status == BLE_HS_EDONE) {
        if (s_rpt[s_dsc_idx].cccd_handle == 0)
            s_rpt[s_dsc_idx].cccd_handle = s_rpt[s_dsc_idx].val_handle + 1; /* fallback */
        s_dsc_idx++;
        if (s_dsc_idx < s_rpt_count) {
            uint16_t end = (s_dsc_idx + 1 < s_rpt_count)
                           ? s_rpt[s_dsc_idx + 1].def_handle - 1 : s_hid_end;
            ble_gattc_disc_all_dscs(conn_handle, s_rpt[s_dsc_idx].val_handle + 1, end,
                                    on_dsc_disc, NULL);
        } else {
            s_sub_idx = 0;
            subscribe_next(conn_handle);
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// CCCD subscription

static int on_sub_write(uint16_t conn_handle, const struct ble_gatt_error* err,
                        struct ble_gatt_attr* /*attr*/, void* arg)
{
    if (err->status != 0) ESP_LOGW(TAG, "CCCD write failed rc=%d report[%d]", err->status, s_sub_idx);
    s_sub_idx++;
    subscribe_next(conn_handle);
    return 0;
}

static void subscribe_next(uint16_t conn_handle)
{
    while (s_sub_idx < s_rpt_count && s_rpt[s_sub_idx].cccd_handle == 0)
        s_sub_idx++;
    if (s_sub_idx >= s_rpt_count) {
        ESP_LOGI(TAG, "=== mouse ready ===");
        return;
    }
    static const uint8_t notify_val[2] = { 0x01, 0x00 };
    ble_gattc_write_flat(conn_handle, s_rpt[s_sub_idx].cccd_handle,
                         notify_val, sizeof(notify_val), on_sub_write, NULL);
}

// ---------------------------------------------------------------------------
// GAP event callback

static int gap_cb(struct ble_gap_event* ev, void* arg)
{
    switch (ev->type) {

    case BLE_GAP_EVENT_DISC: {
        struct ble_gap_disc_desc* d = &ev->disc;
        if (adv_has_hid(d->data, d->length_data) && !s_found_target) {
            s_found_target = true;
            s_target_addr  = d->addr;
            ESP_LOGI(TAG, "HID mouse found: %02x:%02x:%02x:%02x:%02x:%02x",
                     d->addr.val[5], d->addr.val[4], d->addr.val[3],
                     d->addr.val[2], d->addr.val[1], d->addr.val[0]);
        }
        break;
    }

    case BLE_GAP_EVENT_DISC_COMPLETE:
        if (s_found_target) do_connect();
        else                start_scan();
        break;

    case BLE_GAP_EVENT_CONNECT:
        if (ev->connect.status == 0) {
            s_conn_handle = ev->connect.conn_handle;
            s_hid_start = s_hid_end = 0;
            s_rpt_count = s_dsc_idx = s_sub_idx = 0;
            int rc = ble_gap_security_initiate(s_conn_handle);
            if (rc != 0)
                ble_gattc_disc_all_svcs(s_conn_handle, on_svc_disc, NULL);
        } else {
            ESP_LOGW(TAG, "connect failed status=%d", ev->connect.status);
            s_found_target = false;
            start_scan();
        }
        break;

    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "disconnected reason=%d — rescanning", ev->disconnect.reason);
        s_conn_handle  = BLE_HS_CONN_HANDLE_NONE;
        s_found_target = false;
        start_scan();
        break;

    case BLE_GAP_EVENT_NOTIFY_RX: {
        struct os_mbuf* om = ev->notify_rx.om;
        uint16_t len = OS_MBUF_PKTLEN(om);
        uint8_t  buf[32];
        if (len > sizeof(buf)) len = sizeof(buf);
        os_mbuf_copydata(om, 0, len, buf);
        dispatch_hid_report(buf, len);
        break;
    }

    case BLE_GAP_EVENT_ENC_CHANGE:
        if (ev->enc_change.conn_handle == s_conn_handle)
            ble_gattc_disc_all_svcs(s_conn_handle, on_svc_disc, NULL);
        break;

    case BLE_GAP_EVENT_REPEAT_PAIRING:
        return BLE_GAP_REPEAT_PAIRING_RETRY;

    default:
        break;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// NimBLE host callbacks

static void on_ble_sync(void)
{
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &s_own_addr_type);
    ESP_LOGI(TAG, "BLE ready — scanning for mouse");
    start_scan();
}

static void on_ble_reset(int reason)
{
    ESP_LOGW(TAG, "NimBLE reset reason=%d", reason);
}

static void nimble_task(void* pv)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

// ---------------------------------------------------------------------------
// Public entry point — call once before the game starts

extern "C" void ble_mouse_init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(nimble_port_init());

    ble_hs_cfg.reset_cb          = on_ble_reset;
    ble_hs_cfg.sync_cb           = on_ble_sync;
    ble_hs_cfg.sm_io_cap         = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding        = 1;
    ble_hs_cfg.sm_sc             = 1;
    ble_hs_cfg.sm_our_key_dist   = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;

    nimble_port_freertos_init(nimble_task);
    ESP_LOGI(TAG, "BLE mouse driver started");
}
