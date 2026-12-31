// D3DX 9's textures from a 64-bit program. What they do is checked in the header, which the 32-bit program shares.
#include "objects.h"
struct Present { u32 width, height, format, count, samples, quality, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
API void *Direct3DCreate9(u32);
#define OWN_CALL
API int DeleteFileA(const char *);
#include "../windows/textures.h"

extern "C" void start()
{
    HANDLE window = make_window(64, 64);
    void *d3d = Direct3DCreate9(32), *device = nullptr;
    Present present = {64, 64, 22, 1, 0, 0, 1, window, 1, 0, 0, 0, 0, 0x80000000u};
    say("a device", d3d && call<16>(d3d, 0u, 1u, window, 0x40u, &present, &device) == 0 && device);
    if (!device) ExitProcess(1);
    textures::check(device);
    release(device);
    say("everything is let go", release(d3d) == 0);
    ExitProcess(failures);
}
