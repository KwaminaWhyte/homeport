#include "ddraw_kit.h"

extern "C" {
#include "../window/clock.h"
}

#include <time.h>

Display display = {NULL, 0, 0, 32, false, NULL};

void display_reset(void)
{
    display.width = GetSystemMetrics(SM_CXSCREEN);
    display.height = GetSystemMetrics(SM_CYSCREEN);
    display.bits = 32;
}

static void show_primary(uint32_t *pixels, int stride)
{
    if (display.primary) image_to_rgb(display.primary->image(), display.primary->format(), display.primary->palette(), pixels, stride);
    else for (LONG y = 0; y < display.height; ++y) memset(pixels + (ptrdiff_t)y * stride, 0, (size_t)display.width * 4);
}

void display_open(void)
{
    kit_display_open(display.hwnd, display.width, display.height, show_primary);
}

/* A windowed program draws on the desktop at its window's place. Here the desktop is the window. */
static void write_through(RECT rect)
{
    uint32_t *pixels;
    int width, height, stride;
    HDC dc = GetDC(display.hwnd);
    if (!dc || !kit_bitmap_pixels((HBITMAP)GetCurrentObject(dc, OBJ_BITMAP), &pixels, &width, &height, &stride)) return;
    RECT all = {0, 0, width, height};
    if (!IntersectRect(&rect, &rect, &all)) return;
    image_to_rgb(part_of(display.primary->image(), rect), display.primary->format(), display.primary->palette(),
                 pixels + (ptrdiff_t)rect.top * stride + rect.left, stride);
    kit_dc_changed(dc);
}

void display_changed(const RECT &rect)
{
    if (display.exclusive) kit_display_changed(false);
    else write_through(rect);
}

static const uint64_t FRAME_NS = 1000000000u / 60;

static uint64_t now_ns(void)
{
    return kit_ticks_ns();
}

void display_wait_frame(void)
{
    uint64_t left = FRAME_NS - now_ns() % FRAME_NS;
    if (kit_clock_skip_to((kit_ticks_ns() + left) / 1000000u)) return;
    struct timespec wait = {0, (long)left};
    nanosleep(&wait, NULL);
}

DWORD display_scan_line(void)
{
    /* The retrace takes about a twentieth of each frame. */
    return (DWORD)(now_ns() % FRAME_NS * (uint64_t)(display.height + display.height / 20) / FRAME_NS);
}
