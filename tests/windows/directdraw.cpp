// A 32-bit Windows program that uses DirectDraw as games do: it lists display modes and surfaces through callbacks, clips by
// a list of rectangles, and asks for the later versions of its objects. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
struct Rect { int left, top, right, bottom; };
struct PixelFormat { u32 size, flags, code, bits, red, green, blue, alpha; };
struct Desc { u32 size, flags, height, width; int pitch; u32 back_buffers, refresh, alpha_bits, reserved; u8 *pixels; u32 keys[8]; PixelFormat format; u32 caps; };
struct Desc2 { Desc first; u32 caps[3], stage; };
struct Region { u32 size, type, count, bytes; Rect bound, rects[2]; };
struct Effects { u32 size, effect, rop, more[17], color, keys[4]; };
struct Batch { Rect *to; void *source; Rect *from; u32 flags; Effects *effects; };
static_assert(sizeof(Desc) == 108 && sizeof(Desc2) == 124 && sizeof(Region) == 64 && sizeof(Effects) == 100 && sizeof(Batch) == 20, "as on Windows");
API long __stdcall DirectDrawCreate(const Guid *, void **, void *);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, long);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);

template <class... A> static long call(void *object, int slot, A... a) { return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...); }
enum { QUERY = 0, RELEASE = 2 };
enum { CREATE_CLIPPER = 4, CREATE_SURFACE = 6, ENUM_MODES = 8, ENUM_SURFACES = 9, COOPERATE = 20, SET_MODE = 21, VIDEO_MEMORY = 23 };
enum { GET_LIST = 3, GET_WINDOW = 4, INITIALIZE = 5, LIST_CHANGED = 6, SET_LIST = 7, SET_WINDOW = 8 };
enum { BLT = 5, BLT_BATCH = 6, ENUM_ATTACHED = 9, ENUM_OVERLAYS = 10, GET_ATTACHED = 12, GET_CAPS = 14, GET_DESC = 22, LOCK = 25, SET_CLIPPER = 28, UNLOCK = 32,
       UPDATE_OVERLAY = 33, GET_DIRECTDRAW = 36, PAGE_LOCK = 37, PAGE_UNLOCK = 38, SET_DESC = 39, UNIQUENESS = 43, GET_LOD = 48 };
enum : u32 { INVALID = 0x80070057, UNSUPPORTED = 0x80004001, NO_INTERFACE = 0x80004002, NO_CLIP_LIST = 0x887600cd, NO_OVERLAYS = 0x88760104, NOT_OVERLAY = 0x88760244,
             TOO_SMALL = 0x88760236, USES_WINDOW = 0x88760237, INITIALIZED = 0x88760005, INVALID_OBJECT = 0x88760082 };

static const Guid DRAW1 = {0x6c14db80, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}}, DRAW2 = {0xb3a6f3e0, 0x2b43, 0x11cf, {0xa2, 0xde, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}};
static const Guid DRAW4 = {0x9c59509a, 0x39bd, 0x11d1, {0x8c, 0x4a, 0x00, 0xc0, 0x4f, 0xd9, 0x30, 0xc5}}, DRAW7 = {0x15e65ec0, 0x3b9c, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
static const Guid SURFACE1 = {0x6c14db81, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}}, SURFACE2 = {0x57805885, 0x6eec, 0x11cf, {0x94, 0x41, 0xa8, 0x23, 0x03, 0xc1, 0x0e, 0x27}};
static const Guid SURFACE3 = {0xda044e00, 0x69b2, 0x11d0, {0xa1, 0xd5, 0x00, 0xaa, 0x00, 0xb8, 0xdf, 0xbb}}, SURFACE7 = {0x06675a80, 0x3b9b, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};

struct Heard { int calls, most; bool right; void *surface; Desc last; };
static int __stdcall hear_mode(Desc *mode, void *context)
{
    Heard *h = (Heard *)context;
    h->last = *mode;
    h->right = (!h->calls || h->right) && mode->size == 108 && mode->width && mode->format.size == 32 && mode->pitch == (int)(mode->width * mode->format.bits / 8);
    return ++h->calls < h->most;
}
template <int Size> static int __stdcall hear_surface(void *surface, Desc *desc, void *context)
{
    Heard *h = (Heard *)context;
    h->surface = surface, h->last = *desc;
    h->right = (!h->calls || h->right) && desc->size == Size && (Size == 108 || ((Desc2 *)desc)->stage == 0);
    if (surface) call(surface, RELEASE);
    return ++h->calls < h->most;
}

static HANDLE window;

static void modes(void *draw, const char *name)
{
    Heard all = {0, 1000}, first = {0, 1}, one = {0, 1000};
    say(name, call(draw, ENUM_MODES, 0u, nullptr, &all, (void *)hear_mode) == 0 && all.calls > 10 && all.right);
    say("the callback stops it", call(draw, ENUM_MODES, 0u, nullptr, &first, (void *)hear_mode) == 0 && first.calls == 1);
    Desc wanted = {108, 0x1006, 480, 640};
    wanted.format.size = 32, wanted.format.bits = 16;
    say("only 640x480 in 16 bits", call(draw, ENUM_MODES, 0u, &wanted, &one, (void *)hear_mode) == 0 && one.calls == 1 && one.last.width == 640 && one.last.height == 480 && one.last.format.green == 0x7e0);
    say("no callback", (u32)call(draw, ENUM_MODES, 0u, nullptr, nullptr, nullptr) == INVALID);
}

static void clipping(void *draw)
{
    void *clipper = nullptr, *surface = nullptr;
    HANDLE its = window;
    u32 size = 0;
    int changed = 1;
    say("CreateClipper", call(draw, CREATE_CLIPPER, 0u, &clipper, nullptr) == 0 && clipper);
    say("Initialize again", (u32)call(clipper, INITIALIZE, draw, 0u) == INITIALIZED);
    say("no window yet", call(clipper, GET_WINDOW, &its) == 0 && !its);
    say("no list yet", (u32)call(clipper, GET_LIST, nullptr, nullptr, &size) == NO_CLIP_LIST);
    Region list = {32, 1, 2, 32, {0, 0, 12, 6}, {{0, 0, 4, 4}, {8, 2, 12, 6}}}, got = {};
    say("SetClipList", call(clipper, SET_LIST, &list, 0u) == 0);
    say("IsClipListChanged", call(clipper, LIST_CHANGED, &changed) == 0 && !changed);
    say("its size", call(clipper, GET_LIST, nullptr, nullptr, &size) == 0 && size == 64);
    size = 40;
    say("too little room", (u32)call(clipper, GET_LIST, nullptr, &got, &size) == TOO_SMALL && size == 64);
    say("GetClipList", call(clipper, GET_LIST, nullptr, &got, &size) == 0 && got.size == 32 && got.type == 1 && got.count == 2 && got.bytes == 32
        && got.bound.right == 12 && got.bound.bottom == 6 && got.rects[1].left == 8 && got.rects[1].bottom == 6);
    Rect part = {10, 0, 20, 4};
    say("part of it", call(clipper, GET_LIST, &part, &got, &size) == 0 && size == 48 && got.count == 1 && got.rects[0].left == 10 && got.rects[0].top == 2 && got.rects[0].right == 12);

    Desc desc = {108, 7, 8, 16};
    desc.caps = 0x40;
    call(draw, CREATE_SURFACE, &desc, &surface, nullptr);
    Effects fill = {100};
    fill.color = 0x123456;
    Batch batch[2] = {{nullptr, nullptr, nullptr, 0x400, &fill}, {nullptr, nullptr, nullptr, 0x400, &fill}};
    call(surface, SET_CLIPPER, clipper);
    say("BltBatch", call(surface, BLT_BATCH, batch, 2u, 0u) == 0);
    Desc locked = {108};
    say("only the list is drawn on", call(surface, LOCK, nullptr, &locked, 1u, nullptr) == 0 && *(u32 *)(locked.pixels + 3 * locked.pitch + 12) == 0x123456
        && *(u32 *)(locked.pixels + 3 * locked.pitch + 16) == 0 && *(u32 *)(locked.pixels + 2 * locked.pitch + 32) == 0x123456);
    call(surface, UNLOCK, nullptr);
    call(surface, RELEASE);
    say("the list is taken away", call(clipper, SET_LIST, nullptr, 0u) == 0 && (u32)call(clipper, GET_LIST, nullptr, nullptr, &size) == NO_CLIP_LIST);
    say("SetHWnd", call(clipper, SET_WINDOW, 0u, window) == 0 && call(clipper, GET_WINDOW, &its) == 0 && its == window);
    say("a window's list is its own", (u32)call(clipper, SET_LIST, &list, 0u) == USES_WINDOW);
    say("the clipper is let go", call(clipper, RELEASE) == 0);
}

static void surfaces(void *draw)
{
    enum : u32 { ALL = 1, MATCH = 2, CAN_BE = 8, EXISTS = 16 };
    void *chain = nullptr, *back = nullptr, *small = nullptr;
    Desc desc = {108, 0x27, 16, 32};
    desc.back_buffers = 1, desc.caps = 0x58;
    say("a surface with a back buffer", call(draw, CREATE_SURFACE, &desc, &chain, nullptr) == 0);
    Desc plain = {108, 7, 20, 10};
    plain.caps = 0x40;
    say("a plain one", call(draw, CREATE_SURFACE, &plain, &small, nullptr) == 0);
    Heard all = {0, 1000}, same = {0, 1000}, possible = {0, 1000};
    say("EnumSurfaces", call(draw, ENUM_SURFACES, EXISTS | ALL, nullptr, &all, (void *)hear_surface<108>) == 0 && all.calls == 3 && all.right && all.surface == small);
    say("those that match", call(draw, ENUM_SURFACES, EXISTS | MATCH, &plain, &same, (void *)hear_surface<108>) == 0 && same.calls == 1 && same.surface == small && same.last.height == 20);
    say("one that could be made", call(draw, ENUM_SURFACES, CAN_BE | MATCH, &plain, &possible, (void *)hear_surface<108>) == 0 && possible.calls == 1 && !possible.surface && possible.last.width == 10);
    say("neither kind", (u32)call(draw, ENUM_SURFACES, (u32)ALL, nullptr, &all, (void *)hear_surface<108>) == INVALID);
    call(small, RELEASE);

    u32 wanted = 4;
    Heard attached = {0, 1000}, overlays = {0, 1000};
    say("GetAttachedSurface", call(chain, GET_ATTACHED, &wanted, &back) == 0 && back);
    say("EnumAttachedSurfaces", call(chain, ENUM_ATTACHED, &attached, (void *)hear_surface<108>) == 0 && attached.calls == 1 && attached.right && attached.surface == back);
    say("there are no overlays", (u32)call(chain, ENUM_OVERLAYS, 0u, &overlays, (void *)hear_surface<108>) == NO_OVERLAYS && !overlays.calls
        && (u32)call(chain, UPDATE_OVERLAY, nullptr, back, nullptr, 0u, nullptr) == NOT_OVERLAY);

    void *second = nullptr, *third = nullptr, *seventh = nullptr, *first = nullptr, *owner = nullptr;
    say("version 2 of a surface", call(chain, QUERY, &SURFACE2, &second) == 0 && call(second, PAGE_LOCK, 0u) == 0 && call(second, PAGE_UNLOCK, 0u) == 0);
    say("the object that made it", call(second, GET_DIRECTDRAW, &owner) == 0 && owner);
    if (owner) call(owner, RELEASE);
    say("version 3", call(chain, QUERY, &SURFACE3, &third) == 0 && (u32)call(third, SET_DESC, &desc, 0u) == UNSUPPORTED);
    say("version 7", call(chain, QUERY, &SURFACE7, &seventh) == 0 && seventh);
    Desc2 larger = {{124}};
    larger.stage = 9;
    say("its larger description", call(seventh, GET_DESC, &larger) == 0 && larger.first.size == 124 && larger.first.width == 32 && larger.first.back_buffers == 1 && larger.stage == 0);
    u32 caps[5] = {9, 9, 9, 9, 9}, unique = 9, lod = 0, back_caps[4] = {4};
    say("its larger capabilities", call(seventh, GET_CAPS, caps) == 0 && caps[0] & 0x10 && !caps[1] && !caps[3] && caps[4] == 9);
    void *back7 = nullptr;
    Heard attached7 = {0, 1000};
    say("its back buffer is a version 7 too", call(seventh, GET_ATTACHED, back_caps, &back7) == 0 && call(seventh, ENUM_ATTACHED, &attached7, (void *)hear_surface<124>) == 0
        && attached7.calls == 1 && attached7.right && attached7.surface == back7 && (u32)call(back7, GET_LOD, &lod) == INVALID_OBJECT);
    say("GetUniquenessValue", call(seventh, UNIQUENESS, &unique) == 0 && unique == 0);
    say("back to version 1", call(seventh, QUERY, &SURFACE1, &first) == 0 && first == chain);
    u32 small_caps[2] = {9, 9};
    say("with its small capabilities", call(first, GET_CAPS, small_caps) == 0 && small_caps[0] & 0x10 && small_caps[1] == 9);
    call(first, RELEASE), call(seventh, RELEASE), call(third, RELEASE), call(second, RELEASE);
    say("every reference is given back", call(chain, RELEASE) == 0);
}

extern "C" void __stdcall start()
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "draws"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "draws", "", 0x10000000, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
    void *draw = nullptr, *draw2 = nullptr, *again = nullptr, *newer = nullptr;
    say("DirectDrawCreate", DirectDrawCreate(nullptr, &draw, nullptr) == 0 && draw);
    say("SetCooperativeLevel", call(draw, COOPERATE, window, 8u) == 0);
    say("IDirectDraw2", call(draw, QUERY, &DRAW2, &draw2) == 0 && draw2);
    say("IDirectDraw4 is not offered", (u32)call(draw, QUERY, &DRAW4, &newer) == NO_INTERFACE && !newer);
    say("IDirectDraw7 is offered", (u32)call(draw2, QUERY, &DRAW7, &newer) == 0 && newer);
    if (newer) call(newer, RELEASE);
    modes(draw, "EnumDisplayModes");
    modes(draw2, "EnumDisplayModes of IDirectDraw2");
    clipping(draw);
    surfaces(draw);
    surfaces(draw2);
    say("back to IDirectDraw", call(draw2, QUERY, &DRAW1, &again) == 0 && again == draw);
    say("its shorter SetDisplayMode", call(draw, COOPERATE, window, 0x11u) == 0 && call(again, SET_MODE, 640u, 480u, 16u) == 0 && call(draw2, SET_MODE, 800u, 600u, 16u, 0u, 0u) == 0);
    call(again, RELEASE), call(draw2, RELEASE);
    say("the last reference", call(draw, RELEASE) == 0);
    ExitProcess(failures);
}
