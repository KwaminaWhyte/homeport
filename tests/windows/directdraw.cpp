// A 32-bit Windows program that uses DirectDraw as games do: it lists display modes and surfaces through callbacks, clips by
// a list of rectangles, and asks for the later versions of its objects. Its exit code is the number of failures.
#include "report.h"
#include "own_object.h"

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
API long __stdcall DirectDrawCreateEx(const Guid *, void **, const Guid *, void *);
API long __stdcall DirectDrawCreateClipper(u32, void **, void *);
API long __stdcall DirectDrawEnumerateA(void *, void *);
API long __stdcall DirectDrawEnumerateW(void *, void *);
API long __stdcall DirectDrawEnumerateExA(void *, void *, u32);
API long __stdcall CoInitialize(void *);
API long __stdcall CoCreateInstance(const Guid *, void *, u32, const Guid *, void **);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, long);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);

template <class... A> static long call(void *object, int slot, A... a) { return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...); }
enum { QUERY = 0, RELEASE = 2 };
enum { CREATE_CLIPPER = 4, CREATE_SURFACE = 6, DUPLICATE = 7, ENUM_MODES = 8, ENUM_SURFACES = 9, COOPERATE = 20, SET_MODE = 21, VIDEO_MEMORY = 23 };
enum { GET_LIST = 3, GET_WINDOW = 4, INITIALIZE = 5, LIST_CHANGED = 6, SET_LIST = 7, SET_WINDOW = 8 };
enum { BLT = 5, BLT_BATCH = 6, ENUM_ATTACHED = 9, ENUM_OVERLAYS = 10, GET_ATTACHED = 12, GET_CAPS = 14, GET_DESC = 22, LOCK = 25, SET_CLIPPER = 28, UNLOCK = 32,
       UPDATE_OVERLAY = 33, GET_DIRECTDRAW = 36, PAGE_LOCK = 37, PAGE_UNLOCK = 38, SET_DESC = 39, SET_PRIVATE = 40, GET_PRIVATE = 41, FREE_PRIVATE = 42, UNIQUENESS = 43, CHANGE = 44, GET_LOD = 48 };
enum : u32 { INVALID = 0x80070057, UNSUPPORTED = 0x80004001, NO_INTERFACE = 0x80004002, NO_CLIP_LIST = 0x887600cd, NO_OVERLAYS = 0x88760104, NO_DUPLICATE = 0x88760247, NOT_OVERLAY = 0x88760244,
             TOO_SMALL = 0x88760236, USES_WINDOW = 0x88760237, INITIALIZED = 0x88760005, INVALID_OBJECT = 0x88760082, INVALID_CAPS = 0x88760064, NOT_FOUND = 0x887600ff, MORE_DATA = 0x887602b2, EXPIRED = 0x887602b3 };

static const Guid DRAW1 = {0x6c14db80, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}}, DRAW2 = {0xb3a6f3e0, 0x2b43, 0x11cf, {0xa2, 0xde, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}};
static const Guid DRAW4 = {0x9c59509a, 0x39bd, 0x11d1, {0x8c, 0x4a, 0x00, 0xc0, 0x4f, 0xd9, 0x30, 0xc5}}, DRAW7 = {0x15e65ec0, 0x3b9c, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
static const Guid SURFACE1 = {0x6c14db81, 0xa733, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}}, SURFACE2 = {0x57805885, 0x6eec, 0x11cf, {0x94, 0x41, 0xa8, 0x23, 0x03, 0xc1, 0x0e, 0x27}};
static const Guid SURFACE4 = {0x0b2b8630, 0xad35, 0x11d0, {0x8e, 0xa6, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
static const Guid SURFACE3 = {0xda044e00, 0x69b2, 0x11d0, {0xa1, 0xd5, 0x00, 0xaa, 0x00, 0xb8, 0xdf, 0xbb}}, SURFACE7 = {0x06675a80, 0x3b9b, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};

static const Guid CLASS1 = {0xd7b70ee0, 0x4340, 0x11cf, {0xb0, 0x63, 0x00, 0x20, 0xaf, 0xc2, 0xcd, 0x35}}, CLASS7 = {0x3c305196, 0x50db, 0x11d3, {0x9c, 0xfe, 0x00, 0xc0, 0x4f, 0xd9, 0x30, 0xc5}};
static const Guid TAG = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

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

    void *twin = nullptr, *none = draw;
    say("a duplicate of a plain surface, and none of a chain", call(draw, CREATE_SURFACE, &plain, &small, nullptr) == 0 && call(draw, DUPLICATE, small, &twin) == 0 && twin && twin != small
        && (u32)call(draw, DUPLICATE, chain, &none) == NO_DUPLICATE && !none);
    call(small, RELEASE), say("which has the memory now", call(twin, RELEASE) == 0);

    void *second = nullptr, *third = nullptr, *seventh = nullptr, *first = nullptr, *owner = nullptr;
    say("version 2 of a surface", call(chain, QUERY, &SURFACE2, &second) == 0 && call(second, PAGE_LOCK, 0u) == 0 && call(second, PAGE_UNLOCK, 0u) == 0);
    say("the object that made it", call(second, GET_DIRECTDRAW, &owner) == 0 && owner);
    if (owner) call(owner, RELEASE);
    say("version 3", call(chain, QUERY, &SURFACE3, &third) == 0 && (u32)call(third, SET_DESC, &desc, 0u) == INVALID_CAPS);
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
    say("GetUniquenessValue", call(seventh, UNIQUENESS, &unique) == 0 && unique != 9);
    say("back to version 1", call(seventh, QUERY, &SURFACE1, &first) == 0 && first == chain);
    u32 small_caps[2] = {9, 9};
    say("with its small capabilities", call(first, GET_CAPS, small_caps) == 0 && small_caps[0] & 0x10 && small_caps[1] == 9);
    call(first, RELEASE), call(seventh, RELEASE), call(third, RELEASE), call(second, RELEASE);
    say("every reference is given back", call(chain, RELEASE) == 0);
}

// What came with IDirectDraw4, and the way games use a chain of surfaces.
static void version_4(void *draw)
{
    Desc2 desc = {{124, 0x27, 16, 32}};
    desc.first.back_buffers = 1, desc.first.caps = 0x58;
    void *chain = nullptr, *back = nullptr, *plain = nullptr, *newest = nullptr;
    u32 wanted[4] = {4}, unique = 0, now = 0, count = 0;
    say("a chain of version 4", call(draw, CREATE_SURFACE, &desc, &chain, nullptr) == 0 && call(chain, GET_ATTACHED, wanted, &back) == 0 && back);
    call(back, RELEASE); // games let go of the back buffer at once and use it all the same
    Desc2 locked = {{124}};
    say("the back buffer stays with its chain", call(back, LOCK, nullptr, &locked, 1u, nullptr) == 0 && locked.first.size == 124 && locked.first.pixels && call(back, UNLOCK, nullptr) == 0);
    say("the count of surfaces is given back", call(chain, RELEASE) == 0);

    static u32 own[4 * 4];
    for (u32 i = 0; i < 16; ++i) own[i] = 0x010101 * i;
    desc = {{124, 7, 4, 4}};
    desc.first.caps = 0x840; // plain, in system memory
    say("a plain one", call(draw, CREATE_SURFACE, &desc, &plain, nullptr) == 0 && plain);
    desc = {{124, 0x800}};
    desc.first.pixels = (u8 *)own;
    locked = {{124}};
    say("SetSurfaceDesc: the program's own memory", call(plain, SET_DESC, &desc, 0u) == 0 && call(plain, LOCK, nullptr, &locked, 1u, nullptr) == 0 && locked.first.pixels == (u8 *)own);
    call(plain, UNLOCK, nullptr);

    char text[8] = "private", read[8] = {};
    u32 size = 4;
    say("private data", call(plain, SET_PRIVATE, &TAG, text, 8u, 0u) == 0 && (u32)call(plain, GET_PRIVATE, &TAG, read, &size) == MORE_DATA && size == 8
        && call(plain, GET_PRIVATE, &TAG, read, &size) == 0 && read[0] == 'p' && read[6] == 'e');
    OwnObject mine = {own_table, 1, 0};
    void *same = nullptr;
    size = 4;
    say("an object as private data", call(plain, SET_PRIVATE, &TAG, &mine, 4u, 1u) == 0 && mine.count == 2 && call(plain, GET_PRIVATE, &TAG, &same, &size) == 0 && same == &mine && size == 4);
    say("it is let go", call(plain, FREE_PRIVATE, &TAG) == 0 && mine.count == 1 && (u32)call(plain, FREE_PRIVATE, &TAG) == NOT_FOUND);
    call(plain, SET_PRIVATE, &TAG, text, 8u, 2u), call(plain, UNIQUENESS, &unique), call(plain, CHANGE), call(plain, UNIQUENESS, &now);
    size = 8;
    say("data for one picture only", unique != now && (u32)call(plain, GET_PRIVATE, &TAG, read, &size) == EXPIRED);
    say("version 7 from 4 and back", call(plain, QUERY, &SURFACE7, &newest) == 0 && call(newest, QUERY, &SURFACE4, &same) == 0 && same == plain);
    call(same, RELEASE), call(newest, RELEASE);
    say("it is given back", call(plain, RELEASE) == 0);

    struct { char driver[512], description[512]; long long version; u32 vendor, device, subsystem, revision; Guid id; } card = {};
    static_assert(sizeof card == 1064 || sizeof card == 1056, "as on Windows");
    say("GetDeviceIdentifier", call(draw, 27, &card, 0u) == 0 && card.description[0]);
    u32 caps[95] = {380};
    say("the larger DDCAPS", call(draw, 11, caps, nullptr) == 0 && caps[0] == 380 && caps[1]);
    u32 smaller[82] = {316};
    smaller[79] = smaller[80] = 7;
    say("and a smaller one", call(draw, 11, smaller, nullptr) == 0 && smaller[0] == 316 && smaller[79] == 7);
    say("GetFourCCCodes", call(draw, 13, &count, nullptr) == 0);
    say("TestCooperativeLevel", call(draw, 26) == 0 && call(draw, 25) == 0);
}

static int __stdcall hear_driver(const Guid *id, const char *description, const char *name, void *context)
{
    Heard *h = (Heard *)context;
    h->right = (!h->calls || h->right) && !id && description && description[0] && name && name[0];
    return ++h->calls < h->most;
}
static int __stdcall hear_driver_and_screen(const Guid *id, const char *description, const char *name, void *context, HANDLE) { return hear_driver(id, description, name, context); }

static int __stdcall hear_wide_driver(const Guid *, const wchar_t *description, const wchar_t *name, void *right)
{
    const char *whole = "Primary Display Driver", *short_name = "display";
    while (*whole && *whole == *description) ++whole, ++description;
    while (*short_name && *short_name == *name) ++short_name, ++name;
    *(bool *)right = !*whole && !*description && !*short_name && !*name;
    return 1;
}
static void ways_to_make_it()
{
    bool wide = false;
    say("DirectDrawEnumerateW gives the whole names", DirectDrawEnumerateW((void *)hear_wide_driver, &wide) == 0 && wide);
    Heard drivers = {0, 1}, screens = {0, 1};
    say("DirectDrawEnumerate", DirectDrawEnumerateA((void *)hear_driver, &drivers) == 0 && drivers.calls == 1 && drivers.right);
    say("DirectDrawEnumerateEx", DirectDrawEnumerateExA((void *)hear_driver_and_screen, &screens, 0) == 0 && screens.calls == 1 && screens.right);
    void *draw = nullptr, *clipper = nullptr;
    say("DirectDrawCreateEx makes a version 7 only", (u32)DirectDrawCreateEx(nullptr, &draw, &DRAW4, nullptr) == INVALID && DirectDrawCreateEx(nullptr, &draw, &DRAW7, nullptr) == 0 && draw);
    say("its reference", call(draw, RELEASE) == 0);
    say("DirectDrawCreateClipper", DirectDrawCreateClipper(0, &clipper, nullptr) == 0 && clipper && call(clipper, SET_WINDOW, 0u, window) == 0 && call(clipper, RELEASE) == 0);
    CoInitialize(nullptr);
    draw = nullptr;
    say("CoCreateInstance", CoCreateInstance(&CLASS1, nullptr, 1, &DRAW1, &draw) == 0 && draw && call(draw, 18, nullptr) == 0 && (u32)call(draw, 18, nullptr) == INITIALIZED && call(draw, RELEASE) == 0);
    draw = nullptr;
    say("of version 7", CoCreateInstance(&CLASS7, nullptr, 1, &DRAW7, &draw) == 0 && draw && call(draw, 18, nullptr) == 0 && call(draw, RELEASE) == 0);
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
    say("IDirectDraw4", call(draw, QUERY, &DRAW4, &newer) == 0 && newer);
    // The identifier of Direct3D is put together here, so the program does not hold it, and no 3D library is started for it.
    static volatile u32 first_part = 0x3bba0080;
    Guid direct3d = {first_part, 0x2421, 0x11cf, {0xa3, 0x1a, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}};
    void *none = nullptr;
    say("a 2D program has no Direct3D", (u32)call(draw, QUERY, &direct3d, &none) == NO_INTERFACE && !none);
    if (newer) version_4(newer), call(newer, RELEASE);
    newer = nullptr;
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
    ways_to_make_it();
    ExitProcess(failures);
}
