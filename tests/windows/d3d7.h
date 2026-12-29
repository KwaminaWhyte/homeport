// What the tests of Direct3D 7 share.
#pragma once
#include "old_direct3d.h"

static const Guid DRAW7 = {0x15e65ec0, 0x3b9c, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}}, D3D7 = {0xf5049e77, 0x4861, 0x11d2, {0xa4, 0x07, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0xa8}};
static const Guid TNL = {0xf5049e78, 0x4861, 0x11d2, {0xa4, 0x07, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0xa8}};

struct Viewport { u32 x, y, width, height; float near_z, far_z; };
struct Material { float diffuse[4], ambient[4], specular[4], emissive[4], power; };
struct Light { u32 type; float diffuse[4], specular[4], ambient[4], position[3], direction[3], range, falloff, a0, a1, a2, theta, phi; };
struct DeviceDesc { u32 caps, line[14], triangle[14], render_depths, z_depths, min_width, min_height, max_width, max_height, more[14]; Guid device; u32 last[6]; };
struct BufferDesc { u32 size, caps, fvf, count; };
struct Stride { const void *data; u32 stride; };
struct Strided { Stride position, normal, diffuse, specular, texture[8]; };
static_assert(sizeof(Light) == 104 && sizeof(DeviceDesc) == 236 && sizeof(Strided) == 96, "as on Windows");

API long __stdcall DirectDrawCreateEx(const Guid *, void **, const Guid *, void *);

static void *draw, *d3d, *device, *target, *depth;

static u32 pixel(int x, int y) { return pixel_of(target, x, y); }
static void state(u32 which, u32 value) { call<20>(device, which, value); }
static void stage(u32 number, u32 which, u32 value) { call<37>(device, number, which, value); }
static void clear(u32 colour) { call<10>(device, 0u, (const void *)nullptr, 3u, colour, 1.0f, 0u); }
static void quad(float left, float top, float right, float bottom, u32 colour, float z = .5f)
{
    Screen four[4];
    corners(four, left, top, right, bottom, colour, z);
    call<25>(device, (u32)STRIP, (u32)FVF_TLVERTEX, four, 4u, 0u);
}

static long __stdcall hear_device(const char *description, const char *name, const DeviceDesc *desc, void *context)
{
    Heard *h = (Heard *)context;
    h->names = (!h->calls || h->names) && description && description[0] && name && name[0];
    if (desc->device.a == HAL.a || desc->device.a == TNL.a) h->hardware = desc->max_width >= 1024 && desc->triangle[0] == 56;
    return ++h->calls, 1;
}
static long __stdcall hear_format(const Format *format, void *context)
{
    Heard *h = (Heard *)context;
    h->whole = (!h->calls || h->whole) && format->size == 32;
    h->formats = h->formats || (format->flags & 0x40 && format->bits == 16 && format->green == 0x7e0) || (format->flags & 0x400 && format->bits == 16);
    return ++h->calls, 1;
}

static void begin()
{
    make_window("d3d7");
    say("DirectDrawCreateEx", DirectDrawCreateEx(nullptr, &draw, &DRAW7, nullptr) == 0 && draw);
    if (!draw) ExitProcess(failures);
    say("SetCooperativeLevel", call<20>(draw, window, 8u) == 0);
    say("IDirect3D7", query(draw, D3D7, &d3d));
    if (!d3d) ExitProcess(failures);
    Heard devices = {}, depths = {}, formats = {};
    say("EnumDevices", call<3>(d3d, (void *)hear_device, &devices) == 0 && devices.calls >= 2 && devices.names && devices.hardware);
    say("EnumZBufferFormats", call<6>(d3d, &HAL, (void *)hear_format, &depths) == 0 && depths.formats && depths.whole);
    target = make_surface(draw, 64, 64, OFFSCREEN | TARGET | VIDEO_MEMORY, &XRGB8888);
    depth = make_surface(draw, 64, 64, Z_BUFFER | VIDEO_MEMORY, &DEPTH16);
    say("a target and its depth", target && depth && call<3>(target, depth) == 0);
    say("CreateDevice", call<4>(d3d, &HAL, target, &device) == 0 && device);
    if (!device) ExitProcess(failures);
    say("EnumTextureFormats", call<4>(device, (void *)hear_format, &formats) == 0 && formats.calls > 5 && formats.formats && formats.whole);
    DeviceDesc caps = {};
    say("GetCaps", call<3>(device, &caps) == 0 && caps.device.a == HAL.a && caps.max_height >= 1024);
    void *owner = nullptr, *its = nullptr;
    say("the device knows its maker", call<7>(device, &owner) == 0 && owner == d3d);
    say("and its target", call<9>(device, &its) == 0 && its == target);
    release(owner), release(its);
    Viewport all = {0, 0, 64, 64, 0, 1}, read = {};
    say("viewports", call<13>(device, &all) == 0 && call<15>(device, &read) == 0 && read.width == 64 && read.far_z == 1);
    state(LIGHTING, 0), state(CULL, 1), state(Z_ENABLE, 0);
    for (u32 which = 1; which <= 3; ++which) call<11>(device, which, &SAME);
}
