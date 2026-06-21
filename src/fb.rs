//! PSRAM-backed RGB565 framebuffer for the 480×800 ST7701S panel.
//!
//! Physical panel: 480 wide × 800 tall (portrait).
//! Logical use: landscape 800×480 via 90° CCW software rotation.

use std::slice;
use esp_idf_sys as sys;
use crate::display;

pub struct Framebuffer {
    ptr:    *mut u16,
    pub width:  u32,   // logical landscape width  = 800
    pub height: u32,   // logical landscape height = 480
}

unsafe impl Send for Framebuffer {}

impl Framebuffer {
    pub fn new() -> anyhow::Result<Self> {
        let bytes = (display::LCD_H_RES * display::LCD_V_RES) as usize * 2;
        unsafe {
            let caps = sys::MALLOC_CAP_SPIRAM | sys::MALLOC_CAP_DMA;
            let ptr = sys::heap_caps_malloc(bytes, caps) as *mut u16;
            if ptr.is_null() {
                return Err(anyhow::anyhow!("heap_caps_malloc({bytes} bytes) failed"));
            }
            log::info!("[fb] {} KiB at {:p}", bytes / 1024, ptr);
            Ok(Self { ptr, width: display::LCD_V_RES, height: display::LCD_H_RES })
        }
    }

    pub fn as_slice_mut(&mut self) -> &mut [u16] {
        unsafe {
            slice::from_raw_parts_mut(
                self.ptr,
                (display::LCD_H_RES * display::LCD_V_RES) as usize,
            )
        }
    }

    pub fn fill(&mut self, color: u16) {
        for px in self.as_slice_mut() { *px = color; }
    }

    /// Write one pixel at LANDSCAPE coordinates (lx, ly).
    /// 90° CCW rotation: landscape → portrait storage.
    #[inline(always)]
    pub fn set_pixel(&mut self, lx: i32, ly: i32, color: u16) {
        if lx < 0 || ly < 0
            || lx >= self.width as i32
            || ly >= self.height as i32
        {
            return;
        }
        // landscape (lx, ly) → portrait (px=ly, py=799-lx)
        let idx = (display::LCD_V_RES - 1 - lx as u32) * display::LCD_H_RES + ly as u32;
        unsafe { *self.ptr.add(idx as usize) = color; }
    }

    pub fn flush(&self, panel: sys::esp_lcd_panel_handle_t) -> anyhow::Result<()> {
        display::draw_bitmap(
            panel,
            0, 0,
            display::LCD_H_RES as i32,
            display::LCD_V_RES as i32,
            self.ptr,
        )
    }
}

// RGB565 helpers matching angry-game-p4 convention (byte-swapped for ST7701).
pub const fn rgb565(r: u8, g: u8, b: u8) -> u16 {
    let r = (r as u16 >> 3) & 0x1F;
    let g = (g as u16 >> 2) & 0x3F;
    let b = (b as u16 >> 3) & 0x1F;
    ((r << 11) | (g << 5) | b).swap_bytes()
}

pub const BLACK:  u16 = rgb565(0,   0,   0);
pub const WHITE:  u16 = rgb565(255, 255, 255);
pub const RED:    u16 = rgb565(255, 0,   0);
pub const GREEN:  u16 = rgb565(0,   255, 0);
pub const BLUE:   u16 = rgb565(0,   0,   255);
pub const YELLOW: u16 = rgb565(255, 255, 0);
pub const CYAN:   u16 = rgb565(0,   255, 255);
