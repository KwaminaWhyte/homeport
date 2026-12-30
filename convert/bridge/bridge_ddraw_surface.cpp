// DirectDraw's surfaces for converted games, every version of them.
#include "bridge_ddraw.h"
#include "bridge_private_data.h"
#include "../../kit/src/window/pace.h"

#include <map>
#include <set>

template <> struct Argument<LPDDBLTFX, false> { // 100 bytes; some of its numbers can be surfaces, which only effects that nothing supports use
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

template <class I> static I *surface_of(const Cpu *c) { return static_cast<I *>(com_object(argument(c, 0))); }

// Back buffers, mipmap levels and the sides of a cube belong to the surface they were made with. A program may let go of its
// last reference to one and still use it, and may let go of one after the whole is gone.
static std::map<IUnknown *, std::set<IUnknown *>> parts; // of a surface, by the interface they were asked from
static std::set<IUnknown *> is_part;
static std::set<IUnknown *> joined; // with AddAttachedSurface: these are surfaces of their own

static bool any_version(IUnknown *surface, const std::set<IUnknown *> &of)
{
    if (of.empty()) return false;
    for (IUnknown *version : com_versions(surface)) {
        if (of.count(version)) return true;
    }
    return false;
}
static void remember_part(IUnknown *whole, IUnknown *part, DWORD caps)
{
    if (caps & DDSCAPS_ZBUFFER || any_version(part, joined)) return;
    auto own = parts.find(part); // a chain leads back to its first surface
    for (IUnknown *version : com_versions(whole)) {
        if (version == part || (own != parts.end() && own->second.count(version))) return;
    }
    parts[whole].insert(part);
    is_part.insert(part);
}

struct Loan {
    uint32_t guest;
    void *host;
    size_t size;
    RECT rect; // all zero for the whole surface
};
static std::map<IUnknown *, std::vector<Loan>> loans;

static void surface_ended(IUnknown *surface)
{
    for (IUnknown *version : com_versions(surface)) {
        auto lent = loans.find(version);
        if (lent != loans.end()) {
            for (const Loan &loan : lent->second) guest_free(loan.guest);
            loans.erase(lent);
        }
        joined.erase(version), is_part.erase(version);
        auto found = parts.find(version);
        if (found == parts.end()) continue;
        std::set<IUnknown *> own = std::move(found->second);
        parts.erase(found);
        for (IUnknown *part : own) {
            if (!is_part.count(part)) continue; // it is gone already
            surface_ended(part);
            com_ended(part, true);
        }
    }
}
static void surface_Release(Cpu *c)
{
    IUnknown *surface = com_any_object(argument(c, 0));
    ULONG left = surface->Release();
    if (!left && !any_version(surface, is_part) && com_type(argument(c, 0))) {
        surface_ended(surface);
        com_ended(surface);
    }
    finish(c, left, 1);
}

template <class I> static void surface_AddAttachedSurface(Cpu *c)
{
    Argument<I *> added{argument(c, 1)};
    I *surface = added.get();
    HRESULT result = surface_of<I>(c)->AddAttachedSurface(surface);
    if (SUCCEEDED(result) && surface) joined.insert(surface);
    added.done();
    finish(c, static_cast<uint32_t>(result), 2);
}
template <class I, class Caps> static void surface_GetAttachedSurface(Cpu *c)
{
    I *surface = surface_of<I>(c), *found = nullptr;
    uint32_t to = argument(c, 2), address = 0;
    HRESULT result = surface->GetAttachedSurface(take<Caps *>(argument(c, 1)), to ? &found : nullptr);
    if (found) {
        Caps caps = {};
        address = com_number(found, interface_name<I>());
        found->GetCaps(&caps);
        remember_part(surface, found, caps.dwCaps);
    }
    if (to) M32(to) = address;
    finish(c, static_cast<uint32_t>(result), 3);
}

template <class Surface> struct PartListener : Listener {
    IUnknown *whole;
    PartListener(uint32_t callback, uint32_t context, IUnknown *whole) : Listener(callback, context, DESC2_SIZE), whole(whole) {}
    template <class Desc> static HRESULT CALLBACK part(Surface *found, Desc *desc, LPVOID to)
    {
        auto listener = static_cast<const PartListener *>(to);
        if (found) remember_part(listener->whole, found, desc->ddsCaps.dwCaps);
        return Listener::surface<Surface, Desc>(found, desc, static_cast<Listener *>(static_cast<PartListener *>(to)));
    }
};
// Listed is what the callback gets: versions 2 and 3 list the first version's surfaces.
template <class I, class Listed, class Desc> static void surface_EnumAttachedSurfaces(Cpu *c)
{
    PartListener<Listed> listener(argument(c, 2), argument(c, 1), surface_of<I>(c));
    finish(c, static_cast<uint32_t>(surface_of<I>(c)->EnumAttachedSurfaces(&listener, listener.callback ? PartListener<Listed>::template part<Desc> : nullptr)), 3);
}
template <class I, class Listed, class Desc> static void surface_EnumOverlayZOrders(Cpu *c)
{
    Listener listener(argument(c, 3), argument(c, 2), DESC2_SIZE);
    finish(c, static_cast<uint32_t>(surface_of<I>(c)->EnumOverlayZOrders(argument(c, 1), &listener, listener.callback ? Listener::surface<Listed, Desc> : nullptr)), 4);
}

template <class I> static void surface_BltBatch(Cpu *c)
{
    uint32_t from = argument(c, 1), count = argument(c, 2);
    HRESULT result = from ? DD_OK : DDERR_INVALIDPARAMS;
    for (uint32_t i = 0; from && i < count && result == DD_OK; ++i, from += 20) { // DDBLTBATCH: four addresses and the flags
        Argument<LPDDBLTFX> fx{M32(from + 16)};
        Argument<I *> source{M32(from + 4)};
        DDBLTBATCH one = {take<LPRECT>(M32(from)), reinterpret_cast<LPDIRECTDRAWSURFACE>(source.get()), take<LPRECT>(M32(from + 8)), M32(from + 12), fx.get()};
        result = surface_of<I>(c)->BltBatch(&one, 1, argument(c, 3));
        source.done();
    }
    finish(c, static_cast<uint32_t>(result), 4);
}
template <class I> static void surface_UpdateOverlay(Cpu *c) // the kit has no overlays, so it reads no effects
{
    Argument<I *> over{argument(c, 2)};
    HRESULT result = surface_of<I>(c)->UpdateOverlay(take<LPRECT>(argument(c, 1)), over.get(), take<LPRECT>(argument(c, 3)), argument(c, 4), nullptr);
    over.done();
    finish(c, static_cast<uint32_t>(result), 6);
}

// The DirectDraw object a surface was made by, as the version it was made with, which only the object can tell.
static uint32_t draw_number(IUnknown *draw)
{
    static const GUID *const versions[] = {&IID_IDirectDraw7, &IID_IDirectDraw4, &IID_IDirectDraw2, &IID_IDirectDraw};
    for (const GUID *version : versions) {
        void *same = nullptr;
        if (FAILED(draw->QueryInterface(*version, &same))) continue;
        static_cast<IUnknown *>(same)->Release();
        if (same == draw) return com_number(draw, com_iid_type(*version));
    }
    void *first = nullptr;
    if (FAILED(draw->QueryInterface(IID_IDirectDraw, &first))) return com_number(draw, "IUnknown");
    draw->Release();
    return com_number(static_cast<IUnknown *>(first), "IDirectDraw");
}
template <class I> static void surface_GetDDInterface(Cpu *c)
{
    uint32_t to = argument(c, 1);
    void *draw = nullptr;
    HRESULT result = surface_of<I>(c)->GetDDInterface(to ? &draw : nullptr);
    if (to) M32(to) = draw ? draw_number(static_cast<IUnknown *>(draw)) : 0;
    finish(c, static_cast<uint32_t>(result), 2);
}

template <class Desc> static size_t locked_size(const Desc &desc, const RECT *rect)
{
    size_t rows = rect ? static_cast<size_t>(rect->bottom - rect->top) : desc.dwHeight;
    size_t width = rect ? static_cast<size_t>(rect->right - rect->left) : desc.dwWidth;
    if (desc.dwFlags & DDSD_LINEARSIZE) { // blocks of 4 by 4: lPitch is the size of it all
        size_t whole = static_cast<uint32_t>(desc.lPitch), row = whole / std::max<size_t>(1, (desc.dwHeight + 3) / 4);
        return rect ? ((rows + 3) / 4 - 1) * row + (width + 3) / 4 * row / std::max<size_t>(1, (desc.dwWidth + 3) / 4) : whole;
    }
    size_t pitch = static_cast<size_t>(desc.lPitch), bits = desc.ddpfPixelFormat.dwRGBBitCount;
    return rows ? (rows - 1) * pitch + (bits ? width * bits / 8 : pitch) : 0;
}
template <class I, class Desc> static void surface_Lock(Cpu *c)
{
    I *surface = surface_of<I>(c);
    Argument<Desc *> desc{argument(c, 2)};
    auto rect = take<LPRECT>(argument(c, 1));
    HRESULT result = surface->Lock(rect, desc.get(), argument(c, 3), nullptr);
    desc.done();
    if (SUCCEEDED(result) && desc.value) {
        void *pixels = desc.desc.lpSurface;
        uint32_t address = in_guest(pixels) ? guest_address(pixels) : 0;
        if (!address && pixels) {
            size_t size = locked_size(desc.desc, rect);
            address = guest_copy(pixels, size);
            loans[surface].push_back({address, pixels, size, rect ? *rect : RECT{}});
        }
        M32(desc.value + DESC_PIXELS) = address;
    }
    finish(c, static_cast<uint32_t>(result), 5);
}

// The loan that is given back: found by its address, or in versions 4 and 7 by its rectangle. The program may do that
// through another version than it locked.
static bool take_loan(IUnknown *surface, uint32_t address, const RECT *rect, Loan *taken)
{
    if (loans.empty()) return false;
    auto found = loans.find(surface);
    for (IUnknown *version : com_versions(surface)) {
        if (found == loans.end()) found = loans.find(version);
    }
    if (found == loans.end()) {
        void *newest = nullptr;
        if (FAILED(surface->QueryInterface(IID_IDirectDrawSurface7, &newest))) return false;
        for (auto one = loans.begin(); one != loans.end() && found == loans.end(); ++one) {
            void *other = nullptr;
            if (FAILED(one->first->QueryInterface(IID_IDirectDrawSurface7, &other))) continue;
            static_cast<IUnknown *>(other)->Release();
            if (other == newest) found = one;
        }
        static_cast<IUnknown *>(newest)->Release();
        if (found == loans.end()) return false;
    }
    std::vector<Loan> &all = found->second;
    size_t which = 0;
    for (size_t i = 0; i < all.size(); ++i) {
        if (address ? all[i].guest == address : rect && !memcmp(&all[i].rect, rect, sizeof *rect)) which = i;
    }
    *taken = all[which];
    all.erase(all.begin() + static_cast<ptrdiff_t>(which));
    if (all.empty()) loans.erase(found);
    return true;
}
template <class I> static void surface_Unlock(Cpu *c)
{
    constexpr bool by_address = std::is_same_v<decltype(&I::Unlock), HRESULT (STDMETHODCALLTYPE I::*)(LPVOID)>;
    I *surface = surface_of<I>(c);
    uint32_t what = argument(c, 1);
    Loan loan;
    bool lent = take_loan(surface, by_address ? what : 0, by_address ? nullptr : take<LPRECT>(what), &loan);
    if (lent) {
        std::memcpy(loan.host, &M8(loan.guest), loan.size);
        guest_free(loan.guest);
    }
    HRESULT result;
    if constexpr (by_address) result = surface->Unlock(!what ? nullptr : lent ? loan.host : pointer(what));
    else result = surface->Unlock(take<LPRECT>(what));
    finish(c, static_cast<uint32_t>(result), 2);
}

// Calls that may show a picture, with which a program waits for the next one.
template <class I, auto Method> void surface_shows(Cpu *c)
{
    automatic_method<I, Method>(c);
    kit_pace_rest(SUCCEEDED(static_cast<HRESULT>(c->eax)));
}
#define SHOWS(I, name) {#I "::" #name, surface_shows<I, &I::name>}

#define SURFACE_METHODS(I, Listed, Desc, Caps) \
    {#I "::QueryInterface", com_query}, {#I "::AddRef", com_addref}, {#I "::Release", surface_Release}, \
    {#I "::AddAttachedSurface", surface_AddAttachedSurface<I>}, METHOD(I, AddOverlayDirtyRect), SHOWS(I, Blt), {#I "::BltBatch", surface_BltBatch<I>}, \
    SHOWS(I, BltFast), METHOD(I, DeleteAttachedSurface), {#I "::EnumAttachedSurfaces", surface_EnumAttachedSurfaces<I, Listed, Desc>}, \
    {#I "::EnumOverlayZOrders", surface_EnumOverlayZOrders<I, Listed, Desc>}, SHOWS(I, Flip), {#I "::GetAttachedSurface", surface_GetAttachedSurface<I, Caps>}, \
    METHOD(I, GetBltStatus), METHOD(I, GetCaps), METHOD(I, GetClipper), METHOD(I, GetColorKey), METHOD(I, GetDC), METHOD(I, GetFlipStatus), \
    METHOD(I, GetOverlayPosition), METHOD(I, GetPalette), METHOD(I, GetPixelFormat), METHOD(I, GetSurfaceDesc), METHOD(I, Initialize), METHOD(I, IsLost), \
    {#I "::Lock", surface_Lock<I, Desc>}, METHOD(I, ReleaseDC), METHOD(I, Restore), METHOD(I, SetClipper), METHOD(I, SetColorKey), \
    METHOD(I, SetOverlayPosition), METHOD(I, SetPalette), {#I "::Unlock", surface_Unlock<I>}, {#I "::UpdateOverlay", surface_UpdateOverlay<I>}, \
    METHOD(I, UpdateOverlayDisplay), METHOD(I, UpdateOverlayZOrder)
#define SURFACE_METHODS_2(I) {#I "::GetDDInterface", surface_GetDDInterface<I>}, METHOD(I, PageLock), METHOD(I, PageUnlock)
#define SURFACE_METHODS_4(I) \
    METHOD(I, SetSurfaceDesc), {#I "::SetPrivateData", set_private_data_ddraw<40>}, {#I "::GetPrivateData", get_private_data_ddraw<41>}, \
    METHOD(I, FreePrivateData), METHOD(I, GetUniquenessValue), METHOD(I, ChangeUniquenessValue)

// The methods of each interface must be here in their order: this is what its table is made from.
BRIDGE_TABLE(guest_bridge_ddraw_surface) {
    SURFACE_METHODS(IDirectDrawSurface, IDirectDrawSurface, DDSURFACEDESC, DDSCAPS),
    SURFACE_METHODS(IDirectDrawSurface2, IDirectDrawSurface, DDSURFACEDESC, DDSCAPS), SURFACE_METHODS_2(IDirectDrawSurface2),
    SURFACE_METHODS(IDirectDrawSurface3, IDirectDrawSurface, DDSURFACEDESC, DDSCAPS), SURFACE_METHODS_2(IDirectDrawSurface3),
    METHOD(IDirectDrawSurface3, SetSurfaceDesc),
    SURFACE_METHODS(IDirectDrawSurface4, IDirectDrawSurface4, DDSURFACEDESC2, DDSCAPS2), SURFACE_METHODS_2(IDirectDrawSurface4), SURFACE_METHODS_4(IDirectDrawSurface4),
    SURFACE_METHODS(IDirectDrawSurface7, IDirectDrawSurface7, DDSURFACEDESC2, DDSCAPS2), SURFACE_METHODS_2(IDirectDrawSurface7), SURFACE_METHODS_4(IDirectDrawSurface7),
    METHOD(IDirectDrawSurface7, SetPriority), METHOD(IDirectDrawSurface7, GetPriority), METHOD(IDirectDrawSurface7, SetLOD), METHOD(IDirectDrawSurface7, GetLOD),

    UNKNOWN(IDirectDrawGammaControl), METHOD(IDirectDrawGammaControl, GetGammaRamp), METHOD(IDirectDrawGammaControl, SetGammaRamp),
    UNKNOWN(IDirectDrawColorControl), METHOD(IDirectDrawColorControl, GetColorControls), METHOD(IDirectDrawColorControl, SetColorControls),
    {nullptr, nullptr},
};
