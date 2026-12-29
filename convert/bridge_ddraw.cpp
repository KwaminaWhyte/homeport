// DirectDraw for converted games: what ddraw.dll exports, and every version of the main object. Surfaces have their own file.
#include "bridge_ddraw.h"

#include <map>
#include <set>

SAME_LAYOUT(RGNDATA, 36); // a header of 32 bytes, then the rectangles
static_assert(offsetof(RGNDATA, Buffer) == 32);
SAME_LAYOUT(DDDEVICEIDENTIFIER, 1064);
SAME_LAYOUT(DDDEVICEIDENTIFIER2, 1072);

IUnknown *com_version(uint32_t address, const char *type, IUnknown **held)
{
    IUnknown *object = com_object(address);
    if (!object || !strcmp(com_type(address), type)) return object;
    void *wanted = nullptr;
    const GUID *iid = com_type_iid(type);
    if (!iid || FAILED(object->QueryInterface(*iid, &wanted))) return nullptr;
    return *held = static_cast<IUnknown *>(wanted);
}

extern "C" __attribute__((weak)) void kit_d3d7_enable(void) {} // for programs built without the library for Direct3D 3 to 7

static void prepare_direct3d()
{
    static bool looked;
    if (!std::exchange(looked, true) && program_names_direct3d()) kit_d3d7_enable();
}

// The driver: none, or one of the two small values that ask for the emulated or the real one.
static GUID *driver_of(uint32_t address) { return pointer<GUID>(address); }

static void bridge_DirectDrawCreate(Cpu *c)
{
    prepare_direct3d();
    Argument<IDirectDraw **> made{argument(c, 1)};
    HRESULT result = DirectDrawCreate(driver_of(argument(c, 0)), made.get(), com_any_object(argument(c, 2)));
    made.done();
    finish(c, static_cast<uint32_t>(result), 3);
}
static void bridge_DirectDrawCreateEx(Cpu *c)
{
    prepare_direct3d();
    uint32_t out = argument(c, 1), iid = argument(c, 2);
    void *made = nullptr;
    HRESULT result = iid ? DirectDrawCreateEx(driver_of(argument(c, 0)), out ? &made : nullptr, *pointer<GUID>(iid), com_any_object(argument(c, 3)))
                         : DDERR_INVALIDPARAMS;
    if (out) M32(out) = made ? com_number(static_cast<IDirectDraw7 *>(made), "IDirectDraw7") : 0;
    finish(c, static_cast<uint32_t>(result), 4);
}
static void bridge_DirectDrawCreateClipper(Cpu *c)
{
    prepare_direct3d();
    Argument<IDirectDrawClipper **> made{argument(c, 1)};
    HRESULT result = DirectDrawCreateClipper(argument(c, 0), made.get(), com_any_object(argument(c, 2)));
    made.done();
    finish(c, static_cast<uint32_t>(result), 3);
}

// Programs keep the addresses they are told, which on Windows are in ddraw.dll, so what is lent here stays.
uint32_t kept_copy(const void *data, size_t size)
{
    static std::map<std::string, uint32_t> kept;
    if (!data) return 0;
    uint32_t &place = kept[std::string(static_cast<const char *>(data), size)];
    if (!place) place = guest_copy(data, size);
    return place;
}

template <class Text> static BOOL CALLBACK tell_driver(GUID *guid, Text description, Text name, LPVOID to)
{
    auto listener = static_cast<const Listener *>(to);
    return listener->tell({kept_copy(guid, sizeof *guid), kept_text(description), kept_text(name), listener->context});
}
template <class Text> static BOOL CALLBACK tell_driver_ex(GUID *guid, Text description, Text name, LPVOID to, HMONITOR monitor)
{
    auto listener = static_cast<const Listener *>(to);
    return listener->tell({kept_copy(guid, sizeof *guid), kept_text(description), kept_text(name), listener->context, monitor ? number_of(monitor) : 0});
}
static void bridge_DirectDrawEnumerateA(Cpu *c)
{
    Listener listener(argument(c, 0), argument(c, 1), 0);
    finish(c, static_cast<uint32_t>(DirectDrawEnumerateA(listener.callback ? tell_driver<LPSTR> : nullptr, &listener)), 2);
}
static void bridge_DirectDrawEnumerateW(Cpu *c)
{
    Listener listener(argument(c, 0), argument(c, 1), 0);
    finish(c, static_cast<uint32_t>(DirectDrawEnumerateW(listener.callback ? tell_driver<LPWSTR> : nullptr, &listener)), 2);
}
static void bridge_DirectDrawEnumerateExA(Cpu *c)
{
    Listener listener(argument(c, 0), argument(c, 1), 0);
    finish(c, static_cast<uint32_t>(DirectDrawEnumerateExA(listener.callback ? tell_driver_ex<LPSTR> : nullptr, &listener, argument(c, 2))), 3);
}
static void bridge_DirectDrawEnumerateExW(Cpu *c)
{
    Listener listener(argument(c, 0), argument(c, 1), 0);
    finish(c, static_cast<uint32_t>(DirectDrawEnumerateExW(listener.callback ? tell_driver_ex<LPWSTR> : nullptr, &listener, argument(c, 2))), 3);
}

// Objects from CoCreateInstance have to be initialized, once, before they are used. The kit's always are.
static std::set<IUnknown *> not_initialized;

HRESULT ddraw_create_instance(const GUID &clsid, IUnknown *outer, const GUID &iid, void **out)
{
    static const GUID draw = {0xd7b70ee0, 0x4340, 0x11cf, {0xb0, 0x63, 0x00, 0x20, 0xaf, 0xc2, 0xcd, 0x35}};
    static const GUID draw7 = {0x3c305196, 0x50db, 0x11d3, {0x9c, 0xfe, 0x00, 0xc0, 0x4f, 0xd9, 0x30, 0xc5}};
    static const GUID clipper = {0x593817a0, 0x7db3, 0x11cf, {0xa2, 0xde, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}};
    IUnknown *made = nullptr;
    HRESULT result = REGDB_E_CLASSNOTREG;
    if (clsid == draw) {
        IDirectDraw *object = nullptr;
        prepare_direct3d();
        result = DirectDrawCreate(nullptr, &object, outer), made = object;
    } else if (clsid == draw7) {
        void *object = nullptr;
        prepare_direct3d();
        result = DirectDrawCreateEx(nullptr, &object, IID_IDirectDraw7, outer), made = static_cast<IDirectDraw7 *>(object);
    } else if (clsid == clipper) {
        IDirectDrawClipper *object = nullptr;
        prepare_direct3d();
        result = DirectDrawCreateClipper(0, &object, outer), made = object;
    }
    if (FAILED(result) || !made) return result;
    result = made->QueryInterface(iid, out);
    made->Release();
    if (SUCCEEDED(result)) not_initialized.insert(static_cast<IUnknown *>(*out));
    return result;
}
template <class I, auto Method> static void initialize(Cpu *c)
{
    IUnknown *object = com_object(argument(c, 0));
    automatic_method<I, Method>(c);
    if (not_initialized.erase(object)) c->eax = DD_OK;
}

template <class I, class Desc> static void draw_EnumDisplayModes(Cpu *c)
{
    auto draw = static_cast<I *>(com_object(argument(c, 0)));
    Argument<Desc *> wanted{argument(c, 2)};
    Listener listener(argument(c, 4), argument(c, 3), DESC2_SIZE);
    finish(c, static_cast<uint32_t>(draw->EnumDisplayModes(argument(c, 1), wanted.get(), &listener, listener.callback ? Listener::desc<Desc> : nullptr)), 5);
}
template <class I, class Surface, class Desc> static void draw_EnumSurfaces(Cpu *c)
{
    auto draw = static_cast<I *>(com_object(argument(c, 0)));
    Argument<Desc *> wanted{argument(c, 2)};
    Listener listener(argument(c, 4), argument(c, 3), DESC2_SIZE);
    finish(c, static_cast<uint32_t>(draw->EnumSurfaces(argument(c, 1), wanted.get(), &listener, listener.callback ? Listener::surface<Surface, Desc> : nullptr)), 5);
}

// The capabilities grew over the years, and the program says in dwSize which it has. What the kit does not know stays 0.
struct Caps {
    uint32_t at, size;
    union {
        DWORD words[128] = {};
        DDCAPS caps;
    };
    explicit Caps(uint32_t at) : at(at), size(at ? std::min<uint32_t>(M32(at), sizeof words) : 0)
    {
        if (size >= 4) std::memcpy(words, &M8(at), size);
    }
    LPDDCAPS get() { return at ? &caps : nullptr; }
    void done() const
    {
        if (size >= 4) std::memcpy(&M8(at), words, size);
    }
};
template <class I> static void draw_GetCaps(Cpu *c)
{
    Caps driver(argument(c, 1)), hel(argument(c, 2));
    HRESULT result = static_cast<I *>(com_object(argument(c, 0)))->GetCaps(driver.get(), hel.get());
    if (SUCCEEDED(result)) driver.done(), hel.done();
    finish(c, static_cast<uint32_t>(result), 3);
}

#define DRAW_METHODS(I, Surface, Desc) \
    UNKNOWN(I), METHOD(I, Compact), METHOD(I, CreateClipper), METHOD(I, CreatePalette), METHOD(I, CreateSurface), METHOD(I, DuplicateSurface), \
    {#I "::EnumDisplayModes", draw_EnumDisplayModes<I, Desc>}, {#I "::EnumSurfaces", draw_EnumSurfaces<I, Surface, Desc>}, \
    METHOD(I, FlipToGDISurface), {#I "::GetCaps", draw_GetCaps<I>}, METHOD(I, GetDisplayMode), METHOD(I, GetFourCCCodes), METHOD(I, GetGDISurface), \
    METHOD(I, GetMonitorFrequency), METHOD(I, GetScanLine), METHOD(I, GetVerticalBlankStatus), {#I "::Initialize", initialize<I, &I::Initialize>}, \
    METHOD(I, RestoreDisplayMode), METHOD(I, SetCooperativeLevel), METHOD(I, SetDisplayMode), METHOD(I, WaitForVerticalBlank)
#define DRAW_METHODS_4(I) \
    METHOD(I, GetAvailableVidMem), METHOD(I, GetSurfaceFromDC), METHOD(I, RestoreAllSurfaces), METHOD(I, TestCooperativeLevel), METHOD(I, GetDeviceIdentifier)

// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_ddraw) {
    OWN(DirectDrawCreate), OWN(DirectDrawCreateEx), OWN(DirectDrawCreateClipper),
    OWN(DirectDrawEnumerateA), OWN(DirectDrawEnumerateW), OWN(DirectDrawEnumerateExA), OWN(DirectDrawEnumerateExW),
    DRAW_METHODS(IDirectDraw, IDirectDrawSurface, DDSURFACEDESC),
    DRAW_METHODS(IDirectDraw2, IDirectDrawSurface, DDSURFACEDESC), METHOD(IDirectDraw2, GetAvailableVidMem),
    DRAW_METHODS(IDirectDraw4, IDirectDrawSurface4, DDSURFACEDESC2), DRAW_METHODS_4(IDirectDraw4),
    DRAW_METHODS(IDirectDraw7, IDirectDrawSurface7, DDSURFACEDESC2), DRAW_METHODS_4(IDirectDraw7),
    METHOD(IDirectDraw7, StartModeTest), METHOD(IDirectDraw7, EvaluateMode),

    UNKNOWN(IDirectDrawPalette), METHOD(IDirectDrawPalette, GetCaps), METHOD(IDirectDrawPalette, GetEntries), METHOD(IDirectDrawPalette, Initialize),
    METHOD(IDirectDrawPalette, SetEntries),
    UNKNOWN(IDirectDrawClipper), METHOD(IDirectDrawClipper, GetClipList), METHOD(IDirectDrawClipper, GetHWnd),
    {"IDirectDrawClipper::Initialize", initialize<IDirectDrawClipper, &IDirectDrawClipper::Initialize>},
    METHOD(IDirectDrawClipper, IsClipListChanged), METHOD(IDirectDrawClipper, SetClipList), METHOD(IDirectDrawClipper, SetHWnd),
    {nullptr, nullptr},
};
