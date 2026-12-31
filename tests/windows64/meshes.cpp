// D3DX 9's meshes from a 64-bit program. What they do is checked in the headers, which the 32-bit program shares.
#include "objects.h"
struct Present { u32 width, height, format, count, samples, quality, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
API void *Direct3DCreate9(u32);
#define CONSTANTS_API(type) __declspec(dllimport) type
#include "../windows/shader_constants.h"
#include "../windows/drawing_objects.h"
#include "../windows/shader_texts.h"
#include "../windows/meshes.h"
#include "../windows/x_meshes.h"
#include "../windows/moves.h"
#include "../windows/text_meshes.h"

extern "C" void start()
{
    HANDLE window = make_window(64, 64);
    void *d3d = Direct3DCreate9(32), *device = nullptr;
    Present present = {64, 64, 22, 1, 0, 0, 1, window, 1, 0, 0, 0, 0, 0x80000000u};
    say("a device", d3d && call<16>(d3d, 0u, 1u, window, 0x40u, &present, &device) == 0 && device);
    if (!device) ExitProcess(1);
    meshes::check(device), x_meshes::check(device), moves::check(device), text_meshes::check(device);
    release(device);
    say("everything is let go", release(d3d) == 0);
    ExitProcess(failures);
}
