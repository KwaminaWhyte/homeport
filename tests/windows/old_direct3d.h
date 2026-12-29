// What the tests of Direct3D 3 to 7 share: DirectDraw's structures as a 32-bit program has them, and a target to draw on.
// Methods are called by their place in the interface's table, so the tests also check the order of the tables.
#pragma once
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
struct Rect { int left, top, right, bottom; };
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
struct Format { u32 size, flags, code, bits, red, green, blue, alpha; };
struct Desc1 { u32 size, flags, height, width; int pitch; u32 back_buffers, mipmaps, alpha_bits, reserved; u8 *pixels; u32 keys[8]; Format format; u32 caps; };
struct Desc : Desc1 { u32 caps2, caps3, caps4, stage; };
struct Effects { u32 size, effect, rop, more[17], color, keys[4]; };
static_assert(sizeof(Desc1) == 108 && sizeof(Desc) == 124 && sizeof(Effects) == 100, "as on Windows");

API long __stdcall DirectDrawCreate(const Guid *, void **, void *);
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int __stdcall GetClientRect(HANDLE, Rect *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);

template <int Slot, class R = long, class... A> static R call(void *object, A... arguments) { return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...); }
static u32 release(void *object) { return object ? call<2, u32>(object) : 0; }
static bool query(void *object, const Guid &iid, void **out) { return call<0>(object, &iid, out) == 0 && *out; }

enum : u32 { HAS_CAPS = 1, HAS_HEIGHT = 2, HAS_WIDTH = 4, HAS_PITCH = 8, HAS_BACK_BUFFERS = 0x20, HAS_Z_BITS = 0x40, HAS_FORMAT = 0x1000, HAS_SOURCE_KEY = 0x10000, HAS_MIPMAPS = 0x20000 };
enum : u32 { BACK_BUFFER = 4, COMPLEX = 8, FLIP = 0x10, OFFSCREEN = 0x40, PRIMARY = 0x200, SYSTEM_MEMORY = 0x800, TEXTURE = 0x1000, TARGET = 0x2000, VIDEO_MEMORY = 0x4000, Z_BUFFER = 0x20000, MIPMAP = 0x400000 };
enum : u32 { RED = 0xffff0000, GREEN = 0xff00ff00, BLUE = 0xff0000ff, WHITE = 0xffffffff, BLACK = 0xff000000, YELLOW = 0xffffff00 };
enum : u32 { TRIANGLES = 4, STRIP = 5, FAN = 6, FVF_VERTEX = 0x112, FVF_LVERTEX = 0x1e2, FVF_TLVERTEX = 0x1c4 };
enum : u32 { Z_ENABLE = 7, Z_WRITE = 14, ALPHA_TEST = 15, SOURCE_BLEND = 19, DEST_BLEND = 20, MAP_BLEND = 21, CULL = 22, Z_FUNCTION = 23, ALPHA_REF = 24, ALPHA_FUNCTION = 25,
             BLEND = 27, COLOR_KEY = 41, LIGHTING = 137, AMBIENT = 139 };

static const Format RGB565 = {32, 0x40, 0, 16, 0xf800, 0x7e0, 0x1f, 0}, RGB555 = {32, 0x40, 0, 16, 0x7c00, 0x3e0, 0x1f, 0}, ARGB1555 = {32, 0x41, 0, 16, 0x7c00, 0x3e0, 0x1f, 0x8000},
                    ARGB4444 = {32, 0x41, 0, 16, 0xf00, 0xf0, 0xf, 0xf000}, ARGB8888 = {32, 0x41, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000}, XRGB8888 = {32, 0x40, 0, 32, 0xff0000, 0xff00, 0xff, 0},
                    PALETTE8 = {32, 0x60, 0, 8, 0, 0, 0, 0}, DEPTH16 = {32, 0x400, 0, 16, 0, 0xffff, 0, 0};

struct Vertex { float x, y, z, nx, ny, nz, u, v; };          // D3DVERTEX
struct Lit { float x, y, z; u32 reserved, colour, shine; float u, v; }; // D3DLVERTEX
struct Screen { float x, y, z, w; u32 colour, shine; float u, v; };     // D3DTLVERTEX
struct Matrix { float m[16]; };
static const Matrix SAME = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};

static HANDLE window;
static void make_window(const char *name)
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, name};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, name, name, 0x90000000u, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
}

static bool near_to(u32 found, u32 wanted, int steps = 2)
{
    for (int shift = 0; shift < 24; shift += 8) {
        int apart = (int)(found >> shift & 255) - (int)(wanted >> shift & 255);
        if (apart > steps || apart < -steps) return say_number("        found  ", found), say_number("        wanted ", wanted), false;
    }
    return true;
}
// One pixel of a surface with 32 bits for each. Lock is in the same place in every version; D is the size of the description it takes.
template <class D = Desc> static u32 pixel_of(void *surface, int x, int y)
{
    D locked = {};
    locked.size = sizeof locked;
    if (call<25>(surface, (const Rect *)nullptr, &locked, 1u, (HANDLE)nullptr) || !locked.pixels) return 0xdead0000;
    u32 value = *(u32 *)(locked.pixels + y * locked.pitch + x * 4);
    call<32>(surface, (void *)nullptr);
    return value & 0xffffff;
}
template <class D = Desc> static bool fill_pixels(void *surface, const void *rows, u32 row, u32 height)
{
    D locked = {};
    locked.size = sizeof locked;
    if (call<25>(surface, (const Rect *)nullptr, &locked, 1u, (HANDLE)nullptr) || !locked.pixels) return false;
    for (u32 y = 0; y < height; ++y) memcpy(locked.pixels + (int)y * locked.pitch, (const u8 *)rows + y * row, row);
    return call<32>(surface, (void *)nullptr) == 0;
}
template <class D = Desc> static void *make_surface(void *draw, u32 width, u32 height, u32 caps, const Format *format = nullptr, u32 mipmaps = 0, long *result = nullptr)
{
    D desc = {};
    desc.size = sizeof desc, desc.flags = HAS_CAPS | HAS_HEIGHT | HAS_WIDTH, desc.height = height, desc.width = width, desc.caps = caps;
    if (format && caps & Z_BUFFER && sizeof desc == 108) desc.flags |= HAS_Z_BITS, desc.mipmaps = format->bits;
    else if (format) desc.flags |= HAS_FORMAT, desc.format = *format;
    if (mipmaps) desc.flags |= HAS_MIPMAPS, desc.mipmaps = mipmaps, desc.caps |= MIPMAP | COMPLEX;
    void *made = nullptr;
    long answer = call<6>(draw, &desc, &made, (void *)nullptr);
    if (result) *result = answer;
    return made;
}
static void corners(Screen *to, float left, float top, float right, float bottom, u32 colour, float z = .5f)
{
    const Screen four[] = {{left - .5f, top - .5f, z, 1, colour, 0, 0, 0}, {right - .5f, top - .5f, z, 1, colour, 0, 1, 0},
                           {left - .5f, bottom - .5f, z, 1, colour, 0, 0, 1}, {right - .5f, bottom - .5f, z, 1, colour, 0, 1, 1}};
    memcpy(to, four, sizeof four);
}

// The rest is for versions 3, 5 and 6, which have viewports, lights and materials as objects.
static const Guid DRAW4 = {0x9c59509a, 0x39bd, 0x11d1, {0x8c, 0x4a, 0x00, 0xc0, 0x4f, 0xd9, 0x30, 0xc5}}, D3D3 = {0x3bba0080, 0x2421, 0x11cf, {0xa3, 0x1a, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}};
static const Guid D3D5 = {0x6aae1ec1, 0x662a, 0x11d0, {0x88, 0x9d, 0x00, 0xaa, 0x00, 0xbb, 0xb7, 0x6a}}, D3D6 = {0xbb223240, 0xe72b, 0x11d0, {0xa9, 0xb4, 0x00, 0xaa, 0x00, 0xc0, 0x99, 0x3e}};
static const Guid HAL = {0x84e63de0, 0x46aa, 0x11cf, {0x81, 0x6f, 0x00, 0x00, 0xc0, 0x20, 0x15, 0x6e}};
static const Guid TEXTURE1 = {0x2cdcd9e0, 0x25a0, 0x11cf, {0xa3, 0x1a, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}}, TEXTURE2 = {0x93281502, 0x8cf8, 0x11d0, {0x89, 0xab, 0x00, 0xa0, 0xc9, 0x05, 0x41, 0x29}};

struct OldDeviceDesc { u32 size, flags, model, caps, transform[2]; int clips; u32 lighting[4], line[14], triangle[14], render_depths, z_depths, max_buffer, max_vertices,
                       min_width, min_height, max_width, max_height, stipple[4], last[12]; }; // 172 bytes in version 3, 204 in 5, 252 in 6
struct FindSearch { u32 size, flags; int hardware; u32 model; Guid id; u32 caps, primitive[14]; };
struct FindResult { u32 size; Guid id; OldDeviceDesc hardware, software; };
struct OldLight { u32 size, type; float color[4], position[3], direction[3], range, falloff, a0, a1, a2, theta, phi; u32 flags; };
struct OldMaterial { u32 size; float diffuse[4], ambient[4], specular[4], emissive[4], power; u32 texture, ramp; };
struct OldViewport { u32 size, x, y, width, height; float a, b, c, d, near_z, far_z; };
struct TransformData { u32 size; const void *in; u32 in_size; void *out; u32 out_size; void *out_h; u32 clip, all, any; Rect extent; };
static_assert(sizeof(OldDeviceDesc) == 252 && sizeof(FindSearch) == 92 && sizeof(OldLight) == 80 && sizeof(OldMaterial) == 80 && sizeof(OldViewport) == 44 && sizeof(TransformData) == 52, "as on Windows");

struct Heard { int calls; bool hardware, names, formats, whole; u32 size; };
static long __stdcall hear_old_device(const Guid *id, const char *description, const char *name, const OldDeviceDesc *hardware, const OldDeviceDesc *software, void *context)
{
    Heard *h = (Heard *)context;
    h->names = (!h->calls || h->names) && description && description[0] && name && name[0] && id;
    if (id->a == HAL.a) h->hardware = hardware->flags && hardware->triangle[0] == 56 && hardware->line[0] == 56, h->size = hardware->size;
    h->whole = (!h->calls || h->whole) && software->size == hardware->size;
    return ++h->calls, 1;
}
static long __stdcall hear_texture_desc(const Desc1 *desc, void *context) // versions 3 and 5
{
    Heard *h = (Heard *)context;
    h->whole = (!h->calls || h->whole) && desc->size == 108 && desc->format.size == 32 && desc->flags & HAS_FORMAT;
    h->formats = h->formats || (desc->format.flags & 0x40 && desc->format.bits == 16 && desc->format.green == 0x7e0);
    return ++h->calls, 1;
}
static bool find_hardware(void *d3d, int slot)
{
    FindSearch search = {sizeof search, 4, 1};
    FindResult result = {sizeof result};
    result.hardware.size = result.software.size = sizeof(OldDeviceDesc);
    long answer = slot == 7 ? call<7>(d3d, &search, &result) : call<8>(d3d, &search, &result);
    return answer == 0 && result.id.a == HAL.a && result.hardware.flags;
}
static const OldMaterial GREY = {80, {1, 1, 1, 1}, {0, 1, 0, 1}, {}, {0, 0, 1, 1}, 0, 0, 0};
static const OldLight SUN = {76, 3, {1, .5f, 0, 1}, {}, {0, 0, 1}, 1000, 0, 1, 0, 0, 0, 0, 0};
static const Vertex WHOLE[] = {{-1, 1, .5f, 0, 0, -1, 0, 0}, {1, 1, .5f, 0, 0, -1, 1, 0}, {-1, -1, .5f, 0, 0, -1, 0, 1}, {1, -1, .5f, 0, 0, -1, 1, 1}};
static const Lit WHITE_WHOLE[] = {{-1, 1, .5f, 0, WHITE, 0, 0, 0}, {1, 1, .5f, 0, WHITE, 0, 1, 0}, {-1, -1, .5f, 0, WHITE, 0, 0, 1}, {1, -1, .5f, 0, WHITE, 0, 1, 1}};
static const u16 SQUARE[] = {0, 1, 2, 2, 1, 3};
