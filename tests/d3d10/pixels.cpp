/* Direct3D 10 and 10.1 from a program built from source: devices, a window's pictures, and what a staging texture reads back. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern "C" {
#include "kit_d3d10_host.h"
}

static int failures;
static void check(const char *what, bool ok)
{
    fprintf(stderr, "%s %s\n", ok ? "ok     " : "FAILED ", what);
    failures += !ok;
}

template <int Slot, class R = int32_t, class... A> static R call(void *object, A... arguments)
{
    return reinterpret_cast<R (STDMETHODCALLTYPE *)(void *, A...)>((*reinterpret_cast<void ***>(object))[Slot])(object, arguments...);
}
static uint32_t release(void *object) { return call<2, uint32_t>(object); }

struct TextureDesc { uint32_t width, height, mips, array, format, samples, quality, usage, bind, cpu, misc; };
struct Mapped { uint8_t *data; uint32_t row; };
enum : uint32_t { BGRA8 = 87, STAGING = 3, CPU_READ = 0x20000, READ = 1, LEVEL_10_0 = 0xa000, LEVEL_10_1 = 0xa100 };
static const GUID IID_Texture2D = {0x9b7e4c04, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};

/* One pixel of a texture, by way of a staging one. */
static uint32_t pixel(void *device, void *texture, uint32_t x, uint32_t y)
{
    TextureDesc desc = {};
    call<12, void>(texture, &desc);
    desc.usage = STAGING, desc.bind = 0, desc.cpu = CPU_READ, desc.misc = 0;
    void *reading = nullptr;
    if (call<73>(device, &desc, static_cast<void *>(nullptr), &reading) < 0) return 0;
    call<33, void>(device, reading, texture);
    Mapped mapped = {};
    uint32_t value = 0;
    if (call<10>(reading, 0u, uint32_t{READ}, 0u, &mapped) == 0) memcpy(&value, mapped.data + y * mapped.row + 4 * x, 4);
    call<11, void>(reading, 0u);
    release(reading);
    return value;
}

extern "C" int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    WNDCLASSA type = {};
    type.lpfnWndProc = DefWindowProcA, type.hInstance = instance, type.lpszClassName = "d3d10-pixels";
    RegisterClassA(&type);
    HWND window = CreateWindowExA(0, "d3d10-pixels", "Direct3D 10", WS_OVERLAPPEDWINDOW, 60, 60, 320, 240, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    ShowWindow(window, show);

    void *device = nullptr, *chain = nullptr, *back = nullptr, *view = nullptr;
    check("a 10.1 device alone", kit_d3d10_create_device(nullptr, 0, nullptr, 0, LEVEL_10_1, nullptr, nullptr, &device) == 0 && device &&
        call<100, uint32_t>(device) == LEVEL_10_1);
    if (device) check("let go", release(device) == 0);
    check("no software driver", kit_d3d10_create_device(nullptr, 3, nullptr, 0, LEVEL_10_0, nullptr, nullptr, &device) < 0 && !device);

    kit_d3d11_swap_chain_desc desc = {};
    desc.width = 64, desc.height = 48, desc.refresh_num = 60, desc.refresh_den = 1, desc.format = BGRA8, desc.sample_count = 1;
    desc.buffer_usage = 0x20 /* a render target */, desc.buffer_count = 1, desc.output_window = window, desc.windowed = 1;
    check("a device with a swap chain", kit_d3d10_create_device(nullptr, 0, nullptr, 0, LEVEL_10_0, &desc, &chain, &device) == 0 && device && chain);
    if (!device || !chain) return 1;
    check("the back buffer", call<9>(chain, 0u, &IID_Texture2D, &back) == 0 && call<76>(device, back, static_cast<void *>(nullptr), &view) == 0);
    if (!back || !view) return 1;
    const float colour[4] = {0.2f, 0.4f, 0.6f, 1};
    call<35, void>(device, view, colour);
    check("cleared", pixel(device, back, 40, 30) == 0xff336699);
    const uint32_t box[6] = {8, 8, 0, 10, 10, 1}, dots[4] = {0xff010203, 0xff040506, 0xff070809, 0xff0a0b0c};
    call<34, void>(device, back, 0u, box, dots, 8u, 0u);
    check("four pixels put in", pixel(device, back, 8, 8) == dots[0] && pixel(device, back, 9, 9) == dots[3] && pixel(device, back, 10, 10) == 0xff336699);
    check("shown", call<8>(chain, 0u, 0u) == 0);

    void *shader = &shader;
    const int32_t answer = call<80>(device, dots, uint64_t{sizeof dots}, &shader);
    check("no geometry shader of nonsense, nor any on a Mac", answer < 0 && !shader);
    release(view), release(back), release(chain);
    call<69, void>(device), call<70, void>(device);
    check("everything is let go", release(device) == 0);
    return failures != 0;
}
