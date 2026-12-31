/* The versions of the DirectDraw interfaces. Each has its own table of methods in front of one shared object: a View is what
 * the program holds, and `of` the object. Every method here only turns the version's own structures into the shared ones. */
#ifndef KIT_DDRAW_VERSIONS_H
#define KIT_DDRAW_VERSIONS_H

#include "ddraw_kit.h"

/* The descriptions of all versions start the same way; the later one adds capabilities and a texture stage at the end. Inside,
 * DDSURFACEDESC2 is used for all. */
inline bool right_size(const DDSURFACEDESC *desc) { return desc && desc->dwSize == sizeof *desc; }
inline bool right_size(const DDSURFACEDESC2 *desc) { return desc && desc->dwSize == sizeof *desc; }
inline void read_desc(const void *from, DWORD size, DDSURFACEDESC2 *to)
{
    memset(to, 0, sizeof *to);
    memcpy(to, from, size < sizeof *to ? offsetof(DDSURFACEDESC2, ddsCaps) + sizeof(DDSCAPS) : sizeof *to);
    to->dwSize = sizeof *to;
}
inline void write_desc(const DDSURFACEDESC2 &from, void *to, DWORD size)
{
    if (size < sizeof from) memset(to, 0, size);
    memcpy(to, &from, size < sizeof from ? offsetof(DDSURFACEDESC2, ddsCaps) + sizeof(DDSCAPS) : sizeof from);
    memcpy(to, &size, sizeof size);
}
static_assert(offsetof(DDSURFACEDESC, ddsCaps) == offsetof(DDSURFACEDESC2, ddsCaps), "they start the same way");

inline DDSCAPS2 wide_caps(const DDSCAPS &caps) { DDSCAPS2 wide = {}; wide.dwCaps = caps.dwCaps; return wide; }
inline DDSCAPS2 wide_caps(const DDSCAPS2 &caps) { return caps; }
inline void give_caps(const DDSCAPS2 &caps, DDSCAPS *to) { to->dwCaps = caps.dwCaps; }
inline void give_caps(const DDSCAPS2 &caps, DDSCAPS2 *to) { *to = caps; }

/* MADE is the version of the surfaces that this version of DirectDraw makes and that callbacks get. */
template <int V> struct Version;
template <> struct Version<1> {
    typedef IDirectDraw Draw;
    typedef IDirectDrawSurface Surface;
    typedef DDSURFACEDESC Desc;
    typedef DDSCAPS Caps;
    typedef LPDDENUMMODESCALLBACK Modes;
    typedef LPDDENUMSURFACESCALLBACK Surfaces;
    typedef LPVOID UnlockArgument;
    enum { MADE = 1 };
};
template <> struct Version<2> : Version<1> {
    typedef IDirectDraw2 Draw;
    typedef IDirectDrawSurface2 Surface;
};
template <> struct Version<3> : Version<1> {
    typedef IDirectDrawSurface3 Surface;
};
template <> struct Version<4> {
    typedef IDirectDraw4 Draw;
    typedef IDirectDrawSurface4 Surface;
    typedef DDSURFACEDESC2 Desc;
    typedef DDSCAPS2 Caps;
    typedef LPDDENUMMODESCALLBACK2 Modes;
    typedef LPDDENUMSURFACESCALLBACK2 Surfaces;
    typedef LPRECT UnlockArgument;
    enum { MADE = 4 };
};
template <> struct Version<7> : Version<4> {
    typedef IDirectDraw7 Draw;
    typedef IDirectDrawSurface7 Surface;
    typedef LPDDENUMSURFACESCALLBACK7 Surfaces;
    enum { MADE = 7 };
};

/* The same layout for every version, so `of` is found even behind a pointer that was cast to another one. */
template <class Interface, class Object> class View : public Interface {
  public:
    explicit View(Object *object) : of(object) {}
    Object *const of;

    STDMETHODIMP QueryInterface(REFIID iid, void **out) { return of->query(iid, out); }
    STDMETHODIMP_(ULONG) AddRef() { return of->add_ref(); }
    STDMETHODIMP_(ULONG) Release() { return of->release(); }
};
template <class Interface> Surface *surface_of(Interface *surface)
{
    return surface ? static_cast<View<Interface, Surface> *>(surface)->of : NULL;
}

/* Methods without `override`: not every version has all of them. */
template <int V> class SurfaceView final : public View<typename Version<V>::Surface, Surface> {
    typedef Version<V> Its;
    typedef typename Its::Surface Same;
    typedef typename Its::Desc Desc;
    typedef typename Its::Caps Caps;
    typedef typename Its::Surfaces Surfaces;
    typedef typename Version<Its::MADE>::Surface Told;

  public:
    explicit SurfaceView(Surface *surface) : View<Same, Surface>(surface) {}

    STDMETHODIMP AddAttachedSurface(Same *surface) { return this->of->attach(surface_of(surface), V); }
    STDMETHODIMP AddOverlayDirtyRect(LPRECT) { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP Blt(LPRECT dest, Same *source, LPRECT src, DWORD flags, LPDDBLTFX fx)
    {
        return this->of->blt(dest, surface_of(source), src, flags, fx);
    }
    STDMETHODIMP BltBatch(LPDDBLTBATCH batch, DWORD count, DWORD) { return this->of->blt_batch(batch, count); }
    STDMETHODIMP BltFast(DWORD x, DWORD y, Same *source, LPRECT src, DWORD flags)
    {
        return this->of->blt_fast(x, y, surface_of(source), src, flags);
    }
    STDMETHODIMP DeleteAttachedSurface(DWORD flags, Same *surface) { return this->of->detach(flags, surface_of(surface)); }
    STDMETHODIMP EnumAttachedSurfaces(LPVOID context, Surfaces callback)
    {
        return callback ? this->of->enum_attached(V, telling(callback, context)) : DDERR_INVALIDPARAMS;
    }
    STDMETHODIMP EnumOverlayZOrders(DWORD, LPVOID, Surfaces) { return DDERR_NOOVERLAYHW; }
    STDMETHODIMP Flip(Same *target, DWORD) { return this->of->flip(surface_of(target)); }
    STDMETHODIMP GetAttachedSurface(Caps *caps, Same **attached)
    {
        if (!caps || !attached) return DDERR_INVALIDPARAMS;
        Surface *found = this->of->find_attached(wide_caps(*caps));
        *attached = found ? static_cast<Same *>(found->view(V)) : NULL;
        if (!found) return DDERR_NOTFOUND;
        found->add_ref();
        return DD_OK;
    }
    STDMETHODIMP GetBltStatus(DWORD) { return DD_OK; }
    STDMETHODIMP GetCaps(Caps *caps)
    {
        if (!caps) return DDERR_INVALIDPARAMS;
        give_caps(this->of->caps(), caps);
        return DD_OK;
    }
    STDMETHODIMP GetClipper(LPDIRECTDRAWCLIPPER *clipper) { return this->of->get_clipper(clipper); }
    STDMETHODIMP GetColorKey(DWORD flags, LPDDCOLORKEY key) { return this->of->get_color_key(flags, key); }
    STDMETHODIMP GetDC(HDC *dc) { return this->of->get_dc(dc); }
    STDMETHODIMP GetFlipStatus(DWORD) { return DD_OK; }
    STDMETHODIMP GetOverlayPosition(LPLONG, LPLONG) { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP GetPalette(LPDIRECTDRAWPALETTE *palette) { return this->of->get_palette(palette); }
    STDMETHODIMP GetPixelFormat(LPDDPIXELFORMAT format) { return this->of->get_pixel_format(format); }
    STDMETHODIMP GetSurfaceDesc(Desc *desc)
    {
        if (!right_size(desc)) return DDERR_INVALIDPARAMS;
        DDSURFACEDESC2 full;
        this->of->describe(&full, V);
        write_desc(full, desc, desc->dwSize);
        return DD_OK;
    }
    STDMETHODIMP Initialize(LPDIRECTDRAW, Desc *) { return DDERR_ALREADYINITIALIZED; }
    STDMETHODIMP IsLost() { return this->of->ready() ? DD_OK : DDERR_SURFACELOST; }
    STDMETHODIMP Lock(LPRECT rect, Desc *desc, DWORD, HANDLE)
    {
        if (!right_size(desc)) return DDERR_INVALIDPARAMS;
        DDSURFACEDESC2 full;
        HRESULT result = this->of->lock(rect, &full, V);
        if (result == DD_OK) write_desc(full, desc, desc->dwSize);
        return result;
    }
    STDMETHODIMP ReleaseDC(HDC dc) { return this->of->release_dc(dc); }
    STDMETHODIMP Restore() { return this->of->ready() ? DD_OK : DDERR_IMPLICITLYCREATED; }
    STDMETHODIMP SetClipper(LPDIRECTDRAWCLIPPER clipper) { return this->of->set_clipper(clipper); }
    STDMETHODIMP SetColorKey(DWORD flags, LPDDCOLORKEY key) { return this->of->set_color_key(flags, key); }
    STDMETHODIMP SetOverlayPosition(LONG, LONG) { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP SetPalette(LPDIRECTDRAWPALETTE palette) { return this->of->set_palette(palette); }
    STDMETHODIMP Unlock(typename Its::UnlockArgument where) { return this->of->unlock(where); }
    STDMETHODIMP UpdateOverlay(LPRECT, Same *, LPRECT, DWORD, LPDDOVERLAYFX) { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP UpdateOverlayDisplay(DWORD) { return DDERR_NOTAOVERLAYSURFACE; }
    STDMETHODIMP UpdateOverlayZOrder(DWORD, Same *) { return DDERR_NOTAOVERLAYSURFACE; }
    /* From version 2. */
    STDMETHODIMP GetDDInterface(LPVOID *draw) { return this->of->get_draw(draw); }
    STDMETHODIMP PageLock(DWORD) { return DD_OK; }
    STDMETHODIMP PageUnlock(DWORD) { return DD_OK; }
    /* From version 3. */
    STDMETHODIMP SetSurfaceDesc(Desc *desc, DWORD flags)
    {
        if (!right_size(desc) || flags) return DDERR_INVALIDPARAMS;
        DDSURFACEDESC2 full;
        read_desc(desc, desc->dwSize, &full);
        return this->of->set_desc(full);
    }
    /* From version 4. */
    STDMETHODIMP SetPrivateData(REFGUID tag, LPVOID data, DWORD bytes, DWORD flags)
    {
        return this->of->set_private(tag, data, bytes, flags);
    }
    STDMETHODIMP GetPrivateData(REFGUID tag, LPVOID data, LPDWORD bytes) { return this->of->get_private(tag, data, bytes); }
    STDMETHODIMP FreePrivateData(REFGUID tag) { return this->of->free_private(tag); }
    STDMETHODIMP GetUniquenessValue(LPDWORD value) { return this->of->get_uniqueness(value); }
    STDMETHODIMP ChangeUniquenessValue() { return this->of->touch(); }
    /* Version 7. */
    STDMETHODIMP SetPriority(DWORD priority) { return this->of->set_managed(&Managed::priority, priority); }
    STDMETHODIMP GetPriority(LPDWORD priority) { return this->of->get_managed(&Managed::priority, priority); }
    STDMETHODIMP SetLOD(DWORD level) { return this->of->set_managed(&Managed::lod, level); }
    STDMETHODIMP GetLOD(LPDWORD level) { return this->of->get_managed(&Managed::lod, level); }

    static SurfaceListener telling(Surfaces callback, LPVOID context)
    {
        return [=](Surface *found, const DDSURFACEDESC2 &from) {
            Desc desc;
            write_desc(from, &desc, sizeof desc);
            return callback(found ? static_cast<Told *>(found->view(Its::MADE)) : NULL, &desc, context) != DDENUMRET_CANCEL;
        };
    }
};

template <int V> class DrawView final : public View<typename Version<V>::Draw, DirectDraw> {
    typedef Version<V> Its;
    typedef typename Its::Desc Desc;
    typedef typename Version<Its::MADE>::Surface Made;

  public:
    explicit DrawView(DirectDraw *draw) : View<typename Its::Draw, DirectDraw>(draw) {}

    STDMETHODIMP Compact() { return DD_OK; }
    STDMETHODIMP CreateClipper(DWORD, LPDIRECTDRAWCLIPPER *clipper, IUnknown *outer) { return make_clipper(clipper, outer); }
    STDMETHODIMP CreatePalette(DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE *palette, IUnknown *outer)
    {
        return make_palette(flags, entries, palette, outer);
    }
    STDMETHODIMP CreateSurface(Desc *desc, Made **surface, IUnknown *outer)
    {
        if (!surface) return DDERR_INVALIDPARAMS;
        *surface = NULL;
        if (outer) return CLASS_E_NOAGGREGATION;
        if (!right_size(desc)) return DDERR_INVALIDPARAMS;
        DDSURFACEDESC2 full;
        read_desc(desc, desc->dwSize, &full);
        Surface *made = NULL;
        HRESULT result = this->of->create_surface(full, V, &made);
        if (result == DD_OK) *surface = static_cast<Made *>(made->view(Its::MADE));
        return result;
    }
    STDMETHODIMP DuplicateSurface(Made *from, Made **surface)
    {
        if (!from || !surface) return DDERR_INVALIDPARAMS;
        *surface = NULL;
        Surface *made = NULL;
        const HRESULT result = this->of->duplicate_surface(surface_of_any(from), V, &made);
        if (result == DD_OK) *surface = static_cast<Made *>(made->view(Its::MADE));
        return result;
    }
    STDMETHODIMP EnumDisplayModes(DWORD, Desc *wanted, LPVOID context, typename Its::Modes callback)
    {
        if (!callback) return DDERR_INVALIDPARAMS;
        DDSURFACEDESC2 full;
        if (wanted) read_desc(wanted, sizeof *wanted, &full);
        this->of->enum_modes(wanted ? &full : NULL, [=](const DDSURFACEDESC2 &from) {
            Desc desc;
            write_desc(from, &desc, sizeof desc);
            return callback(&desc, context) != DDENUMRET_CANCEL;
        });
        return DD_OK;
    }
    STDMETHODIMP EnumSurfaces(DWORD flags, Desc *wanted, LPVOID context, typename Its::Surfaces callback)
    {
        if (!callback || (wanted && !right_size(wanted))) return DDERR_INVALIDPARAMS;
        DDSURFACEDESC2 full;
        if (wanted) read_desc(wanted, wanted->dwSize, &full);
        return this->of->enum_surfaces(flags, wanted ? &full : NULL, V, SurfaceView<Its::MADE>::telling(callback, context));
    }
    STDMETHODIMP FlipToGDISurface() { return DD_OK; } /* message boxes and dialogs show over any buffer */
    STDMETHODIMP GetCaps(LPDDCAPS driver, LPDDCAPS hel) { return this->of->get_caps(driver, hel); }
    STDMETHODIMP GetDisplayMode(Desc *desc)
    {
        if (!right_size(desc)) return DDERR_INVALIDPARAMS;
        DDSURFACEDESC2 full;
        this->of->get_mode(&full);
        write_desc(full, desc, desc->dwSize);
        return DD_OK;
    }
    STDMETHODIMP GetFourCCCodes(LPDWORD count, LPDWORD codes) { return this->of->get_codes(count, codes); }
    STDMETHODIMP GetGDISurface(Made **surface)
    {
        if (!surface) return DDERR_INVALIDPARAMS;
        *surface = NULL;
        Surface *found = this->of->gdi_surface();
        if (!found) return DDERR_NOTFOUND;
        found->add_ref();
        *surface = static_cast<Made *>(found->view(Its::MADE));
        return DD_OK;
    }
    STDMETHODIMP GetMonitorFrequency(LPDWORD frequency)
    {
        if (!frequency) return DDERR_INVALIDPARAMS;
        *frequency = 60;
        return DD_OK;
    }
    STDMETHODIMP GetScanLine(LPDWORD line) { return this->of->get_scan_line(line); }
    STDMETHODIMP GetVerticalBlankStatus(LPBOOL in_blank) { return this->of->get_blank(in_blank); }
    STDMETHODIMP Initialize(GUID *) { return DDERR_ALREADYINITIALIZED; }
    STDMETHODIMP RestoreDisplayMode() { return this->of->restore_mode(); }
    STDMETHODIMP SetCooperativeLevel(HWND hwnd, DWORD flags) { return this->of->set_level(hwnd, flags); }
    STDMETHODIMP SetDisplayMode(DWORD width, DWORD height, DWORD bpp) { return this->of->set_mode(width, height, bpp); }
    STDMETHODIMP SetDisplayMode(DWORD width, DWORD height, DWORD bpp, DWORD, DWORD) { return this->of->set_mode(width, height, bpp); }
    STDMETHODIMP WaitForVerticalBlank(DWORD flags, HANDLE) { return this->of->wait_blank(flags); }
    /* From version 2. */
    STDMETHODIMP GetAvailableVidMem(typename Its::Caps *, LPDWORD total, LPDWORD available)
    {
        return this->of->get_memory(total, available);
    }
    /* From version 4. */
    STDMETHODIMP GetSurfaceFromDC(HDC dc, Made **surface)
    {
        if (!surface) return DDERR_INVALIDPARAMS;
        Surface *found = this->of->surface_with(dc);
        *surface = found ? static_cast<Made *>(found->view(Its::MADE)) : NULL;
        if (!found) return DDERR_NOTFOUND;
        found->add_ref();
        return DD_OK;
    }
    STDMETHODIMP RestoreAllSurfaces() { return DD_OK; }
    STDMETHODIMP TestCooperativeLevel() { return DD_OK; }
    STDMETHODIMP GetDeviceIdentifier(LPDDDEVICEIDENTIFIER identifier, DWORD) { return identify(identifier); }
    STDMETHODIMP GetDeviceIdentifier(LPDDDEVICEIDENTIFIER2 identifier, DWORD) { return identify(identifier); }
    /* Version 7. No mode needs a test here. */
    STDMETHODIMP StartModeTest(LPSIZE, DWORD, DWORD) { return DDERR_UNSUPPORTED; }
    STDMETHODIMP EvaluateMode(DWORD, DWORD *) { return DDERR_UNSUPPORTED; }

  private:
    template <class Identifier> static HRESULT identify(Identifier *to)
    {
        if (!to) return DDERR_INVALIDPARAMS;
        static const GUID own = {0x7b1d6a52, 0x3f0e, 0x4c1b, {0x9a, 0x44, 0x5e, 0x12, 0xc8, 0x07, 0x6d, 0x31}};
        memset(to, 0, sizeof *to);
        strcpy(to->szDriver, "display");
        strcpy(to->szDescription, "Primary Display Driver");
        to->guidDeviceIdentifier = own;
        return DD_OK;
    }
};

/* The gamma ramp of the primary surface. */
class GammaView final : public View<IDirectDrawGammaControl, Surface> {
  public:
    explicit GammaView(Surface *surface) : View(surface) {}
    STDMETHODIMP GetGammaRamp(DWORD flags, LPDDGAMMARAMP ramp);
    STDMETHODIMP SetGammaRamp(DWORD flags, LPDDGAMMARAMP ramp);
};

#endif
