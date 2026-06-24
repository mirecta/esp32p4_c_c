// Thin C++ shim — palette conversion via CPU, scale+rotate via PPA hardware.
// See ppa_render.cpp for the render pipeline.

#include "video.h"
#include "gbuffer.h"
#include "palette.h"
#include <cstring>
#include <cstdint>
#include <cstdio>

// Implemented in ppa_render.cpp
extern "C" {
    void ppa_render_init(uint16_t* physfb);
    void ppa_set_palette(const uint8_t* rgb6_256x3);
    void ppa_render_frame(const uint8_t* pixels, int src_w, int src_h,
                          uint16_t* physfb,
                          void (*draw_bitmap)(int x, int y, int w, int h, const uint16_t* buf));
}

// Implemented in src/video.rs
extern "C" {
    uint16_t* rust_video_init(void);    // allocate physfb, init panel, return physfb ptr
    void rust_draw_bitmap(int x, int y, int w, int h, const uint16_t* buf);
}

static uint16_t* g_physfb = nullptr;

// ---------------------------------------------------------------------------
// SurfaceMonitorClass stub

class SurfaceMonitorClassESP32 : public SurfaceMonitorClass
{
public:
    SurfaceMonitorClassESP32() {}
    virtual void Restore_Surfaces() {}
    virtual void Set_Surface_Focus(bool) {}
    virtual void Release() {}
};

static SurfaceMonitorClassESP32 smc;
SurfaceMonitorClass& AllSurfaces = smc;

SurfaceMonitorClass::SurfaceMonitorClass()
{
    SurfacesRestored = false;
}

// ---------------------------------------------------------------------------
// Free functions

bool Set_Video_Mode(int /*w*/, int /*h*/, int /*bpp*/)
{
    return true;
}

bool Is_Video_Fullscreen() { return true; }
void Reset_Video_Mode() {}
unsigned Get_Free_Video_Memory() { return 1000000; }
unsigned Get_Video_Hardware_Capabilities() { return 0; }
void Wait_Vert_Blank() {}
void Wait_Blit() {}
void Set_Video_Cursor_Clip(bool) {}
void Toggle_Video_Fullscreen() {}

void Get_Video_Scale(float& x, float& y) { x = 2.0f; y = 2.0f; }

// Mouse position in game coordinate space.
// Bounds are set by Set_Video_Mouse_Bounds() once the game resolution is known.
static int mouse_x = 320, mouse_y = 200;
static int s_mouse_max_x = 639;
static int s_mouse_max_y = 399;

extern "C" void Set_Video_Mouse_Bounds(int w, int h)
{
    s_mouse_max_x = w - 1;
    s_mouse_max_y = h - 1;
    // Clamp current position to new bounds
    if (mouse_x > s_mouse_max_x) mouse_x = s_mouse_max_x;
    if (mouse_y > s_mouse_max_y) mouse_y = s_mouse_max_y;
    mouse_x = mouse_x * s_mouse_max_x / 639;
    mouse_y = mouse_y * s_mouse_max_y / 399;
}

void Move_Video_Mouse(float xrel, float yrel)
{
    mouse_x += (int)xrel;
    mouse_y += (int)yrel;
    if (mouse_x < 0)              mouse_x = 0;
    if (mouse_x > s_mouse_max_x)  mouse_x = s_mouse_max_x;
    if (mouse_y < 0)              mouse_y = 0;
    if (mouse_y > s_mouse_max_y)  mouse_y = s_mouse_max_y;
}

void Get_Video_Mouse(int& x, int& y)
{
    x = mouse_x;
    y = mouse_y;
}

// Cursor state — saved by Set_Video_Cursor, overlaid each frame in Video_Render_Frame
static const uint8_t* s_cursor_data = nullptr;
static int s_cursor_w = 0, s_cursor_h = 0;
static int s_cursor_hotx = 0, s_cursor_hoty = 0;

void Set_Video_Cursor(void* cursor, int w, int h, int hotx, int hoty)
{
    static bool first = true;
    if (first) {
        printf("[vid] Set_Video_Cursor first call: %p %dx%d hot=%d,%d\n", cursor, w, h, hotx, hoty);
        first = false;
    }
    s_cursor_data = (const uint8_t*)cursor;
    s_cursor_w    = w;
    s_cursor_h    = h;
    s_cursor_hotx = hotx;
    s_cursor_hoty = hoty;
}

void Set_DD_Palette(void* rpalette)
{
    const uint8_t* p = (const uint8_t*)rpalette;

    ppa_set_palette(p);
}

// ---------------------------------------------------------------------------
// VideoSurface — holds the game's 8bpp buffer

class VideoSurfaceESP32 : public VideoSurface
{
public:
    VideoSurfaceESP32(int w, int h, GBC_Enum flags) : w(w), h(h), visible(flags & GBC_VISIBLE)
    {
        data = new uint8_t[w * h]();
        if (visible)
            printf("[video] front surface %dx%d\n", w, h);
    }

    virtual ~VideoSurfaceESP32() { delete[] data; }

    virtual void* GetData() const { return data; }
    virtual int   GetPitch() const { return w; }
    int GetHeight() const { return h; }
    virtual bool  IsAllocated() const { return false; }
    virtual void  AddAttachedSurface(VideoSurface*) {}
    virtual bool  IsReadyToBlit() { return true; }
    virtual bool  LockWait() { return true; }
    virtual bool  Unlock() { return true; }

    virtual void Blt(const Rect& dst, VideoSurface* src, const Rect& s, bool /*mask*/)
    {
        const VideoSurfaceESP32* sv = static_cast<const VideoSurfaceESP32*>(src);
        int rows = s.Height < dst.Height ? s.Height : dst.Height;
        int cols = s.Width  < dst.Width  ? s.Width  : dst.Width;
        for (int r = 0; r < rows; r++) {
            const uint8_t* sp = sv->data + (s.Y + r) * sv->w + s.X;
            uint8_t*       dp =    data  + (dst.Y + r) * w   + dst.X;
            memcpy(dp, sp, cols);
        }
    }

    virtual void FillRect(const Rect& rect, unsigned char color)
    {
        int ye = rect.Y + rect.Height; if (ye > h) ye = h;
        int fw = rect.Width; if (rect.X + fw > w) fw = w - rect.X;
        if (fw <= 0) return;
        for (int y = rect.Y; y < ye; y++)
            memset(data + y * w + rect.X, color, fw);
    }

    bool visible;

private:
    uint8_t* data;
    int w, h;
};

static VideoSurfaceESP32* front_surface = nullptr;

void Video_Render_Frame()
{
    static int frame_count = 0;
    if (++frame_count <= 5 || frame_count % 100 == 0)
        printf("[vid] Video_Render_Frame #%d\n", frame_count);
    if (!front_surface || !g_physfb) return;

    // Overlay the software cursor into the 8bpp surface before PPA conversion.
    // Pixel 0 = transparent. Save/restore the area under the cursor so the game's
    // backing buffer stays intact for its own rendering logic.
    uint8_t* fb = (uint8_t*)front_surface->GetData();
    const int fb_w = front_surface->GetPitch();
    const int fb_h = front_surface->GetHeight();

    // Max cursor size tracked for save buffer (game cursors are ≤32×32)
    static uint8_t s_cursor_save[64 * 64];

    // Snapshot mouse position once — BLE task may update mouse_x/mouse_y during
    // the PPA blocking wait; restore must use the same coords as the save.
    const int snap_mx = mouse_x;
    const int snap_my = mouse_y;

    if (s_cursor_data && s_cursor_w > 0 && s_cursor_h > 0) {
        const int x0 = snap_mx - s_cursor_hotx;
        const int y0 = snap_my - s_cursor_hoty;
        for (int cy = 0; cy < s_cursor_h && cy < 64; cy++) {
            int gy = y0 + cy;
            if (gy < 0 || gy >= fb_h) continue;
            for (int cx = 0; cx < s_cursor_w && cx < 64; cx++) {
                int gx = x0 + cx;
                if (gx < 0 || gx >= fb_w) continue;
                uint8_t pix = s_cursor_data[cy * s_cursor_w + cx];
                s_cursor_save[cy * s_cursor_w + cx] = fb[gy * fb_w + gx];
                if (pix) fb[gy * fb_w + gx] = pix;
            }
        }
    }

    ppa_render_frame(fb, fb_w, fb_h, g_physfb, rust_draw_bitmap);

    // Restore pixels under cursor using the same snapshot position
    if (s_cursor_data && s_cursor_w > 0 && s_cursor_h > 0) {
        const int x0 = snap_mx - s_cursor_hotx;
        const int y0 = snap_my - s_cursor_hoty;
        for (int cy = 0; cy < s_cursor_h && cy < 64; cy++) {
            int gy = y0 + cy;
            if (gy < 0 || gy >= fb_h) continue;
            for (int cx = 0; cx < s_cursor_w && cx < 64; cx++) {
                int gx = x0 + cx;
                if (gx < 0 || gx >= fb_w) continue;
                uint8_t pix = s_cursor_data[cy * s_cursor_w + cx];
                if (pix) fb[gy * fb_w + gx] = s_cursor_save[cy * s_cursor_w + cx];
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Video singleton

Video::Video() {}
Video::~Video() {}

Video& Video::Shared()
{
    static Video v;
    return v;
}

VideoSurface* Video::CreateSurface(int w, int h, GBC_Enum flags)
{
    // Lazy-init PPA on first surface creation (physfb already allocated by Rust init)
    if (!g_physfb) {
        g_physfb = rust_video_init();
        if (g_physfb)
            ppa_render_init(g_physfb);
    }
    auto* s = new VideoSurfaceESP32(w, h, flags);
    if (s->visible)
        front_surface = s;
    return s;
}
