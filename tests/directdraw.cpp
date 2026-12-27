/* DirectDraw surfaces: palettes, colour keys, flipping, locking, clipping, GetDC, and the errors programs rely on. */
#include <ddraw.h>
#include <stdio.h>

extern "C" const char kit_program_name[] = "directdraw_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }

static IDirectDrawSurface *plain(IDirectDraw *draw, DWORD width, DWORD height)
{
    DDSURFACEDESC desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    desc.dwWidth = width, desc.dwHeight = height;
    IDirectDrawSurface *surface = NULL;
    return draw->CreateSurface(&desc, &surface, NULL) == DD_OK ? surface : NULL;
}

static DWORD pixel(IDirectDrawSurface *surface, int x, int y)
{
    DDSURFACEDESC desc = {};
    desc.dwSize = sizeof desc;
    if (surface->Lock(NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK) return 0xdeadbeef;
    const BYTE *row = (const BYTE *)desc.lpSurface + y * desc.lPitch;
    DWORD value = desc.ddpfPixelFormat.dwRGBBitCount == 8 ? row[x] : ((const WORD *)(const void *)row)[x];
    surface->Unlock(NULL);
    return value;
}

static void fill(IDirectDrawSurface *surface, RECT *rect, DWORD color)
{
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx;
    fx.dwFillColor = color;
    surface->Blt(rect, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
}

/* What an enumeration told its callback. It stops after `most` calls. */
struct Heard {
    int calls, most;
    DWORD width, height, bits;
    IDirectDrawSurface *surfaces[8];
};

static HRESULT CALLBACK hear_mode(LPDDSURFACEDESC mode, LPVOID context)
{
    Heard *heard = static_cast<Heard *>(context);
    heard->width = mode->dwWidth, heard->height = mode->dwHeight, heard->bits = mode->ddpfPixelFormat.dwRGBBitCount;
    return ++heard->calls < heard->most ? DDENUMRET_OK : DDENUMRET_CANCEL;
}

static HRESULT CALLBACK hear_surface(LPDIRECTDRAWSURFACE surface, LPDDSURFACEDESC desc, LPVOID context)
{
    Heard *heard = static_cast<Heard *>(context);
    if (heard->calls < 8) heard->surfaces[heard->calls] = surface;
    heard->width = desc->dwWidth, heard->height = desc->dwHeight, heard->bits = desc->ddpfPixelFormat.dwRGBBitCount;
    if (surface) surface->Release();
    return ++heard->calls < heard->most ? DDENUMRET_OK : DDENUMRET_CANCEL;
}

static int display_modes(IDirectDraw *draw)
{
    Heard all = {}, one = {}, first = {};
    all.most = one.most = 1000, first.most = 1;
    CHECK(draw->EnumDisplayModes(0, NULL, NULL, NULL) == DDERR_INVALIDPARAMS);
    CHECK(draw->EnumDisplayModes(0, NULL, &all, hear_mode) == DD_OK && all.calls > 10);
    CHECK(draw->EnumDisplayModes(0, NULL, &first, hear_mode) == DD_OK && first.calls == 1);
    DDSURFACEDESC wanted = {};
    wanted.dwSize = sizeof wanted;
    wanted.dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    wanted.dwWidth = 640, wanted.dwHeight = 480;
    wanted.ddpfPixelFormat.dwSize = sizeof wanted.ddpfPixelFormat;
    wanted.ddpfPixelFormat.dwRGBBitCount = 16;
    CHECK(draw->EnumDisplayModes(0, &wanted, &one, hear_mode) == DD_OK);
    CHECK(one.calls == 1 && one.width == 640 && one.height == 480 && one.bits == 16);
    return 0;
}

static int clip_lists(IDirectDraw *draw, HWND hwnd)
{
    struct { RGNDATAHEADER header; RECT rects[2]; } list = {}, got = {};
    LPRGNDATA in = reinterpret_cast<LPRGNDATA>(&list), out = reinterpret_cast<LPRGNDATA>(&got);
    IDirectDrawClipper *clipper = NULL;
    DWORD size = 0;
    HWND window = hwnd;
    BOOL changed = TRUE;
    CHECK(draw->CreateClipper(0, &clipper, NULL) == DD_OK);
    CHECK(clipper->Initialize(draw, 0) == DDERR_ALREADYINITIALIZED);
    CHECK(clipper->GetHWnd(&window) == DD_OK && !window);
    CHECK(clipper->GetClipList(NULL, NULL, &size) == DDERR_NOCLIPLIST);
    list.header.dwSize = sizeof list.header, list.header.iType = RDH_RECTANGLES;
    list.header.nCount = 2, list.header.nRgnSize = sizeof list.rects;
    list.rects[0] = {0, 0, 4, 4}, list.rects[1] = {8, 2, 12, 6};
    CHECK(clipper->SetClipList(in, 0) == DD_OK);
    CHECK(clipper->IsClipListChanged(&changed) == DD_OK && !changed);
    CHECK(clipper->GetClipList(NULL, NULL, &size) == DD_OK && size == sizeof got);
    size = sizeof got - 1;
    CHECK(clipper->GetClipList(NULL, out, &size) == DDERR_REGIONTOOSMALL && size == sizeof got);
    CHECK(clipper->GetClipList(NULL, out, &size) == DD_OK && got.header.nCount == 2 && got.header.iType == RDH_RECTANGLES);
    CHECK(EqualRect(&got.rects[1], &list.rects[1]) && got.header.rcBound.right == 12 && got.header.rcBound.bottom == 6);
    RECT part = {10, 0, 20, 4}, cut = {10, 2, 12, 4};
    CHECK(clipper->GetClipList(&part, out, &size) == DD_OK && got.header.nCount == 1 && EqualRect(&got.rects[0], &cut));

    /* The list decides what is drawn. */
    IDirectDrawSurface *surface = plain(draw, 16, 8);
    CHECK(surface && surface->SetClipper(clipper) == DD_OK);
    fill(surface, NULL, 5);
    CHECK(pixel(surface, 3, 3) == 5 && pixel(surface, 4, 3) == 0 && pixel(surface, 8, 2) == 5 && pixel(surface, 8, 1) == 0);
    CHECK(surface->Release() == 0);

    CHECK(clipper->SetClipList(NULL, 0) == DD_OK && clipper->GetClipList(NULL, NULL, &size) == DDERR_NOCLIPLIST);
    CHECK(clipper->SetHWnd(0, hwnd) == DD_OK && clipper->GetHWnd(&window) == DD_OK && window == hwnd);
    CHECK(clipper->SetClipList(in, 0) == DDERR_CLIPPERISUSINGHWND);
    CHECK(clipper->Release() == 0);
    return 0;
}

static int enum_surfaces(HWND hwnd)
{
    const DWORD exist = DDENUMSURFACES_DOESEXIST, can = DDENUMSURFACES_CANBECREATED;
    IDirectDraw *draw = NULL, *other = NULL;
    CHECK(DirectDrawCreate(NULL, &draw, NULL) == DD_OK && DirectDrawCreate(NULL, &other, NULL) == DD_OK);
    CHECK(draw->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK && other->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    Heard none = {};
    none.most = 1000;
    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_ALL, NULL, &none, hear_surface) == DD_OK && none.calls == 0);

    /* One with a back buffer, one without, and one of another DirectDraw object. */
    DDSURFACEDESC desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_BACKBUFFERCOUNT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    desc.dwWidth = 32, desc.dwHeight = 16, desc.dwBackBufferCount = 1;
    IDirectDrawSurface *chain = NULL, *small = plain(draw, 10, 20), *foreign = plain(other, 10, 20);
    CHECK(small && foreign && draw->CreateSurface(&desc, &chain, NULL) == DD_OK);
    Heard all = {}, first = {}, same = {}, rest = {};
    all.most = same.most = rest.most = 1000, first.most = 1;
    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_ALL, NULL, &all, hear_surface) == DD_OK);
    CHECK(all.calls == 3 && all.surfaces[0] == small && all.surfaces[1] == chain);
    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_ALL, NULL, &first, hear_surface) == DD_OK && first.calls == 1);
    DDSURFACEDESC wanted = {};
    wanted.dwSize = sizeof wanted;
    wanted.dwFlags = DDSD_WIDTH | DDSD_HEIGHT;
    wanted.dwWidth = 10, wanted.dwHeight = 20;
    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_MATCH, &wanted, &same, hear_surface) == DD_OK);
    CHECK(same.calls == 1 && same.surfaces[0] == small && same.width == 10 && same.height == 20);
    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_NOMATCH, &wanted, &rest, hear_surface) == DD_OK && rest.calls == 2 && rest.width == 32);

    /* What could be made is described without a surface, and leaves none behind. */
    Heard possible = {}, impossible = {}, after = {};
    possible.most = impossible.most = after.most = 1000;
    wanted.dwFlags |= DDSD_CAPS;
    wanted.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    CHECK(draw->EnumSurfaces(can | DDENUMSURFACES_MATCH, &wanted, &possible, hear_surface) == DD_OK);
    CHECK(possible.calls == 1 && !possible.surfaces[0] && possible.width == 10 && possible.bits == 32);
    wanted.ddsCaps.dwCaps = DDSCAPS_OVERLAY;
    CHECK(draw->EnumSurfaces(can | DDENUMSURFACES_MATCH, &wanted, &impossible, hear_surface) == DD_OK && impossible.calls == 0);
    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_ALL, NULL, &after, hear_surface) == DD_OK && after.calls == 3);

    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_ALL, NULL, NULL, NULL) == DDERR_INVALIDPARAMS);
    CHECK(draw->EnumSurfaces(DDENUMSURFACES_ALL, NULL, &after, hear_surface) == DDERR_INVALIDPARAMS);
    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_MATCH, NULL, &after, hear_surface) == DDERR_INVALIDPARAMS);
    CHECK(draw->EnumSurfaces(can | DDENUMSURFACES_ALL, NULL, &after, hear_surface) == DDERR_INVALIDPARAMS);

    /* Surfaces may go before or after the object that made them. */
    CHECK(small->Release() == 0 && other->Release() == 0 && foreign->Release() == 0);
    Heard left = {};
    left.most = 1000;
    CHECK(draw->EnumSurfaces(exist | DDENUMSURFACES_ALL, NULL, &left, hear_surface) == DD_OK && left.calls == 2);
    CHECK(chain->Release() == 0 && draw->Release() == 0);
    return 0;
}

int main(void)
{
    WNDCLASSA window_class = {};
    window_class.lpfnWndProc = procedure;
    window_class.lpszClassName = "test";
    RegisterClassA(&window_class);
    HWND hwnd = CreateWindowExA(0, "TEST", "test", WS_POPUP, 0, 0, 240, 280, NULL, NULL, NULL, NULL);
    CHECK(hwnd);

    IDirectDraw *draw = NULL;
    CHECK(DirectDrawCreate(NULL, &draw, NULL) == DD_OK);
    CHECK(draw->SetDisplayMode(640, 480, 8) == DDERR_NOCOOPERATIVELEVELSET);
    CHECK(draw->SetCooperativeLevel(hwnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK);
    CHECK(draw->SetDisplayMode(641, 480, 8) == DDERR_INVALIDMODE);
    CHECK(draw->SetDisplayMode(640, 480, 8) == DD_OK);
    RECT client;
    CHECK(GetSystemMetrics(SM_CXSCREEN) == 640 && GetClientRect(hwnd, &client) && client.right == 640 && client.bottom == 480);

    DDSURFACEDESC desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    desc.dwBackBufferCount = 1;
    IDirectDrawSurface *front = NULL, *back = NULL, *art = plain(draw, 16, 8), *extra = NULL;
    CHECK(draw->CreateSurface(&desc, &front, NULL) == DD_OK && art);
    CHECK(draw->CreateSurface(&desc, &extra, NULL) == DDERR_PRIMARYSURFACEALREADYEXISTS);
    DDSCAPS caps = {DDSCAPS_BACKBUFFER};
    CHECK(front->GetAttachedSurface(&caps, &back) == DD_OK && back);

    /* The newer interfaces are accepted for version checks, and each counts as a reference. */
    void *newer_draw = NULL;
    CHECK(draw->QueryInterface(IID_IDirectDraw2, &newer_draw) == DD_OK && newer_draw);
    CHECK(static_cast<IUnknown *>(newer_draw)->Release() == 1);
    IDirectDrawSurface *surface2 = NULL, *surface3 = NULL, *surface4 = NULL, *surface7 = NULL;
    CHECK(front->QueryInterface(IID_IDirectDrawSurface2, reinterpret_cast<void **>(&surface2)) == DD_OK && surface2);
    CHECK(front->QueryInterface(IID_IDirectDrawSurface3, reinterpret_cast<void **>(&surface3)) == DD_OK && surface3);
    CHECK(front->QueryInterface(IID_IDirectDrawSurface4, reinterpret_cast<void **>(&surface4)) == DD_OK && surface4);
    CHECK(front->QueryInterface(IID_IDirectDrawSurface7, reinterpret_cast<void **>(&surface7)) == DD_OK && surface7);
    CHECK(surface2->Release() == 4 && surface3->Release() == 3 && surface4->Release() == 2 && surface7->Release() == 1);

    /* A palette outlives the program's own reference while a surface uses it. */
    PALETTEENTRY colors[256] = {};
    colors[0] = {9, 9, 9, 0}, colors[5] = {255, 0, 0, 0}, colors[6] = {0, 255, 0, 0};
    IDirectDrawPalette *palette = NULL;
    CHECK(draw->CreatePalette(DDPCAPS_8BIT, colors, &palette, NULL) == DD_OK && front->SetPalette(palette) == DD_OK);
    CHECK(palette->Release() == 1);
    PALETTEENTRY kept[2];
    CHECK(palette->GetEntries(0, 5, 2, kept) == DD_OK && kept[0].peRed == 255 && kept[1].peGreen == 255);
    CHECK(palette->GetEntries(0, 0, 1, kept) == DD_OK && kept[0].peRed == 0);
    CHECK(palette->GetEntries(0, 255, 2, kept) == DDERR_INVALIDPARAMS);

    /* Colour keys, and BltFast, which refuses to draw outside a surface. */
    RECT half = {0, 0, 8, 8}, all = {0, 0, 16, 8};
    fill(art, NULL, 7);
    fill(art, &half, 5);
    fill(back, NULL, 1);
    CHECK(back->BltFast(0, 0, art, &all, DDBLTFAST_SRCCOLORKEY) == DDERR_NOCOLORKEY);
    DDCOLORKEY key = {7, 7};
    CHECK(art->SetColorKey(DDCKEY_SRCBLT, &key) == DD_OK);
    CHECK(back->BltFast(10, 10, art, &all, DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT) == DD_OK);
    CHECK(pixel(back, 10, 10) == 5 && pixel(back, 17, 17) == 5 && pixel(back, 18, 10) == 1);
    CHECK(back->BltFast(630, 10, art, &all, 0) == DDERR_INVALIDRECT && pixel(back, 635, 10) == 1);
    CHECK(back->BltFast((DWORD)-1, 10, art, &all, 0) == DDERR_INVALIDRECT);

    /* Flipping swaps the pictures; the objects stay. */
    CHECK(pixel(front, 10, 10) == 0);
    CHECK(front->Flip(NULL, DDFLIP_WAIT) == DD_OK && pixel(front, 10, 10) == 5 && pixel(back, 10, 10) == 0);
    CHECK(art->Flip(NULL, 0) == DDERR_NOTFLIPPABLE);

    /* Stretching, mirroring, and copying a surface onto itself. */
    RECT big = {100, 100, 132, 116};
    CHECK(back->Blt(&big, art, NULL, DDBLT_WAIT, NULL) == DD_OK);
    CHECK(pixel(back, 115, 115) == 5 && pixel(back, 116, 100) == 7);
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx;
    fx.dwDDFX = DDBLTFX_MIRRORLEFTRIGHT;
    CHECK(back->Blt(&big, art, NULL, DDBLT_DDFX, &fx) == DD_OK && pixel(back, 100, 100) == 7 && pixel(back, 131, 100) == 5);
    RECT from = {0, 0, 12, 8}, to = {4, 0, 16, 8};
    CHECK(art->Blt(&to, art, &from, 0, NULL) == DD_OK && pixel(art, 11, 3) == 5 && pixel(art, 12, 3) == 7);

    /* A clipper cuts what would be outside. */
    IDirectDrawClipper *clipper = NULL;
    RECT edge = {-8, 0, 8, 8};
    fill(back, NULL, 1);
    CHECK(back->Blt(&edge, art, NULL, 0, NULL) == DDERR_INVALIDRECT);
    CHECK(draw->CreateClipper(0, &clipper, NULL) == DD_OK && back->SetClipper(clipper) == DD_OK);
    CHECK(back->Blt(&edge, art, NULL, 0, NULL) == DDERR_NOCLIPLIST);
    CHECK(clipper->SetHWnd(0, hwnd) == DD_OK && back->Blt(&edge, art, NULL, 0, NULL) == DD_OK);
    CHECK(pixel(back, 0, 0) == 5 && pixel(back, 4, 0) == 7 && pixel(back, 8, 0) == 1);
    CHECK(back->BltFast(0, 0, art, NULL, 0) == DDERR_BLTFASTCANTCLIP);
    CHECK(back->SetClipper(NULL) == DD_OK && clipper->Release() == 0);

    if (display_modes(draw) || clip_lists(draw, hwnd)) return 1;
    void *version4 = NULL, *version7 = NULL;
    CHECK(draw->QueryInterface(IID_IDirectDraw7, &version7) == DD_OK && version7);
    if (version7) CHECK(static_cast<IDirectDraw7 *>(version7)->Release() == 1);
    const GUID directdraw4 = {0x9c59509a, 0x39bd, 0x11d1, {0x8c, 0x4a, 0x00, 0xc0, 0x4f, 0xd9, 0x30, 0xc5}};
    CHECK(draw->QueryInterface(directdraw4, &version4) == E_NOINTERFACE && !version4);

    /* Locks, and GDI drawing that comes back in palette numbers. */
    CHECK(back->Unlock(NULL) == DDERR_NOTLOCKED);
    CHECK(back->Lock(NULL, &desc, 0, NULL) == DD_OK && back->Lock(NULL, &desc, 0, NULL) == DDERR_SURFACEBUSY);
    CHECK(desc.dwWidth == 640 && desc.dwHeight == 480 && desc.lPitch >= 640);
    CHECK(front->Flip(NULL, 0) == DDERR_SURFACEBUSY && back->Unlock(NULL) == DD_OK);
    HDC dc = NULL, other = NULL;
    CHECK(back->GetDC(&dc) == DD_OK && back->GetDC(&other) == DDERR_DCALREADYCREATED);
    HBRUSH green = CreateSolidBrush(RGB(0, 250, 0));
    RECT box = {20, 20, 30, 30};
    FillRect(dc, &box, green);
    CHECK(back->ReleaseDC(dc) == DD_OK && pixel(back, 25, 25) == 6 && pixel(back, 4, 0) == 7);

    /* 16-bit surfaces. */
    CHECK(draw->SetDisplayMode(800, 600, 16) == DD_OK);
    IDirectDrawSurface *high = plain(draw, 10, 10);
    CHECK(high && high->GetDC(&dc) == DD_OK);
    FillRect(dc, &box, green);
    box = {0, 0, 10, 10};
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));
    FillRect(dc, &box, blue);
    CHECK(high->ReleaseDC(dc) == DD_OK && pixel(high, 5, 5) == 0x001f);
    CHECK(high->SetPalette(palette) == DDERR_INVALIDPIXELFORMAT && high->BltFast(0, 0, art, NULL, 0) == DDERR_UNSUPPORTED);

    back->Release(); /* the front buffer owns it */
    CHECK(high->Release() == 0 && art->Release() == 0 && front->Release() == 0);
    CHECK(draw->Release() == 0 && GetSystemMetrics(SM_CXSCREEN) != 800);

    /* Releasing a DirectDraw object does not leave its primary surface blocking a new one. */
    IDirectDraw *probe = NULL, *fresh = NULL;
    IDirectDrawSurface *old_primary = NULL, *new_primary = NULL;
    DDSURFACEDESC plain_desc = {};
    plain_desc.dwSize = sizeof plain_desc;
    plain_desc.dwFlags = DDSD_CAPS;
    plain_desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    CHECK(DirectDrawCreate(NULL, &probe, NULL) == DD_OK);
    CHECK(probe->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    CHECK(probe->CreateSurface(&plain_desc, &old_primary, NULL) == DD_OK);
    CHECK(probe->Release() == 0);
    CHECK(DirectDrawCreate(NULL, &fresh, NULL) == DD_OK);
    CHECK(fresh->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    CHECK(fresh->CreateSurface(&plain_desc, &new_primary, NULL) == DD_OK);
    CHECK(old_primary->Release() == 0 && new_primary->Release() == 0);
    CHECK(fresh->Release() == 0);
    if (enum_surfaces(hwnd)) return 1;
    DeleteObject(green), DeleteObject(blue);
    DestroyWindow(hwnd);
    return 0;
}
