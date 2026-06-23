use esp_idf_sys as _;

mod display;
mod fb;
mod video;

extern "C" {
    fn vanillatd_main(argc: i32, argv: *const *const u8) -> i32;
    fn sdcard_mount() -> i32;
    fn ble_mouse_init();
}

fn game_main() {
    let disp = display::init().expect("display init");
    video::init(disp.panel).expect("video init");

    log::info!("calling vanillatd_main");
    let arg0 = b"/sdcard/vanillatd\0";
    let argv: [*const u8; 2] = [arg0.as_ptr(), core::ptr::null()];
    unsafe { vanillatd_main(1, argv.as_ptr()) };
    log::info!("vanillatd_main returned");
}

fn main() {
    esp_idf_svc::sys::link_patches();
    esp_idf_svc::log::EspLogger::initialize_default();

    // Mount SD card (SPI mode) before BLE init so the filesystem is ready when the
    // game starts. SPI avoids SDMMC entirely — esp-hosted uses SDMMC slot 1 and
    // hardware slot-switching breaks its SDIO interrupt handling.
    let sd_result = unsafe { sdcard_mount() };
    if sd_result != 0 {
        log::error!("SD card mount failed");
    }

    // BLE init must run here (main task, internal-RAM stack) before the game task
    // starts. nvs_flash_init() inside ble_mouse_init() disables the flash cache;
    // if the calling task's stack is in PSRAM that would crash.
    unsafe { ble_mouse_init() };

    // Spawn the game in a PSRAM-backed task. pvPortMalloc uses internal RAM, so
    // a 64KB internal-RAM game stack would exhaust the heap when BLE is enabled.
    const GAME_STACK_WORDS: u32 = 65536 / 4; // 64KB in 32-bit words
    extern "C" fn game_task(_arg: *mut core::ffi::c_void) {
        game_main();
        unsafe { esp_idf_sys::vTaskDelete(core::ptr::null_mut()) };
    }
    unsafe {
        esp_idf_sys::xTaskCreatePinnedToCoreWithCaps(
            Some(game_task),
            b"game\0".as_ptr() as *const core::ffi::c_char,
            GAME_STACK_WORDS,
            core::ptr::null_mut(),
            5,
            core::ptr::null_mut(),
            0, // core 0
            esp_idf_sys::MALLOC_CAP_SPIRAM | esp_idf_sys::MALLOC_CAP_8BIT,
        );
    }

    loop { std::thread::sleep(std::time::Duration::from_secs(1)); }
}
