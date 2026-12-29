// What the tests of Direct3D 3 share: a device that is asked of a surface, and squares drawn by execute buffers.
#pragma once
#include "old_direct3d.h"

struct BufferDesc { u32 size, flags, caps, bytes; void *data; };
struct ExecuteData { u32 size, vertices, vertex_count, instructions, instruction_bytes, out, status_flags, status; Rect extent; };
struct Instruction { u8 code, size; u16 count; };
struct Process { u32 flags; u16 from, to; u32 count, reserved; };
struct Triangle { u16 a, b, c, flags; };
struct State { u32 which, value; };
struct LightData { u32 size; const void *in; u32 in_size; void *out; u32 out_size; };
static_assert(sizeof(BufferDesc) == 20 && sizeof(ExecuteData) == 48 && sizeof(Process) == 16 && sizeof(LightData) == 20, "as on Windows");
enum : u8 { DRAW = 3, TRANSFORM_STATE = 6, LIGHT_STATE = 7, RENDER_STATE = 8, PROCESS = 9, EXIT = 11 };
enum : u32 { LIT_AND_MOVED = 0, MOVED = 1, COPIED = 2 };

static void *draw, *d3d, *target, *depth, *device, *viewport, *buffer;

static u32 pixel(int x, int y) { return pixel_of<Desc1>(target, x, y); }

// Fills the buffer with vertices and the instructions to draw them as a square, and has it done.
struct Extra { u8 code; u32 which, value; };
template <int N> static bool run(const void *vertices, u32 how, const Extra (&extras)[N])
{
    BufferDesc locked = {20};
    if (call<4>(buffer, &locked) || !locked.data) return false;
    u8 *start = (u8 *)locked.data, *at = start + 4 * 32;
    memcpy(start, vertices, 4 * 32);
    for (const Extra &extra : extras) {
        if (!extra.code) continue;
        *(Instruction *)at = {extra.code, 8, 1}, at += 4;
        *(State *)at = {extra.which, extra.value}, at += 8;
    }
    *(Instruction *)at = {PROCESS, 16, 1}, at += 4;
    *(Process *)at = {how, 0, 0, 4, 0}, at += 16;
    *(Instruction *)at = {DRAW, 8, 2}, at += 4;
    ((Triangle *)at)[0] = {0, 1, 2, 0x700}, ((Triangle *)at)[1] = {2, 1, 3, 0x700}, at += 16;
    *(Instruction *)at = {EXIT, 0, 0}, at += 4;
    u32 bytes = (u32)(at - start) - 4 * 32;
    if (call<5>(buffer)) return false;
    ExecuteData data = {48, 0, 4, 4 * 32, bytes, 0}, read = {48};
    return call<6>(buffer, &data) == 0 && call<7>(buffer, &read) == 0 && read.instruction_bytes == bytes && call<8>(device, buffer, viewport, 1u) == 0;
}
static bool clear(int width = 64, int height = 64) { const Rect all = {0, 0, width, height}; return call<12>(viewport, 1u, &all, 3u) == 0; }

static void begin()
{
    make_window("d3d3");
    say("DirectDrawCreate", DirectDrawCreate(nullptr, &draw, nullptr) == 0 && draw);
    call<20>(draw, window, 8u);
    say("IDirect3D", query(draw, D3D3, &d3d));
    if (!d3d) ExitProcess(failures);
    Heard devices = {}, formats = {};
    say("EnumDevices", call<4>(d3d, (void *)hear_old_device, &devices) == 0 && devices.calls >= 2 && devices.names && devices.hardware && devices.whole);
    say("FindDevice", find_hardware(d3d, 8));
    target = make_surface<Desc1>(draw, 64, 64, OFFSCREEN | TARGET | VIDEO_MEMORY, &XRGB8888);
    depth = make_surface<Desc1>(draw, 64, 64, Z_BUFFER | VIDEO_MEMORY, &DEPTH16);
    say("a target and its depth", target && depth && call<3>(target, depth) == 0);
    say("the surface gives a device", query(target, HAL, &device));
    if (!device) ExitProcess(failures);
    OldDeviceDesc hardware = {172}, software = {172};
    hardware.min_width = 77;
    say("GetCaps", call<4>(device, &hardware, &software) == 0 && hardware.size == 172 && hardware.triangle[0] == 56 && hardware.min_width == 77);
    say("EnumTextureFormats", call<14>(device, (void *)hear_texture_desc, &formats) == 0 && formats.calls > 3 && formats.whole && formats.formats);
    void *owner = nullptr, *next = nullptr;
    say("the device knows its maker", call<21>(device, &owner) == 0 && owner == d3d);
    release(owner);
    say("a viewport", call<7>(d3d, &viewport, (void *)nullptr) == 0 && viewport && call<9>(device, viewport) == 0);
    say("NextViewport", call<11>(device, (void *)nullptr, &next, 2u) == 0 && next == viewport);
    release(next);
    OldViewport all = {44, 0, 0, 64, 64, 32, 32, 1, 1, 0, 1}, read = {44};
    say("its place", call<5>(viewport, &all) == 0 && call<4>(viewport, &read) == 0 && read.width == 64 && read.a == 32);
    BufferDesc desc = {20, 1, 0, 1024, nullptr};
    say("an execute buffer", call<6>(device, &desc, &buffer, (void *)nullptr) == 0 && buffer);
    if (!buffer) ExitProcess(failures);
}
