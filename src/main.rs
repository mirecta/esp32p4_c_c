use esp_idf_hal::peripherals::Peripherals;
use esp_idf_sys as _;

mod display;
mod fb;

use fb::*;

fn draw_vertical_bars(fb: &mut Framebuffer) {
    let bars = [RED, GREEN, BLUE, YELLOW, WHITE, BLACK];
    let band = fb.width as i32 / bars.len() as i32;
    for y in 0..fb.height as i32 {
        for x in 0..fb.width as i32 {
            fb.set_pixel(x, y, bars[(x / band) as usize % bars.len()]);
        }
    }
}

fn draw_border(fb: &mut Framebuffer) {
    let w = fb.width as i32;
    let h = fb.height as i32;
    // 1-px white border
    for x in 0..w { fb.set_pixel(x, 0, WHITE); fb.set_pixel(x, h-1, WHITE); }
    for y in 0..h { fb.set_pixel(0, y, WHITE); fb.set_pixel(w-1, y, WHITE); }
    // 10×10 corner markers: TL=red, TR=green, BL=blue, BR=yellow
    for d in 1..11 {
        for e in 1..11 {
            fb.set_pixel(e, d,     RED);
            fb.set_pixel(w-1-e, d,     GREEN);
            fb.set_pixel(e, h-1-d, BLUE);
            fb.set_pixel(w-1-e, h-1-d, YELLOW);
        }
    }
}

fn main() {
    esp_idf_svc::sys::link_patches();
    esp_idf_svc::log::EspLogger::initialize_default();

    let _peripherals = Peripherals::take().unwrap();

    log::info!("CNC ESP32-P4 starting");

    let display = display::init().expect("display init failed");

    let mut fb = Framebuffer::new().expect("fb alloc failed");
    log::info!("fb: {}×{} landscape", fb.width, fb.height);

    // Test 1: vertical bars + diagnostic border (5 s)
    draw_vertical_bars(&mut fb);
    draw_border(&mut fb);
    fb.flush(display.panel).unwrap();
    log::info!("diagnostic pattern — 5s");
    std::thread::sleep(std::time::Duration::from_secs(5));

    // Test 2: solid color cycle
    for &color in &[RED, GREEN, BLUE, YELLOW, WHITE, BLACK] {
        fb.fill(color);
        fb.flush(display.panel).unwrap();
        std::thread::sleep(std::time::Duration::from_millis(800));
    }

    // Idle: show diagnostic pattern
    draw_vertical_bars(&mut fb);
    draw_border(&mut fb);
    fb.flush(display.panel).unwrap();
    log::info!("idle");

    loop { std::thread::sleep(std::time::Duration::from_secs(1)); }
}
