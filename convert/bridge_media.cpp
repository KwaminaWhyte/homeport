// DirectDraw and DirectSound. Their memory is the kit's, outside the program's 4 GB, so a Lock lends a copy and Unlock brings it back.
#include "bridge.h"

#include <ddraw.h>
#include <dsound.h>
#include <map>
#include <vector>

extern "C" IDirectDraw *kit_surface_owner(IDirectDrawSurface *surface);

COM_INTERFACE(IDirectDraw)
COM_INTERFACE(IDirectDraw7)
COM_INTERFACE(IDirectDrawSurface)
COM_INTERFACE(IDirectDrawPalette)
COM_INTERFACE(IDirectDrawClipper)
COM_INTERFACE(IDirectSound)
COM_INTERFACE(IDirectSound8)
COM_INTERFACE(IDirectSoundBuffer)
SAME_LAYOUT(DDSCAPS, 4);
SAME_LAYOUT(DDCOLORKEY, 8);
SAME_LAYOUT(DDPIXELFORMAT, 32);
SAME_LAYOUT(RGNDATA, 36); // a header of 32 bytes, then the rectangles
static_assert(offsetof(RGNDATA, Buffer) == 32);
SAME_LAYOUT(WAVEFORMATEX, 18);
SAME_LAYOUT(DSBCAPS, 20);
SAME_LAYOUT(DSCAPS, 96);

// The 32-bit DDSURFACEDESC: 9 numbers, the address of the pixels, then the rest. DDSURFACEDESC2 is the same with 16 more bytes,
// for cubes, volumes and texture stages, which the kit's surfaces have none of.
enum { DESC_SIZE = 108, DESC2_SIZE = 124, DESC_PIXELS = 36, DESC_REST = 40 };
static const size_t HOST_REST = offsetof(DDSURFACEDESC, ddckCKDestOverlay);
static_assert(offsetof(DDSURFACEDESC, dwReserved) == 32 && sizeof(DDSURFACEDESC) - HOST_REST >= DESC_SIZE - DESC_REST);

static void write_desc(uint32_t to, const DDSURFACEDESC &desc) // its size is there already
{
    std::memcpy(&M8(to + 4), &desc.dwFlags, DESC_PIXELS - 4);
    std::memcpy(&M8(to + DESC_REST), reinterpret_cast<const char *>(&desc) + HOST_REST, DESC_SIZE - DESC_REST);
    if (M32(to) == DESC2_SIZE) std::memset(&M8(to + DESC_SIZE), 0, DESC2_SIZE - DESC_SIZE);
}

template <> struct Argument<LPDDSURFACEDESC, false> {
    uint32_t value;
    DDSURFACEDESC desc = {};
    LPDDSURFACEDESC get()
    {
        if (!value) return nullptr;
        if (M32(value) != DESC_SIZE && M32(value) != DESC2_SIZE) guest_stop("a surface description of %u bytes", M32(value));
        std::memcpy(&desc, &M8(value), DESC_PIXELS);
        std::memcpy(reinterpret_cast<char *>(&desc) + HOST_REST, &M8(value + DESC_REST), DESC_SIZE - DESC_REST);
        desc.dwSize = sizeof desc;
        return &desc;
    }
    void done()
    {
        if (value) write_desc(value, desc);
    }
};
template <> struct Argument<LPDDBLTFX, false> { // 100 bytes; two of its numbers can be surfaces, which only the unsupported Z and alpha effects use
    uint32_t value;
    DDBLTFX fx = {};
    LPDDBLTFX get()
    {
        if (!value) return nullptr;
        fx.dwSize = sizeof fx, fx.dwDDFX = M32(value + 4), fx.dwROP = M32(value + 8), fx.dwFillColor = M32(value + 80);
        std::memcpy(&fx.ddckDestColorkey, &M8(value + 84), sizeof(DDCOLORKEY));
        std::memcpy(&fx.ddckSrcColorkey, &M8(value + 92), sizeof(DDCOLORKEY));
        return &fx;
    }
    void done() {}
};
template <> struct Argument<LPCDSBUFFERDESC, false> {
    uint32_t value;
    DSBUFFERDESC desc = {};
    LPCDSBUFFERDESC get()
    {
        if (!value) return nullptr;
        desc.dwSize = sizeof desc, desc.dwFlags = M32(value + 4), desc.dwBufferBytes = M32(value + 8);
        desc.lpwfxFormat = M32(value + 16) ? pointer<WAVEFORMATEX>(M32(value + 16)) : nullptr;
        return &desc;
    }
    void done() {}
};

struct Lent { uint32_t guest; void *host; size_t size; };
static std::map<IDirectDrawSurface *, Lent> lent_surfaces;

// A program's callback for the EnumSomething methods. Their descriptions are lent to it for one call each.
struct Listener {
    uint32_t callback, context, desc;
    const char *surface; // the interface it gets surfaces as
    Listener(uint32_t callback_, uint32_t context_, int version = 1)
        : callback(callback_), context(context_), desc(guest_alloc(DESC2_SIZE)), surface(surface_name(version)), size_(version < 4 ? DESC_SIZE : DESC2_SIZE) {}
    ~Listener() { guest_free(desc); }
    Listener(const Listener &) = delete;
    static const char *surface_name(int version)
    {
        return version == 1 ? "IDirectDrawSurface" : version == 2 ? "IDirectDrawSurface2" : version == 3 ? "IDirectDrawSurface3"
             : version == 4 ? "IDirectDrawSurface4" : "IDirectDrawSurface7";
    }
    void describe(const DDSURFACEDESC &from) const
    {
        std::memset(&M8(desc), 0, DESC2_SIZE);
        M32(desc) = size_;
        write_desc(desc, from);
    }
    LPDDENUMMODESCALLBACK modes() const { return callback ? tell_mode : nullptr; }
    LPDDENUMSURFACESCALLBACK surfaces() const { return callback ? tell_surface : nullptr; }

  private:
    uint32_t size_;
    static HRESULT CALLBACK tell_mode(LPDDSURFACEDESC mode, LPVOID to)
    {
        auto listener = static_cast<const Listener *>(to);
        listener->describe(*mode);
        const uint32_t arguments[] = {listener->desc, listener->context};
        return static_cast<HRESULT>(guest_callback(listener->callback, arguments, 2));
    }
    static HRESULT CALLBACK tell_surface(LPDIRECTDRAWSURFACE found, LPDDSURFACEDESC desc, LPVOID to)
    {
        auto listener = static_cast<const Listener *>(to);
        listener->describe(*desc);
        const uint32_t arguments[] = {found ? com_number(found, listener->surface) : 0, listener->desc, listener->context};
        return static_cast<HRESULT>(guest_callback(listener->callback, arguments, 3));
    }
};

static void bridge_IDirectDraw_EnumDisplayModes(Cpu *c)
{
    auto dd = static_cast<IDirectDraw *>(com_object(argument(c, 0)));
    Argument<LPDDSURFACEDESC> wanted{argument(c, 2)};
    Listener listener(argument(c, 4), argument(c, 3));
    finish(c, static_cast<uint32_t>(dd->EnumDisplayModes(argument(c, 1), wanted.get(), &listener, listener.modes())), 5);
}
static void bridge_IDirectDraw_EnumSurfaces(Cpu *c)
{
    auto dd = static_cast<IDirectDraw *>(com_object(argument(c, 0)));
    Argument<LPDDSURFACEDESC> wanted{argument(c, 2)};
    Listener listener(argument(c, 4), argument(c, 3));
    finish(c, static_cast<uint32_t>(dd->EnumSurfaces(argument(c, 1), wanted.get(), &listener, listener.surfaces())), 5);
}

static void bridge_IDirectDraw2_SetDisplayMode(Cpu *c)
{
    auto dd = static_cast<IDirectDraw *>(com_object(argument(c, 0)));
    HRESULT result = dd->SetDisplayMode(argument(c, 1), argument(c, 2), argument(c, 3));
    finish(c, static_cast<uint32_t>(result), 6);
}
static void bridge_IDirectDraw2_GetAvailableVidMem(Cpu *c)
{
    uint32_t total = argument(c, 2), available = argument(c, 3);
    if (total) M32(total) = 64u << 20;
    if (available) M32(available) = 64u << 20;
    finish(c, DD_OK, 4);
}
static void bridge_DirectDrawCreateEx(Cpu *c)
{
    uint32_t out = argument(c, 1);
    if (out) M32(out) = 0;
    IDirectDraw *dd = nullptr;
    GUID *guid = argument(c, 0) ? pointer<GUID>(argument(c, 0)) : nullptr;
    IUnknown *outer = argument(c, 3) ? static_cast<IUnknown *>(object_of(argument(c, 3))) : nullptr;
    HRESULT result = DirectDrawCreate(guid, out ? &dd : nullptr, outer);
    if (SUCCEEDED(result) && out && dd) {
        const GUID *iid = argument(c, 2) ? pointer<GUID>(argument(c, 2)) : nullptr;
        const char *type = iid ? com_iid_type(*iid) : nullptr;
        if (type && (!strcmp(type, "IDirectDraw") || !strcmp(type, "IDirectDraw2") || !strcmp(type, "IDirectDraw7"))) {
            M32(out) = com_number(dd, type);
        } else {
            dd->Release();
            result = E_NOINTERFACE;
        }
    }
    finish(c, static_cast<uint32_t>(result), 4);
}
static void bridge_IDirectDraw7_CreateSurface(Cpu *c)
{
    auto dd = static_cast<IDirectDraw *>(com_object(argument(c, 0)));
    Argument<LPDDSURFACEDESC> desc{argument(c, 1)};
    IDirectDrawSurface *surface = nullptr;
    IUnknown *outer = argument(c, 3) ? static_cast<IUnknown *>(object_of(argument(c, 3))) : nullptr;
    HRESULT result = dd->CreateSurface(desc.get(), argument(c, 2) ? &surface : nullptr, outer);
    desc.done();
    if (argument(c, 2)) M32(argument(c, 2)) = surface ? com_number(surface, "IDirectDrawSurface7") : 0;
    finish(c, static_cast<uint32_t>(result), 4);
}
static void bridge_IDirectDraw7_EnumDisplayModes(Cpu *c)
{
    auto dd = static_cast<IDirectDraw *>(com_object(argument(c, 0)));
    Argument<LPDDSURFACEDESC> wanted{argument(c, 2)};
    Listener listener(argument(c, 4), argument(c, 3), 7);
    finish(c, static_cast<uint32_t>(dd->EnumDisplayModes(argument(c, 1), wanted.get(), &listener, listener.modes())), 5);
}
static void bridge_IDirectDraw7_EnumSurfaces(Cpu *c)
{
    auto dd = static_cast<IDirectDraw *>(com_object(argument(c, 0)));
    Argument<LPDDSURFACEDESC> wanted{argument(c, 2)};
    Listener listener(argument(c, 4), argument(c, 3), 7);
    finish(c, static_cast<uint32_t>(dd->EnumSurfaces(argument(c, 1), wanted.get(), &listener, listener.surfaces())), 5);
}
static void bridge_IDirectDraw7_GetGDISurface(Cpu *c)
{
    auto dd = static_cast<IDirectDraw *>(com_object(argument(c, 0)));
    IDirectDrawSurface *surface = nullptr;
    HRESULT result = dd->GetGDISurface(argument(c, 1) ? &surface : nullptr);
    if (argument(c, 1)) M32(argument(c, 1)) = surface ? com_number(surface, "IDirectDrawSurface7") : 0;
    finish(c, static_cast<uint32_t>(result), 2);
}
static void bridge_IDirectDraw7_GetSurfaceFromDC(Cpu *c)
{
    if (argument(c, 2)) M32(argument(c, 2)) = 0;
    finish(c, static_cast<uint32_t>(DDERR_NOTFOUND), 3);
}
static void bridge_IDirectDraw7_GetDeviceIdentifier(Cpu *c)
{
    uint32_t identifier = argument(c, 1);
    if (!identifier) return finish(c, static_cast<uint32_t>(DDERR_INVALIDPARAMS), 2);
    std::memset(&M8(identifier), 0, sizeof(DDDEVICEIDENTIFIER2));
    finish(c, static_cast<uint32_t>(DD_OK), 2);
}
static void bridge_IDirectDraw7_RestoreAllSurfaces(Cpu *c) { finish(c, static_cast<uint32_t>(DD_OK), 1); }
static void bridge_IDirectDraw7_TestCooperativeLevel(Cpu *c) { finish(c, static_cast<uint32_t>(DD_OK), 1); }
static void bridge_IDirectDraw7_StartModeTest(Cpu *c) { finish(c, static_cast<uint32_t>(DDERR_UNSUPPORTED), 4); }
static void bridge_IDirectDraw7_EvaluateMode(Cpu *c) { finish(c, static_cast<uint32_t>(DDERR_UNSUPPORTED), 3); }

static void bridge_IDirectDraw_GetCaps(Cpu *c)
{
    auto dd = static_cast<IDirectDraw *>(com_object(argument(c, 0)));
    uint32_t driver_at = argument(c, 1), hel_at = argument(c, 2);
    DDCAPS driver = {}, hel = {};
    uint32_t driver_size = driver_at ? M32(driver_at) : 0, hel_size = hel_at ? M32(hel_at) : 0;
    auto read = [](uint32_t at, uint32_t size, DDCAPS *out) {
        if (!at || size < 4) return;
        std::memcpy(out, &M8(at), std::min<uint32_t>(size, sizeof *out));
        out->dwSize = size;
    };
    read(driver_at, driver_size, &driver);
    read(hel_at, hel_size, &hel);
    HRESULT result = dd->GetCaps(driver_at ? &driver : nullptr, hel_at ? &hel : nullptr);
    auto write = [](uint32_t at, uint32_t size, const DDCAPS &in) {
        if (!at || size < 4) return;
        uint32_t copy = std::min<uint32_t>(size, sizeof in);
        std::memcpy(&M8(at), &in, copy);
        if (size > copy) std::memset(&M8(at + copy), 0, size - copy);
    };
    if (SUCCEEDED(result)) {
        write(driver_at, driver_size, driver);
        write(hel_at, hel_size, hel);
    }
    finish(c, static_cast<uint32_t>(result), 3);
}

static IDirectDrawSurface *surface_of(const Cpu *c) { return static_cast<IDirectDrawSurface *>(com_object(argument(c, 0))); }

template <int Version> static void surface_EnumAttachedSurfaces(Cpu *c)
{
    Listener listener(argument(c, 2), argument(c, 1), Version);
    finish(c, static_cast<uint32_t>(surface_of(c)->EnumAttachedSurfaces(&listener, listener.surfaces())), 3);
}
template <int Version> static void surface_EnumOverlayZOrders(Cpu *c)
{
    Listener listener(argument(c, 3), argument(c, 2), Version);
    finish(c, static_cast<uint32_t>(surface_of(c)->EnumOverlayZOrders(argument(c, 1), &listener, listener.surfaces())), 4);
}
template <int Version> static void surface_GetAttachedSurface(Cpu *c)
{
    IDirectDrawSurface *found = nullptr;
    HRESULT result = surface_of(c)->GetAttachedSurface(take<LPDDSCAPS>(argument(c, 1)), argument(c, 2) ? &found : nullptr);
    if (argument(c, 2)) M32(argument(c, 2)) = found ? com_number(found, Listener::surface_name(Version)) : 0;
    finish(c, static_cast<uint32_t>(result), 3);
}
static void surface_GetCaps2(Cpu *c) // DDSCAPS2: three more numbers
{
    uint32_t to = argument(c, 1);
    HRESULT result = surface_of(c)->GetCaps(take<LPDDSCAPS>(to));
    if (to) std::memset(&M8(to + 4), 0, 12);
    finish(c, static_cast<uint32_t>(result), 2);
}
static void bridge_IDirectDrawSurface_BltBatch(Cpu *c)
{
    uint32_t from = argument(c, 1), count = argument(c, 2);
    HRESULT result = from ? DD_OK : DDERR_INVALIDPARAMS;
    for (uint32_t i = 0; from && i < count && result == DD_OK; ++i, from += 20) { // DDBLTBATCH: four addresses and the flags
        Argument<LPDDBLTFX> fx{M32(from + 16)};
        DDBLTBATCH one = {take<LPRECT>(M32(from)), take<LPDIRECTDRAWSURFACE>(M32(from + 4)), take<LPRECT>(M32(from + 8)), M32(from + 12), fx.get()};
        result = surface_of(c)->BltBatch(&one, 1, argument(c, 3));
    }
    finish(c, static_cast<uint32_t>(result), 4);
}
static void bridge_IDirectDrawSurface_UpdateOverlay(Cpu *c) // the kit has no overlays, so it reads no effects
{
    finish(c, static_cast<uint32_t>(surface_of(c)->UpdateOverlay(take<LPRECT>(argument(c, 1)), take<LPDIRECTDRAWSURFACE>(argument(c, 2)),
        take<LPRECT>(argument(c, 3)), argument(c, 4), nullptr)), 6);
}

// What the later versions of a surface add.
static void surface_GetDDInterface(Cpu *c)
{
    uint32_t to = argument(c, 1);
    if (!to) return finish(c, static_cast<uint32_t>(DDERR_INVALIDPARAMS), 2);
    IDirectDraw *owner = kit_surface_owner(surface_of(c));
    if (owner) owner->AddRef();
    M32(to) = owner ? com_number(owner, "IDirectDraw") : 0;
    finish(c, static_cast<uint32_t>(owner ? DD_OK : DDERR_INVALIDOBJECT), 2);
}
template <HRESULT Result, int Arguments> static void surface_answer(Cpu *c) { finish(c, static_cast<uint32_t>(Result), 1 + Arguments); }
static void surface_GetUniquenessValue(Cpu *c)
{
    if (argument(c, 1)) M32(argument(c, 1)) = 0; // the value for a surface that may change at any time
    finish(c, static_cast<uint32_t>(argument(c, 1) ? DD_OK : DDERR_INVALIDPARAMS), 2);
}

static void bridge_IDirectDrawSurface_Lock(Cpu *c)
{
    auto surface = static_cast<IDirectDrawSurface *>(com_object(argument(c, 0)));
    Argument<LPDDSURFACEDESC> desc{argument(c, 2)};
    auto rect = take<LPRECT>(argument(c, 1));
    HRESULT result = surface->Lock(rect, desc.get(), argument(c, 3), nullptr);
    desc.done();
    if (SUCCEEDED(result)) {
        size_t rows = rect ? static_cast<size_t>(rect->bottom - rect->top) : desc.desc.dwHeight;
        size_t width = rect ? static_cast<size_t>(rect->right - rect->left) : desc.desc.dwWidth;
        size_t size = (rows - 1) * static_cast<size_t>(desc.desc.lPitch) + width * desc.desc.ddpfPixelFormat.dwRGBBitCount / 8;
        uint32_t copy = guest_copy(desc.desc.lpSurface, size);
        lent_surfaces[surface] = {copy, desc.desc.lpSurface, size};
        M32(desc.value + DESC_PIXELS) = copy;
    }
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_IDirectDrawSurface_Unlock(Cpu *c)
{
    auto surface = static_cast<IDirectDrawSurface *>(com_object(argument(c, 0)));
    auto found = lent_surfaces.find(surface);
    void *host = nullptr;
    if (found != lent_surfaces.end()) {
        host = found->second.host;
        std::memcpy(host, &M8(found->second.guest), found->second.size);
        guest_free(found->second.guest);
        lent_surfaces.erase(found);
    }
    finish(c, static_cast<uint32_t>(surface->Unlock(argument(c, 1) ? host : nullptr)), 2);
}

static void bridge_IDirectSoundBuffer_Lock(Cpu *c)
{
    auto buffer = static_cast<IDirectSoundBuffer *>(com_object(argument(c, 0)));
    void *parts[2] = {};
    DWORD sizes[2] = {};
    HRESULT result = buffer->Lock(argument(c, 1), argument(c, 2), &parts[0], &sizes[0], &parts[1], &sizes[1], argument(c, 7));
    for (int i = 0; i < 2; ++i) {
        uint32_t copy = 0;
        if (SUCCEEDED(result) && parts[i] && sizes[i]) {
            copy = guest_alloc(sizes[i] + 16); // the kit's address goes after the sound, for Unlock
            std::memcpy(&M8(copy), parts[i], sizes[i]);
            M64(copy + sizes[i]) = reinterpret_cast<uint64_t>(parts[i]);
            M32(copy + sizes[i] + 8) = sizes[i];
        }
        if (argument(c, 3 + 2 * static_cast<size_t>(i))) M32(argument(c, 3 + 2 * static_cast<size_t>(i))) = copy;
        if (argument(c, 4 + 2 * static_cast<size_t>(i))) M32(argument(c, 4 + 2 * static_cast<size_t>(i))) = sizes[i];
    }
    finish(c, static_cast<uint32_t>(result), 8);
}
static void bridge_IDirectSoundBuffer_Unlock(Cpu *c)
{
    auto buffer = static_cast<IDirectSoundBuffer *>(com_object(argument(c, 0)));
    void *parts[2] = {};
    DWORD sizes[2] = {argument(c, 2), argument(c, 4)};
    for (int i = 0; i < 2; ++i) {
        uint32_t copy = argument(c, 1 + 2 * static_cast<size_t>(i));
        if (!copy) continue;
        uint32_t end = copy + guest_size(copy) - 16, size = std::min(static_cast<uint32_t>(M32(end + 8)), static_cast<uint32_t>(sizes[i]));
        parts[i] = reinterpret_cast<void *>(static_cast<uintptr_t>(M64(end)));
        std::memcpy(parts[i], &M8(copy), size);
        guest_free(copy);
    }
    finish(c, static_cast<uint32_t>(buffer->Unlock(parts[0], sizes[0], parts[1], sizes[1])), 5);
}

static void bridge_mmioOpenA(Cpu *c)
{
    if (argument(c, 1)) {
        for (uint32_t i = 0; i < 72; i += 4) {
            if (M32(argument(c, 1) + i)) guest_stop("mmioOpen with settings of its own");
        }
    }
    finish(c, number_of(mmioOpenA(pointer<char>(argument(c, 0)), nullptr, argument(c, 2))), 3);
}

static void bridge_DirectPlayCreate(Cpu *c)
{
    M32(argument(c, 1)) = 0;
    finish(c, 0x887700fau, 3); // DPERR_UNAVAILABLE, as the kit answers
}
static void bridge_DirectPlayEnumerateA(Cpu *c) { finish(c, 0, 2); } // no network services to list
static void bridge_DirectSoundEnumerateA(Cpu *c)
{
    uint32_t callback = argument(c, 0), context = argument(c, 1);
    if (callback) {
        static const GUID primary = {0xdef00000, 0x9c6d, 0x47ed, {0xaa, 0xf1, 0x4d, 0xda, 0x8f, 0x2b, 0x5c, 0x03}};
        uint32_t guid = guest_copy(&primary, sizeof primary);
        uint32_t description = guest_copy("Primary Sound Driver", 21);
        uint32_t module = guest_copy("dsound.dll", 11);
        const uint32_t arguments[] = {guid, description, module, context};
        guest_callback(callback, arguments, 4);
        guest_free(guid), guest_free(description), guest_free(module);
    }
    finish(c, 0, 2); // DS_OK
}


// Wave input and the rest of wave output have no device here.
static void bridge_wave_out_message(Cpu *c) { finish(c, MMSYSERR_NOTSUPPORTED, 4); }
static void bridge_wave_in_message(Cpu *c) { finish(c, MMSYSERR_NOTSUPPORTED, 4); }
static void bridge_wave_in_get_dev_caps_a(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 3); }
static void bridge_wave_in_get_dev_caps_w(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 3); }
static void bridge_wave_out_get_dev_caps_a(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 3); }
static void bridge_wave_out_get_dev_caps_w(Cpu *c) { finish(c, MMSYSERR_NODRIVER, 3); }
static void bridge_wave_in_get_num_devs(Cpu *c) { finish(c, 0, 0); }
static void bridge_wave_in_open(Cpu *c)
{
    if (argument(c, 0)) M32(argument(c, 0)) = 0;
    finish(c, MMSYSERR_NODRIVER, 6);
}
static void bridge_wave_in_close(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 1); }
static void bridge_wave_in_prepare_header(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 3); }
static void bridge_wave_in_unprepare_header(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 3); }
static void bridge_wave_in_reset(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 1); }
static void bridge_wave_in_write(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 3); }
static void bridge_wave_in_start(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 1); }
static void bridge_wave_in_stop(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 1); }
static void bridge_wave_in_add_buffer(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 3); }
static void bridge_wave_out_write(Cpu *c) { finish(c, MMSYSERR_INVALHANDLE, 3); }
static void bridge_GetDeviceID(Cpu *c) // DSOUND#9
{
    uint32_t target = argument(c, 1);
    if (!target) return finish(c, 0x8878000au, 2); // DSERR_INVALIDPARAM
    std::memset(&M8(target), 0, 16);
    finish(c, 0, 2);
}

#define UNKNOWN(I) {#I "::QueryInterface", com_query}, METHOD(I, AddRef), {#I "::Release", com_release}
#define SURFACE(I, name) {I "::" #name, automatic_method<IDirectDrawSurface, &IDirectDrawSurface::name>}
// The methods every version of a surface has. Versions 4 and 7 take larger descriptions and capabilities.
#define SURFACE_METHODS(I, version, get_caps) \
    {I "::QueryInterface", com_query}, {I "::AddRef", com_addref}, {I "::Release", com_release}, SURFACE(I, AddAttachedSurface), \
    SURFACE(I, AddOverlayDirtyRect), SURFACE(I, Blt), {I "::BltBatch", bridge_IDirectDrawSurface_BltBatch}, SURFACE(I, BltFast), \
    SURFACE(I, DeleteAttachedSurface), {I "::EnumAttachedSurfaces", surface_EnumAttachedSurfaces<version>}, \
    {I "::EnumOverlayZOrders", surface_EnumOverlayZOrders<version>}, SURFACE(I, Flip), \
    {I "::GetAttachedSurface", surface_GetAttachedSurface<version>}, SURFACE(I, GetBltStatus), {I "::GetCaps", get_caps}, \
    SURFACE(I, GetClipper), SURFACE(I, GetColorKey), SURFACE(I, GetDC), SURFACE(I, GetFlipStatus), SURFACE(I, GetOverlayPosition), \
    SURFACE(I, GetPalette), SURFACE(I, GetPixelFormat), SURFACE(I, GetSurfaceDesc), SURFACE(I, Initialize), SURFACE(I, IsLost), \
    {I "::Lock", bridge_IDirectDrawSurface_Lock}, SURFACE(I, ReleaseDC), SURFACE(I, Restore), SURFACE(I, SetClipper), \
    SURFACE(I, SetColorKey), SURFACE(I, SetOverlayPosition), SURFACE(I, SetPalette), {I "::Unlock", bridge_IDirectDrawSurface_Unlock}, \
    {I "::UpdateOverlay", bridge_IDirectDrawSurface_UpdateOverlay}, SURFACE(I, UpdateOverlayDisplay), SURFACE(I, UpdateOverlayZOrder)
#define SURFACE_GET_CAPS automatic_method<IDirectDrawSurface, &IDirectDrawSurface::GetCaps>
#define SURFACE_METHODS_2(I) \
    {I "::GetDDInterface", surface_GetDDInterface}, {I "::PageLock", surface_answer<DD_OK, 1>}, {I "::PageUnlock", surface_answer<DD_OK, 1>}
#define SURFACE_METHODS_3(I) SURFACE_METHODS_2(I), {I "::SetSurfaceDesc", surface_answer<DDERR_UNSUPPORTED, 2>}
#define SURFACE_METHODS_4(I) SURFACE_METHODS_3(I), \
    {I "::SetPrivateData", surface_answer<DDERR_UNSUPPORTED, 4>}, {I "::GetPrivateData", surface_answer<DDERR_NOTFOUND, 3>}, \
    {I "::FreePrivateData", surface_answer<DDERR_NOTFOUND, 1>}, {I "::GetUniquenessValue", surface_GetUniquenessValue}, \
    {I "::ChangeUniquenessValue", surface_answer<DD_OK, 0>}
// Priorities and levels of detail are for managed textures, which there are none of.
#define SURFACE_METHODS_7(I) SURFACE_METHODS_4(I), \
    {I "::SetPriority", surface_answer<DDERR_INVALIDOBJECT, 1>}, {I "::GetPriority", surface_answer<DDERR_INVALIDOBJECT, 1>}, \
    {I "::SetLOD", surface_answer<DDERR_INVALIDOBJECT, 1>}, {I "::GetLOD", surface_answer<DDERR_INVALIDOBJECT, 1>}

// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_media) {
    UNKNOWN(IDirectDraw), METHOD(IDirectDraw, Compact), METHOD(IDirectDraw, CreateClipper), METHOD(IDirectDraw, CreatePalette),
    METHOD(IDirectDraw, CreateSurface), METHOD(IDirectDraw, DuplicateSurface), OWN_METHOD(IDirectDraw, EnumDisplayModes), OWN_METHOD(IDirectDraw, EnumSurfaces),
    METHOD(IDirectDraw, FlipToGDISurface), OWN_METHOD(IDirectDraw, GetCaps), METHOD(IDirectDraw, GetDisplayMode), METHOD(IDirectDraw, GetFourCCCodes),
    METHOD(IDirectDraw, GetGDISurface), METHOD(IDirectDraw, GetMonitorFrequency), METHOD(IDirectDraw, GetScanLine),
    METHOD(IDirectDraw, GetVerticalBlankStatus), METHOD(IDirectDraw, Initialize), METHOD(IDirectDraw, RestoreDisplayMode),
    METHOD(IDirectDraw, SetCooperativeLevel), METHOD(IDirectDraw, SetDisplayMode), METHOD(IDirectDraw, WaitForVerticalBlank),

    {"IDirectDraw2::QueryInterface", com_query}, {"IDirectDraw2::AddRef", com_addref}, {"IDirectDraw2::Release", com_release},
    {"IDirectDraw2::Compact", automatic_method<IDirectDraw, &IDirectDraw::Compact>},
    {"IDirectDraw2::CreateClipper", automatic_method<IDirectDraw, &IDirectDraw::CreateClipper>},
    {"IDirectDraw2::CreatePalette", automatic_method<IDirectDraw, &IDirectDraw::CreatePalette>},
    {"IDirectDraw2::CreateSurface", automatic_method<IDirectDraw, &IDirectDraw::CreateSurface>},
    {"IDirectDraw2::DuplicateSurface", automatic_method<IDirectDraw, &IDirectDraw::DuplicateSurface>},
    {"IDirectDraw2::EnumDisplayModes", bridge_IDirectDraw_EnumDisplayModes}, {"IDirectDraw2::EnumSurfaces", bridge_IDirectDraw_EnumSurfaces},
    {"IDirectDraw2::FlipToGDISurface", automatic_method<IDirectDraw, &IDirectDraw::FlipToGDISurface>},
    {"IDirectDraw2::GetCaps", bridge_IDirectDraw_GetCaps},
    {"IDirectDraw2::GetDisplayMode", automatic_method<IDirectDraw, &IDirectDraw::GetDisplayMode>},
    {"IDirectDraw2::GetFourCCCodes", automatic_method<IDirectDraw, &IDirectDraw::GetFourCCCodes>},
    {"IDirectDraw2::GetGDISurface", automatic_method<IDirectDraw, &IDirectDraw::GetGDISurface>},
    {"IDirectDraw2::GetMonitorFrequency", automatic_method<IDirectDraw, &IDirectDraw::GetMonitorFrequency>},
    {"IDirectDraw2::GetScanLine", automatic_method<IDirectDraw, &IDirectDraw::GetScanLine>},
    {"IDirectDraw2::GetVerticalBlankStatus", automatic_method<IDirectDraw, &IDirectDraw::GetVerticalBlankStatus>},
    {"IDirectDraw2::Initialize", automatic_method<IDirectDraw, &IDirectDraw::Initialize>},
    {"IDirectDraw2::RestoreDisplayMode", automatic_method<IDirectDraw, &IDirectDraw::RestoreDisplayMode>},
    {"IDirectDraw2::SetCooperativeLevel", automatic_method<IDirectDraw, &IDirectDraw::SetCooperativeLevel>},
    {"IDirectDraw2::SetDisplayMode", bridge_IDirectDraw2_SetDisplayMode},
    {"IDirectDraw2::WaitForVerticalBlank", automatic_method<IDirectDraw, &IDirectDraw::WaitForVerticalBlank>},
    {"IDirectDraw2::GetAvailableVidMem", bridge_IDirectDraw2_GetAvailableVidMem},

    {"IDirectDraw7::QueryInterface", com_query}, {"IDirectDraw7::AddRef", com_addref}, {"IDirectDraw7::Release", com_release},
    {"IDirectDraw7::Compact", automatic_method<IDirectDraw, &IDirectDraw::Compact>},
    {"IDirectDraw7::CreateClipper", automatic_method<IDirectDraw, &IDirectDraw::CreateClipper>},
    {"IDirectDraw7::CreatePalette", automatic_method<IDirectDraw, &IDirectDraw::CreatePalette>},
    {"IDirectDraw7::CreateSurface", bridge_IDirectDraw7_CreateSurface},
    {"IDirectDraw7::DuplicateSurface", automatic_method<IDirectDraw, &IDirectDraw::DuplicateSurface>},
    {"IDirectDraw7::EnumDisplayModes", bridge_IDirectDraw7_EnumDisplayModes},
    {"IDirectDraw7::EnumSurfaces", bridge_IDirectDraw7_EnumSurfaces},
    {"IDirectDraw7::FlipToGDISurface", automatic_method<IDirectDraw, &IDirectDraw::FlipToGDISurface>},
    {"IDirectDraw7::GetCaps", bridge_IDirectDraw_GetCaps},
    {"IDirectDraw7::GetDisplayMode", automatic_method<IDirectDraw, &IDirectDraw::GetDisplayMode>},
    {"IDirectDraw7::GetFourCCCodes", automatic_method<IDirectDraw, &IDirectDraw::GetFourCCCodes>},
    {"IDirectDraw7::GetGDISurface", bridge_IDirectDraw7_GetGDISurface},
    {"IDirectDraw7::GetMonitorFrequency", automatic_method<IDirectDraw, &IDirectDraw::GetMonitorFrequency>},
    {"IDirectDraw7::GetScanLine", automatic_method<IDirectDraw, &IDirectDraw::GetScanLine>},
    {"IDirectDraw7::GetVerticalBlankStatus", automatic_method<IDirectDraw, &IDirectDraw::GetVerticalBlankStatus>},
    {"IDirectDraw7::Initialize", automatic_method<IDirectDraw, &IDirectDraw::Initialize>},
    {"IDirectDraw7::RestoreDisplayMode", automatic_method<IDirectDraw, &IDirectDraw::RestoreDisplayMode>},
    {"IDirectDraw7::SetCooperativeLevel", automatic_method<IDirectDraw, &IDirectDraw::SetCooperativeLevel>},
    {"IDirectDraw7::SetDisplayMode", bridge_IDirectDraw2_SetDisplayMode},
    {"IDirectDraw7::WaitForVerticalBlank", automatic_method<IDirectDraw, &IDirectDraw::WaitForVerticalBlank>},
    {"IDirectDraw7::GetAvailableVidMem", bridge_IDirectDraw2_GetAvailableVidMem},
    {"IDirectDraw7::GetSurfaceFromDC", bridge_IDirectDraw7_GetSurfaceFromDC},
    {"IDirectDraw7::RestoreAllSurfaces", bridge_IDirectDraw7_RestoreAllSurfaces},
    {"IDirectDraw7::TestCooperativeLevel", bridge_IDirectDraw7_TestCooperativeLevel},
    {"IDirectDraw7::GetDeviceIdentifier", bridge_IDirectDraw7_GetDeviceIdentifier},
    {"IDirectDraw7::StartModeTest", bridge_IDirectDraw7_StartModeTest},
    {"IDirectDraw7::EvaluateMode", bridge_IDirectDraw7_EvaluateMode},

    SURFACE_METHODS("IDirectDrawSurface", 1, SURFACE_GET_CAPS),
    SURFACE_METHODS("IDirectDrawSurface2", 2, SURFACE_GET_CAPS), SURFACE_METHODS_2("IDirectDrawSurface2"),
    SURFACE_METHODS("IDirectDrawSurface3", 3, SURFACE_GET_CAPS), SURFACE_METHODS_3("IDirectDrawSurface3"),
    SURFACE_METHODS("IDirectDrawSurface4", 4, surface_GetCaps2), SURFACE_METHODS_4("IDirectDrawSurface4"),
    SURFACE_METHODS("IDirectDrawSurface7", 7, surface_GetCaps2), SURFACE_METHODS_7("IDirectDrawSurface7"),

    UNKNOWN(IDirectDrawPalette), METHOD(IDirectDrawPalette, GetCaps), METHOD(IDirectDrawPalette, GetEntries), METHOD(IDirectDrawPalette, Initialize),
    METHOD(IDirectDrawPalette, SetEntries),
    UNKNOWN(IDirectDrawClipper), METHOD(IDirectDrawClipper, GetClipList), METHOD(IDirectDrawClipper, GetHWnd), METHOD(IDirectDrawClipper, Initialize),
    METHOD(IDirectDrawClipper, IsClipListChanged), METHOD(IDirectDrawClipper, SetClipList), METHOD(IDirectDrawClipper, SetHWnd),

    UNKNOWN(IDirectSound), METHOD(IDirectSound, CreateSoundBuffer), METHOD(IDirectSound, GetCaps), METHOD(IDirectSound, DuplicateSoundBuffer),
    METHOD(IDirectSound, SetCooperativeLevel), METHOD(IDirectSound, Compact), METHOD(IDirectSound, GetSpeakerConfig),
    METHOD(IDirectSound, SetSpeakerConfig), METHOD(IDirectSound, Initialize),
    UNKNOWN(IDirectSound8), METHOD(IDirectSound8, CreateSoundBuffer), METHOD(IDirectSound8, GetCaps), METHOD(IDirectSound8, DuplicateSoundBuffer),
    METHOD(IDirectSound8, SetCooperativeLevel), METHOD(IDirectSound8, Compact), METHOD(IDirectSound8, GetSpeakerConfig),
    METHOD(IDirectSound8, SetSpeakerConfig), METHOD(IDirectSound8, Initialize), METHOD(IDirectSound8, VerifyCertification),
    UNKNOWN(IDirectSoundBuffer), METHOD(IDirectSoundBuffer, GetCaps), METHOD(IDirectSoundBuffer, GetCurrentPosition),
    METHOD(IDirectSoundBuffer, GetFormat), METHOD(IDirectSoundBuffer, GetVolume), METHOD(IDirectSoundBuffer, GetPan),
    METHOD(IDirectSoundBuffer, GetFrequency), METHOD(IDirectSoundBuffer, GetStatus), METHOD(IDirectSoundBuffer, Initialize),
    OWN_METHOD(IDirectSoundBuffer, Lock), METHOD(IDirectSoundBuffer, Play), METHOD(IDirectSoundBuffer, SetCurrentPosition),
    METHOD(IDirectSoundBuffer, SetFormat), METHOD(IDirectSoundBuffer, SetVolume), METHOD(IDirectSoundBuffer, SetPan),
    METHOD(IDirectSoundBuffer, SetFrequency), METHOD(IDirectSoundBuffer, Stop), OWN_METHOD(IDirectSoundBuffer, Unlock),
    METHOD(IDirectSoundBuffer, Restore),

    OWN(mmioOpenA), CALL(joyGetDevCapsA), CALL(joyGetPos), CALL(DirectDrawCreate), OWN(DirectDrawCreateEx), CALL(DirectSoundCreate), CALL(DirectSoundCreate8),
    {"DSOUND#1", automatic<DirectSoundCreate>}, {"DSOUND#11", automatic<DirectSoundCreate8>},
    {"DSOUND#9", bridge_GetDeviceID}, {"GetDeviceID", bridge_GetDeviceID},
    {"DPLAYX#1", bridge_DirectPlayCreate}, {"DPLAYX#2", bridge_DirectPlayEnumerateA},
    {"DSOUND#2", bridge_DirectSoundEnumerateA},
    CALL(waveOutSetVolume), CALL(waveOutGetNumDevs), CALL(waveOutOpen), CALL(waveOutClose), CALL(waveOutGetVolume),
    {"waveOutMessage", bridge_wave_out_message}, {"waveInMessage", bridge_wave_in_message},
    {"waveInGetDevCapsA", bridge_wave_in_get_dev_caps_a}, {"waveInGetDevCapsW", bridge_wave_in_get_dev_caps_w},
    {"waveOutGetDevCapsA", bridge_wave_out_get_dev_caps_a}, {"waveOutGetDevCapsW", bridge_wave_out_get_dev_caps_w},
    {"waveInGetNumDevs", bridge_wave_in_get_num_devs}, {"waveInOpen", bridge_wave_in_open},
    {"waveInClose", bridge_wave_in_close}, {"waveInPrepareHeader", bridge_wave_in_prepare_header},
    {"waveInUnprepareHeader", bridge_wave_in_unprepare_header}, {"waveInReset", bridge_wave_in_reset},
    {"waveInWrite", bridge_wave_in_write}, {"waveInStart", bridge_wave_in_start}, {"waveInStop", bridge_wave_in_stop},
    {"waveInAddBuffer", bridge_wave_in_add_buffer}, {"waveOutWrite", bridge_wave_out_write},
    {nullptr, nullptr},
};
