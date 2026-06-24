// Wraps the game's main() (renamed to __cnc_main__ via -Dmain=__cnc_main__)
// so Rust can call it with extern "C" linkage.
// ble_mouse_init() is intentionally NOT called here — it must run from the
// main task (internal-RAM stack) before this game task (PSRAM stack) starts,
// because nvs_flash_init() inside ble_mouse_init() disables the flash cache
// and would crash if the current stack is in PSRAM.

#include <unistd.h>
extern "C++" int __cnc_main__(int argc, char** argv);

extern "C" int vanillatd_main(int argc, char** argv)
{
    // RawFileClass opens files relative to the working directory.
    // SD card is mounted at /sdcard, so set that as cwd.
    chdir("/sdcard");
    return __cnc_main__(argc, argv);
}
