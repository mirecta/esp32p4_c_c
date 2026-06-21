//! MIPI-DSI panel bringup for the JC4880P443C (ST7701S, 480×800 portrait).
//!
//! Transliterated almost verbatim from the vendor's ESP-IDF C reference
//! `idf_examples/ESP-IDF/esp_draw_bit/main/main.c`. If something here looks
//! weird, check that file before changing this one — the panel timings come
//! from the ST7701 component's `ST7701_480_360_PANEL_60HZ_DPI_CONFIG()`
//! macro (the macro's name is misleading — it actually configures 480×800).
//!
//! Pin map (from doc/extracted/.../5-Schematic + esp_draw_bit/main/main.c):
//!   GPIO 23 — LCD backlight (active high)
//!   GPIO  5 — LCD reset (active low)
//!   GPIO  7 — touch I2C SDA   (not used here; see touch.rs)
//!   GPIO  8 — touch I2C SCL

use std::ptr;

use esp_idf_sys as sys;

pub const LCD_H_RES: u32 = 480;
pub const LCD_V_RES: u32 = 800;

const LCD_BACKLIGHT_GPIO: i32 = 23;
const LCD_RESET_GPIO: i32 = 5;

/// LDO channel that powers the MIPI-DSI PHY on the ESP32-P4 (VO3 → VDD_MIPI_DPHY).
const DSI_PHY_LDO_CHAN: i32 = 3;
const DSI_PHY_LDO_VOLTAGE_MV: i32 = 2500;

/// Returned panel handle plus the keep-alive handles we mustn't drop.
pub struct Display {
    pub panel: sys::esp_lcd_panel_handle_t,
    _io: sys::esp_lcd_panel_io_handle_t,
    _dsi_bus: sys::esp_lcd_dsi_bus_handle_t,
    _ldo: sys::esp_ldo_channel_handle_t,
}

unsafe impl Send for Display {}

// Panel-specific init sequence from vendor's local esp_lcd_st7701 v1.1.3.
// The generic v2.0.2 component defaults differ in C0/C1/C2/B0/B1 and produce a black screen.
// Each c!() block declares a `static` for its byte data so the pointer has 'static lifetime.
fn panel_init_cmds() -> [sys::lcd_st7701::st7701_lcd_init_cmd_t; 39] {
    use std::ffi::c_void;
    use sys::lcd_st7701::st7701_lcd_init_cmd_t;
    macro_rules! c {
        ($cmd:expr, [$($b:expr),+], $delay:expr) => {{
            static DATA: &[u8] = &[$($b as u8),+];
            st7701_lcd_init_cmd_t {
                cmd: $cmd as _,
                data: DATA.as_ptr() as *const c_void,
                data_bytes: DATA.len(),
                delay_ms: $delay as _,
            }
        }};
    }
    [
        c!(0xFF, [0x77,0x01,0x00,0x00,0x13], 0),
        c!(0xEF, [0x08], 0),
        c!(0xFF, [0x77,0x01,0x00,0x00,0x10], 0),
        c!(0xC0, [0x63,0x00], 0),
        c!(0xC1, [0x0D,0x02], 0),
        c!(0xC2, [0x10,0x08], 0),
        c!(0xCC, [0x10], 0),
        c!(0xB0, [0x80,0x09,0x53,0x0C,0xD0,0x07,0x0C,0x09,0x09,0x28,0x06,0xD4,0x13,0x69,0x2B,0x71], 0),
        c!(0xB1, [0x80,0x94,0x5A,0x10,0xD3,0x06,0x0A,0x08,0x08,0x25,0x03,0xD3,0x12,0x66,0x6A,0x0D], 0),
        c!(0xFF, [0x77,0x01,0x00,0x00,0x11], 0),
        c!(0xB0, [0x5D], 0),
        c!(0xB1, [0x58], 0),
        c!(0xB2, [0x87], 0),
        c!(0xB3, [0x80], 0),
        c!(0xB5, [0x4E], 0),
        c!(0xB7, [0x85], 0),
        c!(0xB8, [0x21], 0),
        c!(0xB9, [0x10,0x1F], 0),
        c!(0xBB, [0x03], 0),
        c!(0xBC, [0x00], 0),
        c!(0xC1, [0x78], 0),
        c!(0xC2, [0x78], 0),
        c!(0xD0, [0x88], 0),
        c!(0xE0, [0x00,0x3A,0x02], 0),
        c!(0xE1, [0x04,0xA0,0x00,0xA0,0x05,0xA0,0x00,0xA0,0x00,0x40,0x40], 0),
        c!(0xE2, [0x30,0x00,0x40,0x40,0x32,0xA0,0x00,0xA0,0x00,0xA0,0x00,0xA0,0x00], 0),
        c!(0xE3, [0x00,0x00,0x33,0x33], 0),
        c!(0xE4, [0x44,0x44], 0),
        c!(0xE5, [0x09,0x2E,0xA0,0xA0,0x0B,0x30,0xA0,0xA0,0x05,0x2A,0xA0,0xA0,0x07,0x2C,0xA0,0xA0], 0),
        c!(0xE6, [0x00,0x00,0x33,0x33], 0),
        c!(0xE7, [0x44,0x44], 0),
        c!(0xE8, [0x08,0x2D,0xA0,0xA0,0x0A,0x2F,0xA0,0xA0,0x04,0x29,0xA0,0xA0,0x06,0x2B,0xA0,0xA0], 0),
        c!(0xEB, [0x00,0x00,0x4E,0x4E,0x00,0x00,0x00], 0),
        c!(0xEC, [0x08,0x01], 0),
        c!(0xED, [0xB0,0x2B,0x98,0xA4,0x56,0x7F,0xFF,0xFF,0xFF,0xFF,0xF7,0x65,0x4A,0x89,0xB2,0x0B], 0),
        c!(0xEF, [0x08,0x08,0x08,0x45,0x3F,0x54], 0),
        c!(0xFF, [0x77,0x01,0x00,0x00,0x00], 0),
        c!(0x11, [0x00], 120), // SLPOUT — 120 ms
        c!(0x29, [0x00], 20),  // DISPON — 20 ms
    ]
}

/// Bring up backlight, MIPI-DSI PHY, DSI bus, DBI IO, and the ST7701S panel.
/// After this returns, the panel is reset, initialised, and ON.
pub fn init() -> anyhow::Result<Display> {
    unsafe {
        log::info!("[display] enabling backlight on GPIO {LCD_BACKLIGHT_GPIO}");
        let bk_cfg = sys::gpio_config_t {
            pin_bit_mask: 1u64 << LCD_BACKLIGHT_GPIO,
            mode: sys::gpio_mode_t_GPIO_MODE_OUTPUT,
            pull_up_en: sys::gpio_pullup_t_GPIO_PULLUP_DISABLE,
            pull_down_en: sys::gpio_pulldown_t_GPIO_PULLDOWN_DISABLE,
            intr_type: sys::gpio_int_type_t_GPIO_INTR_DISABLE,
            ..Default::default()
        };
        check("gpio_config(backlight)", sys::gpio_config(&bk_cfg))?;
        check(
            "gpio_set_level(backlight, 1)",
            sys::gpio_set_level(LCD_BACKLIGHT_GPIO, 1),
        )?;

        log::info!("[display] powering MIPI-DSI PHY via LDO ch{DSI_PHY_LDO_CHAN} @ {DSI_PHY_LDO_VOLTAGE_MV}mV");
        let ldo_cfg = sys::esp_ldo_channel_config_t {
            chan_id: DSI_PHY_LDO_CHAN,
            voltage_mv: DSI_PHY_LDO_VOLTAGE_MV,
            flags: Default::default(),
        };
        let mut ldo: sys::esp_ldo_channel_handle_t = ptr::null_mut();
        check(
            "esp_ldo_acquire_channel",
            sys::esp_ldo_acquire_channel(&ldo_cfg, &mut ldo),
        )?;

        log::info!("[display] creating MIPI-DSI bus (2 lanes @ 500 Mbps)");
        let bus_cfg = sys::esp_lcd_dsi_bus_config_t {
            bus_id: 0,
            num_data_lanes: 2,
            // Pre-v3 silicon requires PLL_F20M (= DEFAULT_LEGACY). DEFAULT maps to
            // SOC_MOD_CLK_XTAL which has no case in mipi_dsi_ll_set_phy_pllref_clock_source and aborts.
            phy_clk_src: sys::soc_periph_mipi_dsi_phy_pllref_clk_src_t_MIPI_DSI_PHY_PLLREF_CLK_SRC_PLL_F20M,
            lane_bit_rate_mbps: 500.0,
        };
        let mut dsi_bus: sys::esp_lcd_dsi_bus_handle_t = ptr::null_mut();
        check(
            "esp_lcd_new_dsi_bus",
            sys::esp_lcd_new_dsi_bus(&bus_cfg, &mut dsi_bus),
        )?;

        log::info!("[display] creating DBI panel IO (cmd 8b, param 8b)");
        let dbi_cfg = sys::esp_lcd_dbi_io_config_t {
            virtual_channel: 0,
            lcd_cmd_bits: 8,
            lcd_param_bits: 8,
        };
        let mut io: sys::esp_lcd_panel_io_handle_t = ptr::null_mut();
        check(
            "esp_lcd_new_panel_io_dbi",
            sys::esp_lcd_new_panel_io_dbi(dsi_bus, &dbi_cfg, &mut io),
        )?;

        log::info!("[display] configuring DPI panel ({LCD_H_RES}×{LCD_V_RES} RGB565 @ 60Hz)");
        // Mirrors ST7701_480_360_PANEL_60HZ_DPI_CONFIG(RGB565) verbatim.
        // Despite the macro name, h_size=480 and v_size=800 is correct for this panel.
        let mut dpi_cfg = sys::esp_lcd_dpi_panel_config_t {
            dpi_clk_src: sys::soc_periph_mipi_dsi_dpi_clk_src_t_MIPI_DSI_DPI_CLK_SRC_DEFAULT,
            dpi_clock_freq_mhz: 34.0,
            virtual_channel: 0,
            pixel_format: sys::lcd_color_rgb_pixel_format_t_LCD_COLOR_PIXEL_FORMAT_RGB565,
            num_fbs: 1,
            video_timing: sys::esp_lcd_video_timing_t {
                h_size: LCD_H_RES,
                v_size: LCD_V_RES,
                hsync_back_porch: 42,
                hsync_pulse_width: 12,
                hsync_front_porch: 42,
                vsync_back_porch: 8,
                vsync_pulse_width: 2,
                vsync_front_porch: 166,
            },
            ..Default::default()
        };
        // CPU copy (synchronous) — simpler than async DMA2D which needs a
        // completion semaphore before the DW-GDMA streaming picks up new data.
        dpi_cfg.flags.set_use_dma2d(0);

        // ST7701-specific vendor config tells the driver "use MIPI" and points
        // it at the DSI bus + DPI cfg. Bindings come from bindings.h via
        // the `lcd_st7701` extra-components module.
        //
        // The lcd_st7701 extra-component bindgen re-declares the same ESP-IDF types
        // (esp_lcd_panel_io_t, esp_lcd_dsi_bus_t, etc.) in its own module. Rust sees
        // them as different types even though they're the same C struct, so we cast
        // through *mut c_void at the module boundary.
        use std::ffi::c_void;
        use sys::lcd_st7701::*;
        // Build the init sequence; must stay alive until esp_lcd_panel_init() returns.
        let init_cmds = panel_init_cmds();
        let mut vendor = st7701_vendor_config_t {
            init_cmds: init_cmds.as_ptr(),
            init_cmds_size: 39,
            __bindgen_anon_1: st7701_vendor_config_t__bindgen_ty_1 {
                mipi_config: st7701_vendor_config_t__bindgen_ty_1__bindgen_ty_1 {
                    dsi_bus: dsi_bus as *mut c_void as *mut esp_lcd_dsi_bus_t,
                    dpi_config: &dpi_cfg as *const _ as *const c_void
                        as *const esp_lcd_dpi_panel_config_t,
                },
            },
            flags: st7701_vendor_config_t__bindgen_ty_2::default(),
        };
        vendor.flags.set_use_mipi_interface(1);

        let panel_dev_cfg = sys::esp_lcd_panel_dev_config_t {
            reset_gpio_num: LCD_RESET_GPIO,
            __bindgen_anon_1: sys::esp_lcd_panel_dev_config_t__bindgen_ty_1 {
                rgb_ele_order: sys::lcd_rgb_element_order_t_LCD_RGB_ELEMENT_ORDER_RGB,
            },
            bits_per_pixel: 16,
            flags: Default::default(),
            vendor_config: &mut vendor as *mut _ as *mut c_void,
            data_endian: 0,
        };

        log::info!("[display] creating ST7701 panel");
        // esp_lcd_new_panel_st7701 is from the lcd_st7701 module and expects its own
        // handle types. Allocate a local lcd_st7701 handle, then reinterpret back to
        // the sys type that the rest of the code uses.
        let mut panel_raw: *mut esp_lcd_panel_t = ptr::null_mut();
        check(
            "esp_lcd_new_panel_st7701",
            esp_lcd_new_panel_st7701(
                io as *mut c_void as *mut esp_lcd_panel_io_t,
                &panel_dev_cfg as *const _ as *const c_void as *const esp_lcd_panel_dev_config_t,
                &mut panel_raw,
            ),
        )?;
        let panel = panel_raw as *mut c_void as sys::esp_lcd_panel_handle_t;
        check("esp_lcd_panel_reset", sys::esp_lcd_panel_reset(panel))?;
        check("esp_lcd_panel_init", sys::esp_lcd_panel_init(panel))?;
        check(
            "esp_lcd_panel_disp_on_off",
            sys::esp_lcd_panel_disp_on_off(panel, true),
        )?;
        log::info!("[display] panel is ON");

        Ok(Display {
            panel,
            _io: io,
            _dsi_bus: dsi_bus,
            _ldo: ldo,
        })
    }
}

/// Push a single RGB565 bitmap region to the panel. `data` must be at least
/// `(x_end - x_start) * (y_end - y_start) * 2` bytes long and in PSRAM if
/// `MALLOC_CAP_DMA` is required (esp_lcd handles cache flush internally on P4
/// for DSI panels — unlike the RGB panels where you must call esp_cache_msync).
pub fn draw_bitmap(
    panel: sys::esp_lcd_panel_handle_t,
    x_start: i32,
    y_start: i32,
    x_end: i32,
    y_end: i32,
    data: *const u16,
) -> anyhow::Result<()> {
    unsafe {
        check(
            "esp_lcd_panel_draw_bitmap",
            sys::esp_lcd_panel_draw_bitmap(
                panel,
                x_start,
                y_start,
                x_end,
                y_end,
                data as *const std::ffi::c_void,
            ),
        )
    }
}

fn check(what: &'static str, err: sys::esp_err_t) -> anyhow::Result<()> {
    if err == sys::ESP_OK as i32 {
        Ok(())
    } else {
        Err(anyhow::anyhow!("{what} failed: esp_err_t = {err}"))
    }
}
