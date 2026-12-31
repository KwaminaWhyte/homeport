#include "ddraw_kit.h"

#include <algorithm>

Palette::Palette(DWORD caps, const PALETTEENTRY *entries) : caps_(caps)
{
    memset(colors, 0, sizeof colors);
    memcpy(colors, entries, count() * sizeof *colors);
    if (caps_ & (DDPCAPS_ALLOW256 | DDPCAPS_4BIT)) return;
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

HRESULT STDMETHODCALLTYPE Palette::GetEntries(DWORD, DWORD start, DWORD wanted, LPPALETTEENTRY entries)
{
    if (!entries || start > count() || wanted > count() - start) return DDERR_INVALIDPARAMS;
    memcpy(entries, colors + start, wanted * sizeof *entries);
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Palette::SetEntries(DWORD, DWORD start, DWORD wanted, LPPALETTEENTRY entries)
{
    if (!entries || start > count() || wanted > count() - start) return DDERR_INVALIDPARAMS;
    for (DWORD i = 0; i < wanted; ++i) {
        DWORD at = start + i;
        if ((at == 0 || at == 255) && !(caps_ & (DDPCAPS_ALLOW256 | DDPCAPS_4BIT))) continue;
        colors[at] = entries[i];
    }
    if (display.primary && display.primary->uses(this)) display_changed({0, 0, display.width, display.height});
    return DD_OK;
}

HRESULT make_palette(DWORD flags, const PALETTEENTRY *entries, LPDIRECTDRAWPALETTE *palette, IUnknown *outer)
{
    if (!entries || !palette) return DDERR_INVALIDPARAMS;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!(flags & (DDPCAPS_8BIT | DDPCAPS_4BIT)) || flags & DDPCAPS_8BITENTRIES) return DDERR_UNSUPPORTED;
    *palette = new Palette(flags, entries);
    return DD_OK;
}

HRESULT make_clipper(LPDIRECTDRAWCLIPPER *clipper, IUnknown *outer)
{
    if (!clipper) return DDERR_INVALIDPARAMS;
    if (outer) return CLASS_E_NOAGGREGATION;
    *clipper = new Clipper;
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
/* Sizes that newer games ask for, and that Direct3D lists. EnumDisplayModes keeps to the ones of the time, as some games have
 * room for no more. */
static const struct { LONG width, height; } newer_modes[] = {{1280, 720},  {1280, 768},  {1280, 800},  {1360, 768},  {1366, 768},
                                                            {1440, 900},  {1600, 900},  {1680, 1050}, {1920, 1080}, {1920, 1200},
                                                            {2048, 1536}, {2560, 1440}, {2560, 1600}, {3840, 2160}};
static const DWORD depths[] = {8, 16, 24, 32};

HRESULT DirectDraw::set_level(HWND hwnd, DWORD flags)
{
    bool exclusive = (flags & DDSCL_EXCLUSIVE) != 0;
    if (flags & DDSCL_SETFOCUSWINDOW && !(flags & (DDSCL_EXCLUSIVE | DDSCL_NORMAL))) return DD_OK; /* the level comes with a later call */
    if (!(flags & (DDSCL_EXCLUSIVE | DDSCL_NORMAL)) || (exclusive && !(flags & DDSCL_FULLSCREEN))) return DDERR_INVALIDPARAMS;
    if (exclusive && !IsWindow(hwnd)) return DDERR_INVALIDPARAMS;
    level_set_ = true;
    if (!exclusive && display.exclusive && display.user != this) return DD_OK; /* the screen stays with the one that has it */
    if (display.exclusive && !exclusive) kit_display_close();
    display.hwnd = hwnd;
    display.exclusive = exclusive;
    display.user = this;
    if (exclusive && mode_set_) display_open();
    return DD_OK;
}

HRESULT DirectDraw::set_mode(DWORD width, DWORD height, DWORD bpp)
{
    if (!level_set_) return DDERR_NOCOOPERATIVELEVELSET;
    if (!display.exclusive) return DDERR_NOEXCLUSIVEMODE;
    bool size = width == (DWORD)GetSystemMetrics(SM_CXSCREEN) && height == (DWORD)GetSystemMetrics(SM_CYSCREEN), depth = false;
    for (const auto &mode : modes) size |= mode.width == (LONG)width && mode.height == (LONG)height;
    for (const auto &mode : newer_modes) size |= mode.width == (LONG)width && mode.height == (LONG)height;
    for (DWORD bits : depths) depth |= bits == bpp;
    if (!size || !depth) return DDERR_INVALIDMODE;
    display.width = (LONG)width, display.height = (LONG)height, display.bits = bpp;
    mode_set_ = true;
    display_open();
    return DD_OK;
}

HRESULT DirectDraw::restore_mode()
{
    if (!mode_set_) return DD_OK;
    mode_set_ = false;
    display_reset();
    return DD_OK;
}

void DirectDraw::get_mode(DDSURFACEDESC2 *desc)
{
    memset(desc, 0, sizeof *desc);
    desc->dwSize = sizeof *desc;
    desc->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
    desc->dwWidth = (DWORD)display.width;
    desc->dwHeight = (DWORD)display.height;
    desc->lPitch = display.width * (LONG)(display.bits / 8);
    desc->dwRefreshRate = 60;
    describe_format(format_of_depth(display.bits), &desc->ddpfPixelFormat);
}

void DirectDraw::enum_modes(const DDSURFACEDESC2 *wanted, const ModeListener &listener)
{
    for (DWORD bits : depths) {
        for (const auto &mode : modes) {
            DDSURFACEDESC2 desc = {};
            desc.dwSize = sizeof desc;
            desc.dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
            desc.dwWidth = (DWORD)mode.width;
            desc.dwHeight = (DWORD)mode.height;
            desc.lPitch = mode.width * (LONG)(bits / 8);
            describe_format(format_of_depth(bits), &desc.ddpfPixelFormat);
            if (wanted && wanted->dwFlags & DDSD_WIDTH && wanted->dwWidth != desc.dwWidth) continue;
            if (wanted && wanted->dwFlags & DDSD_HEIGHT && wanted->dwHeight != desc.dwHeight) continue;
            if (wanted && wanted->dwFlags & DDSD_PIXELFORMAT && wanted->ddpfPixelFormat.dwRGBBitCount != bits) continue;
            if (!listener(desc)) return;
        }
    }
}

Surface *DirectDraw::gdi_surface() { return display.primary; }

Surface *DirectDraw::surface_with(HDC dc)
{
    for (Surface *surface : owned_surfaces) {
        if (surface->owner() == this && surface->lent_as(dc)) return surface;
    }
    return NULL;
}

HRESULT DirectDraw::get_scan_line(LPDWORD line)
{
    if (!line) return DDERR_INVALIDPARAMS;
    *line = display_scan_line();
    return *line >= (DWORD)display.height ? DDERR_VERTICALBLANKINPROGRESS : DD_OK;
}

HRESULT DirectDraw::get_blank(LPBOOL in_blank)
{
    if (!in_blank) return DDERR_INVALIDPARAMS;
    *in_blank = display_scan_line() >= (DWORD)display.height;
    return DD_OK;
}

HRESULT DirectDraw::wait_blank(DWORD flags)
{
    if (flags == DDWAITVB_BLOCKBEGINEVENT) return DDERR_UNSUPPORTED;
    display_wait_frame();
    return DD_OK;
}

/* Games choose the size of their textures by it. */
static DWORD video_memory(void) { return kit_ddraw_wrap ? 256u << 20 : 64u << 20; }

HRESULT DirectDraw::get_memory(LPDWORD total, LPDWORD available)
{
    if (!total && !available) return DDERR_INVALIDPARAMS;
    if (total) *total = video_memory();
    if (available) *available = video_memory();
    return DD_OK;
}

static const DWORD codes_known[] = {FOURCC_YUY2, FOURCC_UYVY, FOURCC_YVYU, FOURCC_YV12, FOURCC_IYUV, FOURCC_I420, /* and with textures: */ FOURCC_DXT1, FOURCC_DXT2, FOURCC_DXT3, FOURCC_DXT4, FOURCC_DXT5};

/* The program says how many it has room for, and hears how many there are. */
static DWORD codes_there() { return ARRAYSIZE(codes_known) - (kit_ddraw_wrap ? 0 : 5); }
HRESULT DirectDraw::get_codes(LPDWORD count, LPDWORD codes)
{
    if (!count) return DDERR_INVALIDPARAMS;
    const DWORD room = *count, known = codes_there();
    *count = known;
    for (DWORD i = 0; codes && i < room && i < known; ++i) codes[i] = codes_known[i];
    return DD_OK;
}

/* The structure grew at its end with each version, so the program's size says how much it wants of the latest. */
HRESULT DirectDraw::get_caps(LPDDCAPS driver, LPDDCAPS hel)
{
    if (!driver && !hel) return DDERR_INVALIDPARAMS;
    for (LPDDCAPS caps : {driver, hel}) {
        if (!caps) continue;
        DWORD size = caps->dwSize;
        DDCAPS_DX7 all = {};
        all.dwSize = size;
        all.dwCaps = DDCAPS_GDI | DDCAPS_BLT | DDCAPS_BLTSTRETCH | DDCAPS_BLTCOLORFILL | DDCAPS_COLORKEY | DDCAPS_PALETTE | DDCAPS_BLTFOURCC;
        all.dwCaps2 = DDCAPS2_PRIMARYGAMMA | DDCAPS2_WIDESURFACES;
        all.dwCKeyCaps = DDCKEYCAPS_SRCBLT | DDCKEYCAPS_DESTBLT;
        all.dwPalCaps = DDPCAPS_8BIT | DDPCAPS_PRIMARYSURFACE | DDPCAPS_ALLOW256;
        all.dwNumFourCCCodes = codes_there();
        all.dwVidMemTotal = all.dwVidMemFree = video_memory();
        all.ddsCaps.dwCaps = DDSCAPS_BACKBUFFER | DDSCAPS_COMPLEX | DDSCAPS_FLIP | DDSCAPS_FRONTBUFFER | DDSCAPS_OFFSCREENPLAIN |
                             DDSCAPS_PALETTE | DDSCAPS_PRIMARYSURFACE | DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY;
        if (kit_ddraw_wrap) {
            all.dwCaps |= DDCAPS_3D | DDCAPS_BLTDEPTHFILL;
            all.dwCaps2 |= DDCAPS2_CANMANAGETEXTURE | DDCAPS2_CANRENDERWINDOWED | DDCAPS2_COPYFOURCC;
            all.dwZBufferBitDepths = DDBD_16 | DDBD_24 | DDBD_32;
            all.ddsCaps.dwCaps |= DDSCAPS_3DDEVICE | DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_ZBUFFER | DDSCAPS_LOCALVIDMEM;
            all.ddsCaps.dwCaps2 = DDSCAPS2_CUBEMAP | DDSCAPS2_TEXTUREMANAGE;
        }
        all.ddsOldCaps.dwCaps = all.ddsCaps.dwCaps;
        memcpy(caps, &all, size < sizeof all ? size : sizeof all);
    }
    return DD_OK;
}
