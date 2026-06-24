// Keyboard shim. Rust pushes key events via rust_key_push(); the game
// polls them here in Fill_Buffer_From_System().

#include "wwkeyboard.h"
#include <cstdio>

// Called from Rust (src/input.rs) to inject a key event.
// key: WWKey scancode, release: true = key-up
extern "C" void rust_key_push(unsigned short key, bool release);

// Ring buffer shared between Rust push and C++ drain sides.
static constexpr int KEY_BUF_SIZE = 64;
static unsigned short key_buf[KEY_BUF_SIZE];
static bool           rel_buf[KEY_BUF_SIZE];
static volatile int   key_head = 0;
static volatile int   key_tail = 0;

extern "C" void rust_key_push(unsigned short key, bool release)
{
    int next = (key_head + 1) % KEY_BUF_SIZE;
    if (next != key_tail) {
        key_buf[key_head] = key;
        rel_buf[key_head] = release;
        key_head = next;
    }
}

class WWKeyboardClassESP32 : public WWKeyboardClass
{
public:
    virtual ~WWKeyboardClassESP32() {}

    virtual KeyASCIIType To_ASCII(unsigned short num)
    {
        if (num >= 'A' && num <= 'Z') return (KeyASCIIType)(num + 32);
        if (num >= ' ' && num < 128)  return (KeyASCIIType)num;
        return (KeyASCIIType)0;
    }

    virtual void Fill_Buffer_From_System(void)
    {
        while (key_tail != key_head && !Is_Buffer_Full()) {
            Put_Key_Message(key_buf[key_tail], rel_buf[key_tail]);
            key_tail = (key_tail + 1) % KEY_BUF_SIZE;
        }
    }

    // Public wrapper so external platform code can inject mouse button events
    // (Put_Mouse_Message is protected in the base class).
    void Inject_Mouse(unsigned short vk_key, int x, int y, bool release) {
        Put_Mouse_Message(vk_key, x, y, release);
    }
};

static WWKeyboardClassESP32* s_keyboard_esp32 = nullptr;

extern "C" void inject_mouse_message(unsigned short vk_key, int x, int y, bool release)
{
    if (!release) {
        static int s_click_log = 0;
        if (s_click_log < 20) {
            s_click_log++;
            printf("[click] vk=0x%02X x=%d y=%d\n", vk_key, x, y);
        }
    }
    if (s_keyboard_esp32)
        s_keyboard_esp32->Inject_Mouse(vk_key, x, y, release);
}

WWKeyboardClass* CreateWWKeyboardClass(void)
{
    s_keyboard_esp32 = new WWKeyboardClassESP32();
    return s_keyboard_esp32;
}
