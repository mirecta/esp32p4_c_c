// Rust video backend for Vanilla Conquer on ESP32-P4.
//
// The actual render pipeline (palette expansion + PPA SRM scale/rotate) lives
// in components/vanillatd/ppa_render.cpp. This file owns:
//   - physfb allocation (PSRAM, DMA-capable)
//   - PANEL handle storage
//   - rust_video_init() — called by C++ on first surface creation
//   - rust_draw_bitmap() — called by C++ after each PPA operation to flush LCD

use esp_idf_sys as sys;
use crate::display;

// Physical portrait panel dimensions (pixel counts)
const PHY_W: u32 = display::LCD_H_RES;  // 480
const PHY_H: u32 = display::LCD_V_RES;  // 800

static mut PANEL:  sys::esp_lcd_panel_handle_t = core::ptr::null_mut();
static mut PHYSFB: *mut u16 = core::ptr::null_mut();

/// Called from main.rs after display init to register the panel handle.
pub fn init(panel: sys::esp_lcd_panel_handle_t) -> anyhow::Result<()> {
    unsafe { PANEL = panel; }
    let fb_bytes = (PHY_W * PHY_H) as usize * 2;
    log::info!("[video] panel set, physfb will be {}KB (DMA PSRAM)", fb_bytes / 1024);
    Ok(())
}

/// Allocate the physical framebuffer in DMA-capable PSRAM and return its pointer.
/// Called from C++ (video_esp32.cpp) on first VideoSurface creation.
#[no_mangle]
pub unsafe extern "C" fn rust_video_init() -> *mut u16 {
    if !PHYSFB.is_null() {
        return PHYSFB;
    }
    let bytes = (PHY_W * PHY_H) as usize * 2;
    let caps = sys::MALLOC_CAP_SPIRAM | sys::MALLOC_CAP_DMA;
    let ptr = sys::heap_caps_malloc(bytes, caps) as *mut u16;
    if ptr.is_null() {
        log::error!("[video] physfb alloc failed ({} bytes)", bytes);
        return core::ptr::null_mut();
    }
    core::ptr::write_bytes(ptr, 0u8, PHY_W as usize * PHY_H as usize);
    PHYSFB = ptr;
    log::info!("[video] physfb allocated {}KB at {:p}", bytes / 1024, ptr);
    ptr
}

/// Flush the physical framebuffer to the LCD panel.
/// Called from C++ (ppa_render.cpp) after each PPA SRM operation.
#[no_mangle]
pub unsafe extern "C" fn rust_draw_bitmap(x: i32, y: i32, w: i32, h: i32, buf: *const u16) {
    display::draw_bitmap(PANEL, x, y, w, h, buf as *mut u16).ok();
}
