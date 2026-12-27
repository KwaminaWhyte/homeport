#include "ddraw_kit.h"

#include <algorithm>

Palette::Palette(DWORD caps, const PALETTEENTRY *entries) : caps_(caps)
{
    memcpy(colors, entries, sizeof colors);
    if (caps_ & DDPCAPS_ALLOW256) return;
    /* Windows keeps the first and last entries black and white unless the program asks for all 256. */
    colors[0] = {0, 0, 0, 0};
    colors[255] = {255, 255, 255, 0};
}

HRESULT STDMETHODCALLTYPE Palette::GetCaps(LPDWORD caps)
{
    if (!caps) return DDERR_INVALIDPARAMS;
    *caps = caps_;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Palette::GetEntries(DWORD, DWORD start, DWORD count, LPPALETTEENTRY entries)
{
    if (!entries || start > 256 || count > 256 - start) return DDERR_INVALIDPARAMS;
    memcpy(entries, colors + start, count * sizeof *entries);
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Palette::SetEntries(DWORD, DWORD start, DWORD count, LPPALETTEENTRY entries)
{
    if (!entries || start > 256 || count > 256 - start) return DDERR_INVALIDPARAMS;
    for (DWORD i = 0; i < count; ++i) {
        DWORD at = start + i;
        if ((at == 0 || at == 255) && !(caps_ & DDPCAPS_ALLOW256)) continue;
        colors[at] = entries[i];
    }
    if (display.primary && display.primary->uses(this)) display_changed({0, 0, display.width, display.height});
    return DD_OK;
}

bool Clipper::rects(std::vector<RECT> *out) const
{
    RECT client;
    if (hwnd_ && GetClientRect(hwnd_, &client)) out->push_back(client);
    else *out = list_;
    return hwnd_ || !list_.empty();
}

HRESULT STDMETHODCALLTYPE Clipper::GetHWnd(HWND *hwnd)
{
    if (!hwnd) return DDERR_INVALIDPARAMS;
    *hwnd = hwnd_;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Clipper::SetHWnd(DWORD, HWND hwnd)
{
    hwnd_ = hwnd;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Clipper::IsClipListChanged(BOOL *changed)
{
    if (!changed) return DDERR_INVALIDPARAMS;
    *changed = FALSE;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Clipper::SetClipList(LPRGNDATA list, DWORD)
{
    if (hwnd_) return DDERR_CLIPPERISUSINGHWND;
    list_.clear();
    if (!list) return DD_OK;
    list_.resize(list->rdh.nCount);
    memcpy(list_.data(), list->Buffer, list_.size() * sizeof(RECT));
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Clipper::GetClipList(LPRECT rect, LPRGNDATA list, LPDWORD size)
{
    std::vector<RECT> all, inside;
    if (!size) return DDERR_INVALIDPARAMS;
    if (!rects(&all)) return DDERR_NOCLIPLIST;
    for (RECT area : all) {
        if (!rect || IntersectRect(&area, &area, rect)) inside.push_back(area);
    }
    DWORD needed = (DWORD)(sizeof(RGNDATAHEADER) + inside.size() * sizeof(RECT)), given = *size;
    *size = needed;
    if (!list) return DD_OK;
    if (given < needed) return DDERR_REGIONTOOSMALL;
    memset(&list->rdh, 0, sizeof list->rdh);
    list->rdh.dwSize = sizeof list->rdh;
    list->rdh.iType = RDH_RECTANGLES;
    list->rdh.nCount = (DWORD)inside.size();
    list->rdh.nRgnSize = (DWORD)(inside.size() * sizeof(RECT));
    for (const RECT &area : inside) UnionRect(&list->rdh.rcBound, &list->rdh.rcBound, &area);
    memcpy(list->Buffer, inside.data(), inside.size() * sizeof(RECT));
    return DD_OK;
}

static const struct { LONG width, height; } modes[] = {{320, 200},  {320, 240},  {400, 300},  {512, 384},
                                                      {640, 400},  {640, 480},  {800, 600},  {1024, 768},
                                                      {1152, 864}, {1280, 960}, {1280, 1024}, {1600, 1200}};
static const DWORD depths[] = {8, 16, 24, 32};

class DirectDraw final : public Counted<IDirectDraw> {
  public:
    ~DirectDraw() override
    {
        const std::vector<Surface *> all = owned_surfaces;
        for (Surface *surface : all) {
            if (surface->owner() == this) surface->belong_to(NULL);
        }
        RestoreDisplayMode();
        if (display.primary) display.primary = NULL; /* a surface the program still holds stays valid */
        if (display.exclusive) kit_display_close();
        display.exclusive = false;
        display.hwnd = NULL;
    }
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        bool known = iid == IID_IDirectDraw || iid == IID_IDirectDraw2 || iid == IID_IDirectDraw7;
        return query_known(iid, out, known);
    }
    STDMETHODIMP Compact() override { return DD_OK; }
    STDMETHODIMP CreateClipper(DWORD, LPDIRECTDRAWCLIPPER *clipper, IUnknown *outer) override
    {
        if (!clipper) return DDERR_INVALIDPARAMS;
        if (outer) return CLASS_E_NOAGGREGATION;
        *clipper = new Clipper;
        return DD_OK;
    }
    STDMETHODIMP CreatePalette(DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE *palette, IUnknown *outer) override
    {
        if (!entries || !palette) return DDERR_INVALIDPARAMS;
        if (outer) return CLASS_E_NOAGGREGATION;
        if (!(flags & DDPCAPS_8BIT)) return DDERR_UNSUPPORTED;
        *palette = new Palette(flags, entries);
        return DD_OK;
    }
    STDMETHODIMP CreateSurface(LPDDSURFACEDESC desc, LPDIRECTDRAWSURFACE *surface, IUnknown *outer) override;
    STDMETHODIMP DuplicateSurface(LPDIRECTDRAWSURFACE, LPDIRECTDRAWSURFACE *) override { return DDERR_CANTDUPLICATE; }
    STDMETHODIMP EnumDisplayModes(DWORD flags, LPDDSURFACEDESC desc, LPVOID context, LPDDENUMMODESCALLBACK callback) override;
    STDMETHODIMP EnumSurfaces(DWORD flags, LPDDSURFACEDESC desc, LPVOID context, LPDDENUMSURFACESCALLBACK callback) override;
    STDMETHODIMP FlipToGDISurface() override { return DD_OK; } /* message boxes and dialogs show over any buffer */
    STDMETHODIMP GetCaps(LPDDCAPS driver, LPDDCAPS hel) override;
    STDMETHODIMP GetDisplayMode(LPDDSURFACEDESC desc) override;
    STDMETHODIMP GetFourCCCodes(LPDWORD count, LPDWORD) override
    {
        if (!count) return DDERR_INVALIDPARAMS;
        *count = 0;
        return DD_OK;
    }
    STDMETHODIMP GetGDISurface(LPDIRECTDRAWSURFACE *surface) override
    {
        if (!surface) return DDERR_INVALIDPARAMS;
        *surface = display.primary;
        if (!display.primary) return DDERR_NOTFOUND;
        display.primary->AddRef();
        return DD_OK;
    }
    STDMETHODIMP GetMonitorFrequency(LPDWORD frequency) override
    {
        if (!frequency) return DDERR_INVALIDPARAMS;
        *frequency = 60;
        return DD_OK;
    }
    STDMETHODIMP GetScanLine(LPDWORD line) override
    {
        if (!line) return DDERR_INVALIDPARAMS;
        *line = display_scan_line();
        return *line >= (DWORD)display.height ? DDERR_VERTICALBLANKINPROGRESS : DD_OK;
    }
    STDMETHODIMP GetVerticalBlankStatus(LPBOOL in_blank) override
    {
        if (!in_blank) return DDERR_INVALIDPARAMS;
        *in_blank = display_scan_line() >= (DWORD)display.height;
        return DD_OK;
    }
    STDMETHODIMP Initialize(GUID *) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHODIMP RestoreDisplayMode() override
    {
        if (!mode_set_) return DD_OK;
        mode_set_ = false;
        display_reset();
        return DD_OK;
    }
    STDMETHODIMP SetCooperativeLevel(HWND hwnd, DWORD flags) override;
    STDMETHODIMP SetDisplayMode(DWORD width, DWORD height, DWORD bpp) override;
    STDMETHODIMP WaitForVerticalBlank(DWORD flags, HANDLE) override
    {
        if (flags == DDWAITVB_BLOCKBEGINEVENT) return DDERR_UNSUPPORTED;
        display_wait_frame();
        return DD_OK;
    }

  private:
    HRESULT make_surface(const DDSURFACEDESC *desc, Surface **out);
    bool level_set_ = false, mode_set_ = false;
};

HRESULT STDMETHODCALLTYPE DirectDraw::SetCooperativeLevel(HWND hwnd, DWORD flags)
{
    bool exclusive = (flags & DDSCL_EXCLUSIVE) != 0;
    if (!(flags & (DDSCL_EXCLUSIVE | DDSCL_NORMAL)) || (exclusive && !(flags & DDSCL_FULLSCREEN))) return DDERR_INVALIDPARAMS;
    if (exclusive && !IsWindow(hwnd)) return DDERR_INVALIDPARAMS;
    if (display.exclusive && !exclusive) kit_display_close();
    display.hwnd = hwnd;
    display.exclusive = exclusive;
    if (exclusive && mode_set_) display_open();
    level_set_ = true;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE DirectDraw::SetDisplayMode(DWORD width, DWORD height, DWORD bpp)
{
    if (!level_set_) return DDERR_NOCOOPERATIVELEVELSET;
    if (!display.exclusive) return DDERR_NOEXCLUSIVEMODE;
    bool size = false, depth = false;
    for (const auto &mode : modes) size |= mode.width == (LONG)width && mode.height == (LONG)height;
    for (DWORD bits : depths) depth |= bits == bpp;
    if (!size || !depth) return DDERR_INVALIDMODE;
    display.width = (LONG)width, display.height = (LONG)height, display.bits = bpp;
    mode_set_ = true;
    display_open();
    return DD_OK;
}

/* A surface that is not shown yet, even when it is a primary one. */
HRESULT DirectDraw::make_surface(const DDSURFACEDESC *desc, Surface **out)
{
    if (!desc || desc->dwSize != sizeof *desc || !(desc->dwFlags & DDSD_CAPS)) return DDERR_INVALIDPARAMS;
    if (!level_set_) return DDERR_NOCOOPERATIVELEVELSET;
    DWORD caps = desc->ddsCaps.dwCaps;
    if (caps & DDSCAPS_OVERLAY) return DDERR_NOOVERLAYHW;
    if (caps & DDSCAPS_ZBUFFER) return DDERR_NOZBUFFERHW;
    if (caps & DDSCAPS_ALPHA) return DDERR_NOALPHAHW;
    DWORD buffers = desc->dwFlags & DDSD_BACKBUFFERCOUNT ? desc->dwBackBufferCount : 0;
    if (buffers && !(caps & DDSCAPS_FLIP && caps & DDSCAPS_COMPLEX)) return DDERR_INVALIDCAPS;
    if (caps & DDSCAPS_FLIP && !buffers) return DDERR_INVALIDCAPS;
    if (buffers > 8) return DDERR_OUTOFVIDEOMEMORY;

    PixelFormat format = format_of_depth(display.bits);
    LONG width = display.width, height = display.height;
    bool primary = (caps & DDSCAPS_PRIMARYSURFACE) != 0;
    if (primary) {
        if (display.primary) return DDERR_PRIMARYSURFACEALREADYEXISTS;
        if (desc->dwFlags & (DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT)) return DDERR_INVALIDPARAMS;
        if (buffers && !display.exclusive) return DDERR_NOEXCLUSIVEMODE;
        caps |= DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY | (buffers ? (DWORD)DDSCAPS_FRONTBUFFER : 0);
    } else {
        if (!(desc->dwFlags & DDSD_WIDTH) || !(desc->dwFlags & DDSD_HEIGHT)) return DDERR_INVALIDPARAMS;
        width = (LONG)desc->dwWidth, height = (LONG)desc->dwHeight;
        if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return DDERR_INVALIDPARAMS;
        if (desc->dwFlags & DDSD_PIXELFORMAT && !format_from(&desc->ddpfPixelFormat, &format)) return DDERR_INVALIDPIXELFORMAT;
        if (!(caps & (DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY))) caps |= DDSCAPS_VIDEOMEMORY;
        if (buffers) caps |= DDSCAPS_FRONTBUFFER;
    }
    Surface *made = new Surface(width, height, format, caps);
    for (DWORD i = 0; i < buffers && made->ready(); ++i) {
        DWORD own = (caps & ~(DWORD)(DDSCAPS_FRONTBUFFER | DDSCAPS_PRIMARYSURFACE | DDSCAPS_VISIBLE)) | (i ? 0 : DDSCAPS_BACKBUFFER);
        Surface *buffer = new Surface(width, height, format, own);
        made->add_back_buffer(buffer);
        if (!buffer->ready()) {
            made->Release();
            return DDERR_OUTOFMEMORY;
        }
    }
    if (!made->ready()) {
        made->Release();
        return DDERR_OUTOFMEMORY;
    }
    DDCOLORKEY source = desc->ddckCKSrcBlt, destination = desc->ddckCKDestBlt;
    if (desc->dwFlags & DDSD_CKSRCBLT) made->SetColorKey(DDCKEY_SRCBLT, &source);
    if (desc->dwFlags & DDSD_CKDESTBLT) made->SetColorKey(DDCKEY_DESTBLT, &destination);
    *out = made;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE DirectDraw::CreateSurface(LPDDSURFACEDESC desc, LPDIRECTDRAWSURFACE *surface, IUnknown *outer)
{
    if (!surface) return DDERR_INVALIDPARAMS;
    *surface = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    Surface *made = NULL;
    HRESULT result = make_surface(desc, &made);
    if (result != DD_OK) return result;
    made->belong_to(this);
    if (desc->ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE) {
        display.primary = made;
        if (display.exclusive) display_open();
    }
    *surface = made;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE DirectDraw::GetDisplayMode(LPDDSURFACEDESC desc)
{
    if (!desc || desc->dwSize != sizeof *desc) return DDERR_INVALIDPARAMS;
    memset(desc, 0, sizeof *desc);
    desc->dwSize = sizeof *desc;
    desc->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
    desc->dwWidth = (DWORD)display.width;
    desc->dwHeight = (DWORD)display.height;
    desc->lPitch = display.width * (LONG)(display.bits / 8);
    desc->dwRefreshRate = 60;
    describe_format(format_of_depth(display.bits), &desc->ddpfPixelFormat);
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE DirectDraw::EnumDisplayModes(DWORD, LPDDSURFACEDESC wanted, LPVOID context, LPDDENUMMODESCALLBACK callback)
{
    if (!callback) return DDERR_INVALIDPARAMS;
    for (DWORD bits : depths) {
        for (const auto &mode : modes) {
            DDSURFACEDESC desc = {};
            desc.dwSize = sizeof desc;
            desc.dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
            desc.dwWidth = (DWORD)mode.width;
            desc.dwHeight = (DWORD)mode.height;
            desc.lPitch = mode.width * (LONG)(bits / 8);
            describe_format(format_of_depth(bits), &desc.ddpfPixelFormat);
            if (wanted && wanted->dwFlags & DDSD_WIDTH && wanted->dwWidth != desc.dwWidth) continue;
            if (wanted && wanted->dwFlags & DDSD_HEIGHT && wanted->dwHeight != desc.dwHeight) continue;
            if (wanted && wanted->dwFlags & DDSD_PIXELFORMAT && wanted->ddpfPixelFormat.dwRGBBitCount != bits) continue;
            if (callback(&desc, context) == DDENUMRET_CANCEL) return DD_OK;
        }
    }
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE DirectDraw::EnumSurfaces(DWORD flags, LPDDSURFACEDESC wanted, LPVOID context, LPDDENUMSURFACESCALLBACK callback)
{
    const DWORD search = flags & (DDENUMSURFACES_CANBECREATED | DDENUMSURFACES_DOESEXIST), match = flags & ~search;
    if (!callback || (wanted && wanted->dwSize != sizeof *wanted)) return DDERR_INVALIDPARAMS;
    if (match != DDENUMSURFACES_ALL && (!wanted || (match != DDENUMSURFACES_MATCH && match != DDENUMSURFACES_NOMATCH))) return DDERR_INVALIDPARAMS;
    if (search == DDENUMSURFACES_CANBECREATED) { /* described without a surface: the one made to find out goes again */
        if (match != DDENUMSURFACES_MATCH) return DDERR_INVALIDPARAMS;
        Surface *trial = NULL;
        if (make_surface(wanted, &trial) != DD_OK) return DD_OK;
        DDSURFACEDESC desc;
        trial->describe(&desc);
        trial->Release();
        callback(NULL, &desc, context);
        return DD_OK;
    }
    if (search != DDENUMSURFACES_DOESEXIST) return DDERR_INVALIDPARAMS;
    const std::vector<Surface *> all = owned_surfaces; /* the callback may release surfaces, and make new ones */
    for (Surface *surface : all) {
        if (std::find(owned_surfaces.begin(), owned_surfaces.end(), surface) == owned_surfaces.end() || surface->owner() != this) continue;
        if (match != DDENUMSURFACES_ALL && surface->matches(*wanted) != (match == DDENUMSURFACES_MATCH)) continue;
        DDSURFACEDESC desc;
        surface->describe(&desc);
        surface->AddRef(); /* the callback's to release */
        if (callback(surface, &desc, context) == DDENUMRET_CANCEL) break;
    }
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE DirectDraw::GetCaps(LPDDCAPS driver, LPDDCAPS hel)
{
    if (!driver && !hel) return DDERR_INVALIDPARAMS;
    for (LPDDCAPS caps : {driver, hel}) {
        if (!caps) continue;
        DWORD size = caps->dwSize;
        DDCAPS all = {};
        all.dwSize = size;
        all.dwCaps = DDCAPS_GDI | DDCAPS_BLT | DDCAPS_BLTSTRETCH | DDCAPS_BLTCOLORFILL | DDCAPS_COLORKEY | DDCAPS_PALETTE;
        all.dwCKeyCaps = DDCKEYCAPS_SRCBLT | DDCKEYCAPS_DESTBLT;
        all.dwPalCaps = DDPCAPS_8BIT | DDPCAPS_PRIMARYSURFACE | DDPCAPS_ALLOW256;
        all.dwVidMemTotal = all.dwVidMemFree = 64u << 20;
        all.ddsCaps.dwCaps = DDSCAPS_BACKBUFFER | DDSCAPS_COMPLEX | DDSCAPS_FLIP | DDSCAPS_FRONTBUFFER | DDSCAPS_OFFSCREENPLAIN |
                             DDSCAPS_PALETTE | DDSCAPS_PRIMARYSURFACE | DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY;
        memcpy(caps, &all, size < sizeof all ? size : sizeof all);
    }
    return DD_OK;
}

HRESULT WINAPI DirectDrawCreate(GUID *guid, LPDIRECTDRAW *out, IUnknown *outer)
{
    if (!out) return DDERR_INVALIDPARAMS;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    /* The two small values ask for the emulated or the hardware driver; there is one driver here. */
    if (guid && (ULONG_PTR)guid != DDCREATE_EMULATIONONLY && (ULONG_PTR)guid != DDCREATE_HARDWAREONLY)
        return DDERR_INVALIDDIRECTDRAWGUID;
    if (!display.width) display_reset();
    *out = new DirectDraw;
    return DD_OK;
}

HRESULT WINAPI DirectDrawEnumerateA(LPDDENUMCALLBACKA callback, LPVOID context)
{
    if (!callback) return DDERR_INVALIDPARAMS;
    char description[] = "Primary Display Driver", name[] = "display";
    callback(NULL, description, name, context);
    return DD_OK;
}
