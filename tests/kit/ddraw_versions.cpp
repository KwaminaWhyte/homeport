/* The versions of the DirectDraw interfaces: one object behind them all, how long it lives, and what the later ones added. */
#include <ddraw.h>
#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL_surface.h>

#include "../../kit/src/ddraw/kit_ddraw.h"
extern "C" {
#include "../../kit/src/window/kit.h"
SDL_Surface *kit_display_picture(void);
}

extern "C" const char kit_program_name[] = "ddraw_versions_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }

template <class T> static T *as(IUnknown *object, REFIID iid)
{
    void *out = NULL;
    return object->QueryInterface(iid, &out) == DD_OK ? static_cast<T *>(out) : NULL;
}

static ULONG count_of(IUnknown *object)
{
    object->AddRef();
    return object->Release();
}

template <class Desc> static Desc offscreen(DWORD width, DWORD height, DWORD caps = DDSCAPS_OFFSCREENPLAIN)
{
    Desc desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = caps;
    desc.dwWidth = width, desc.dwHeight = height;
    return desc;
}

/* Every id leads to the same object from every other one, always at the same address. */
static int one_object(HWND hwnd)
{
    const GUID draws[] = {IID_IUnknown, IID_IDirectDraw, IID_IDirectDraw2, IID_IDirectDraw4, IID_IDirectDraw7};
    const GUID surfaces[] = {IID_IUnknown, IID_IDirectDrawSurface, IID_IDirectDrawSurface2, IID_IDirectDrawSurface3,
                             IID_IDirectDrawSurface4, IID_IDirectDrawSurface7, IID_IDirectDrawGammaControl};
    IDirectDraw *draw = NULL;
    CHECK(DirectDrawCreate(NULL, &draw, NULL) == DD_OK && draw->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    DDSURFACEDESC desc = offscreen<DDSURFACEDESC>(8, 8);
    IDirectDrawSurface *surface = NULL;
    CHECK(draw->CreateSurface(&desc, &surface, NULL) == DD_OK);
    auto check = [](IUnknown *first, const GUID *ids, int count) {
        IUnknown *known[8] = {};
        for (int i = 0; i < count; ++i) CHECK((known[i] = as<IUnknown>(first, ids[i])) != NULL);
        for (int i = 0; i < count; ++i) {
            for (int j = 0; j < count; ++j) {
                IUnknown *again = as<IUnknown>(known[i], ids[j]);
                CHECK(again == known[j]);
                again->Release();
            }
            CHECK(i < 2 || known[i] != known[i - 1]);
        }
        CHECK(count_of(first) == (ULONG)count + 1);
        for (int i = 0; i < count; ++i) CHECK(known[i]->Release() == (ULONG)(count - i));
        void *none = first;
        CHECK(first->QueryInterface(IID_IDirectDrawPalette, &none) == E_NOINTERFACE && !none);
        CHECK(first->QueryInterface(IID_IUnknown, NULL) == DDERR_INVALIDPARAMS);
        return 0;
    };
    if (check(draw, draws, 5) || check(surface, surfaces, 7)) return 1;
    CHECK(surface->Release() == 0 && draw->Release() == 0);
    return 0;
}

struct Seen {
    IUnknown *surface;
    DWORD size, caps2;
    int calls;
};
static HRESULT CALLBACK see1(LPDIRECTDRAWSURFACE surface, LPDDSURFACEDESC desc, LPVOID context)
{
    *static_cast<Seen *>(context) = {surface, desc->dwSize, 0, static_cast<Seen *>(context)->calls + 1};
    surface->Release();
    return DDENUMRET_OK;
}
static HRESULT CALLBACK see4(LPDIRECTDRAWSURFACE4 surface, LPDDSURFACEDESC2 desc, LPVOID context)
{
    *static_cast<Seen *>(context) = {surface, desc->dwSize, desc->ddsCaps.dwCaps2, static_cast<Seen *>(context)->calls + 1};
    surface->Release();
    return DDENUMRET_OK;
}
static HRESULT CALLBACK see7(LPDIRECTDRAWSURFACE7 surface, LPDDSURFACEDESC2 desc, LPVOID context)
{
    *static_cast<Seen *>(context) = {surface, desc->dwSize, desc->ddsCaps.dwCaps2, static_cast<Seen *>(context)->calls + 1};
    surface->Release();
    return DDENUMRET_OK;
}

/* Each version makes, lists and describes surfaces of its own kind. */
static int own_kinds(HWND hwnd)
{
    IDirectDraw *draw = NULL;
    CHECK(DirectDrawCreate(NULL, &draw, NULL) == DD_OK && draw->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    IDirectDraw2 *draw2 = as<IDirectDraw2>(draw, IID_IDirectDraw2);
    IDirectDraw4 *draw4 = as<IDirectDraw4>(draw, IID_IDirectDraw4);
    IDirectDraw7 *draw7 = as<IDirectDraw7>(draw, IID_IDirectDraw7);
    CHECK(draw2 && draw4 && draw7);
    const DWORD all = DDENUMSURFACES_DOESEXIST | DDENUMSURFACES_ALL;

    DDSURFACEDESC desc = offscreen<DDSURFACEDESC>(8, 6), got = {};
    IDirectDrawSurface *surface = NULL;
    CHECK(draw2->CreateSurface(&desc, &surface, NULL) == DD_OK);
    got.dwSize = sizeof got;
    CHECK(surface->GetSurfaceDesc(&got) == DD_OK && got.dwSize == sizeof got && got.dwWidth == 8 && got.dwHeight == 6);
    Seen seen = {};
    CHECK(draw2->EnumSurfaces(all, NULL, &seen, see1) == DD_OK && seen.calls == 1 && seen.surface == surface && seen.size == sizeof got);
    void *back = NULL;
    IDirectDrawSurface2 *surface2 = as<IDirectDrawSurface2>(surface, IID_IDirectDrawSurface2);
    CHECK(surface2 && surface2->GetDDInterface(&back) == DD_OK && back == draw2 && draw2->Release() == 4);
    CHECK(surface2->PageLock(0) == DD_OK && surface2->PageUnlock(0) == DD_OK && surface2->Release() == 1);
    CHECK(surface->Release() == 0);

    DDSURFACEDESC2 desc2 = offscreen<DDSURFACEDESC2>(8, 6), got2 = {};
    IDirectDrawSurface4 *surface4 = NULL;
    IDirectDrawSurface7 *surface7 = NULL;
    CHECK(draw4->CreateSurface(&desc2, &surface4, NULL) == DD_OK);
    seen = {};
    CHECK(draw4->EnumSurfaces(all, NULL, &seen, see4) == DD_OK && seen.calls == 1 && seen.surface == surface4 && seen.size == sizeof got2);
    CHECK(surface4->GetDDInterface(&back) == DD_OK && back == draw4 && draw4->Release() == 4);
    got2.dwSize = sizeof got; /* the size of another version */
    CHECK(surface4->GetSurfaceDesc(&got2) == DDERR_INVALIDPARAMS);
    got2.dwSize = sizeof got2;
    CHECK(surface4->GetSurfaceDesc(&got2) == DD_OK && got2.dwWidth == 8 && surface4->Release() == 0);
    CHECK(draw7->CreateSurface(&desc2, &surface7, NULL) == DD_OK);
    seen = {};
    CHECK(draw7->EnumSurfaces(all, NULL, &seen, see7) == DD_OK && seen.calls == 1 && seen.surface == surface7);
    CHECK(surface7->GetDDInterface(&back) == DD_OK && back == draw7 && draw7->Release() == 4);
    CHECK(surface7->Release() == 0);

    DWORD total = 0, available = 0;
    DDSCAPS2 video = {};
    video.dwCaps = DDSCAPS_VIDEOMEMORY;
    CHECK(draw7->GetAvailableVidMem(&video, &total, &available) == DD_OK && total && available <= total);
    CHECK(draw7->TestCooperativeLevel() == DD_OK && draw7->RestoreAllSurfaces() == DD_OK);
    DDDEVICEIDENTIFIER2 who = {};
    CHECK(draw7->GetDeviceIdentifier(&who, 0) == DD_OK && who.szDriver[0] && who.szDescription[0]);
    CHECK(draw2->Release() == 3 && draw4->Release() == 2 && draw7->Release() == 1 && draw->Release() == 0);
    return 0;
}

/* Surfaces of version 7 keep their DirectDraw; those of version 1 lose it, and stay. */
static int lifetimes(HWND hwnd)
{
    IDirectDraw7 *draw = NULL, *back = NULL;
    IDirectDrawSurface7 *surface = NULL, *primary = NULL, *second = NULL;
    void *made = NULL;
    CHECK(DirectDrawCreateEx(NULL, &made, IID_IDirectDraw, NULL) == DDERR_INVALIDPARAMS && !made);
    CHECK(DirectDrawCreateEx(NULL, &made, IID_IDirectDraw7, NULL) == DD_OK);
    draw = static_cast<IDirectDraw7 *>(made);
    CHECK(draw->SetCooperativeLevel(hwnd, DDSCL_SETFOCUSWINDOW) == DD_OK && draw->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    DDSURFACEDESC2 desc = offscreen<DDSURFACEDESC2>(8, 8), front = {};
    CHECK(draw->CreateSurface(&desc, &surface, NULL) == DD_OK && count_of(draw) == 1);
    CHECK(draw->Release() == 0);
    CHECK(surface->GetDDInterface(reinterpret_cast<void **>(&back)) == DD_OK && back == draw && count_of(back) == 1);
    CHECK(back->TestCooperativeLevel() == DD_OK && surface->Release() == 0);

    /* The screen goes to a new object when the last one is only held by its surfaces, and not before. */
    front.dwSize = sizeof front, front.dwFlags = DDSD_CAPS, front.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    CHECK(back->CreateSurface(&front, &primary, NULL) == DD_OK);
    IDirectDraw *other = NULL;
    IDirectDraw7 *other7 = NULL;
    CHECK(DirectDrawCreate(NULL, &other, NULL) == DD_OK && other->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    CHECK((other7 = as<IDirectDraw7>(other, IID_IDirectDraw7)) != NULL);
    CHECK(other7->CreateSurface(&front, &second, NULL) == DDERR_PRIMARYSURFACEALREADYEXISTS);
    CHECK(back->Release() == 0 && other7->CreateSurface(&front, &second, NULL) == DD_OK);
    CHECK(primary->Release() == 0 && second->IsLost() == DD_OK);
    CHECK(second->Release() == 0 && other7->Release() == 1 && other->Release() == 0);
    return 0;
}

/* One that a program makes only to look does not close the screen of another. */
static int two_objects(HWND hwnd)
{
    IDirectDraw *game = NULL, *probe = NULL;
    CHECK(DirectDrawCreate(NULL, &game, NULL) == DD_OK);
    CHECK(game->SetCooperativeLevel(hwnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK && game->SetDisplayMode(640, 480, 16) == DD_OK);
    CHECK(DirectDrawCreate(NULL, &probe, NULL) == DD_OK && probe->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    CHECK(probe->Release() == 0 && GetSystemMetrics(SM_CXSCREEN) == 640);
    DDSURFACEDESC mode = {};
    mode.dwSize = sizeof mode;
    CHECK(game->GetDisplayMode(&mode) == DD_OK && mode.dwWidth == 640 && mode.ddpfPixelFormat.dwRGBBitCount == 16);
    CHECK(game->SetDisplayMode(1920, 1080, 32) == DD_OK && game->SetDisplayMode(1921, 1080, 32) == DDERR_INVALIDMODE);
    CHECK(game->Release() == 0 && GetSystemMetrics(SM_CXSCREEN) != 640);
    return 0;
}

static int kept_data(IDirectDraw7 *draw)
{
    const GUID one = {1, 2, 3, {4}}, two = {5, 6, 7, {8}};
    DDSURFACEDESC2 desc = offscreen<DDSURFACEDESC2>(8, 8);
    IDirectDrawSurface7 *surface = NULL, *held = NULL;
    CHECK(draw->CreateSurface(&desc, &surface, NULL) == DD_OK && draw->CreateSurface(&desc, &held, NULL) == DD_OK);
    char text[] = "hello", got[16] = {};
    DWORD size = 0, before = 9, after = 9;
    CHECK(surface->GetPrivateData(one, got, &size) == DDERR_NOTFOUND);
    CHECK(surface->SetPrivateData(one, text, sizeof text, 0) == DD_OK);
    CHECK(surface->GetPrivateData(one, NULL, &size) == DDERR_MOREDATA && size == sizeof text);
    CHECK(surface->GetPrivateData(one, got, &size) == DD_OK && !strcmp(got, "hello"));
    CHECK(surface->SetPrivateData(two, text, 3, DDSPD_VOLATILE) == DD_OK);
    size = sizeof got;
    CHECK(surface->GetPrivateData(two, got, &size) == DD_OK && size == 3);

    /* Another picture is another value, and ends what was only good for the last one. */
    CHECK(surface->GetUniquenessValue(&before) == DD_OK && surface->GetUniquenessValue(&after) == DD_OK && before == after);
    CHECK(surface->Lock(NULL, &desc, 0, NULL) == DD_OK && surface->Unlock(NULL) == DD_OK);
    CHECK(surface->GetUniquenessValue(&after) == DD_OK && before != after);
    CHECK(surface->ChangeUniquenessValue() == DD_OK && surface->GetUniquenessValue(&before) == DD_OK && before != after);
    size = sizeof got;
    CHECK(surface->GetPrivateData(two, got, &size) == DDERR_EXPIRED);
    size = sizeof got;
    CHECK(surface->GetPrivateData(one, got, &size) == DD_OK);
    CHECK(surface->FreePrivateData(one) == DD_OK && surface->FreePrivateData(one) == DDERR_NOTFOUND);

    /* An object that is kept is counted. */
    CHECK(surface->SetPrivateData(one, held, 3, DDSPD_IUNKNOWNPOINTER) == DDERR_INVALIDPARAMS && count_of(held) == 1);
    CHECK(surface->SetPrivateData(one, held, sizeof(IUnknown *), DDSPD_IUNKNOWNPOINTER) == DD_OK && count_of(held) == 2);
    CHECK(surface->SetPrivateData(one, held, sizeof(IUnknown *), DDSPD_IUNKNOWNPOINTER) == DD_OK && count_of(held) == 2);
    IUnknown *kept = NULL;
    size = sizeof kept;
    CHECK(surface->GetPrivateData(one, &kept, &size) == DD_OK && kept == held);
    CHECK(surface->Release() == 0 && count_of(held) == 1 && held->Release() == 0);
    return 0;
}

/* A surface in system memory over pixels that the program has. */
static int own_pixels(IDirectDraw7 *draw)
{
    DWORD pixels[4 * 6] = {}, more[2 * 2] = {7, 8, 9, 10};
    DDSURFACEDESC2 desc = offscreen<DDSURFACEDESC2>(4, 6, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY), locked = {};
    desc.dwFlags |= DDSD_LPSURFACE | DDSD_PITCH;
    desc.lpSurface = pixels, desc.lPitch = 16;
    IDirectDrawSurface7 *surface = NULL, *video = NULL;
    CHECK(draw->CreateSurface(&desc, &surface, NULL) == DD_OK);
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx, fx.dwFillColor = 0x123456;
    CHECK(surface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx) == DD_OK && pixels[0] == 0x123456 && pixels[23] == 0x123456);
    locked.dwSize = sizeof locked;
    CHECK(surface->Lock(NULL, &locked, 0, NULL) == DD_OK && locked.lpSurface == pixels && locked.lPitch == 16);
    DDSURFACEDESC2 next = {};
    next.dwSize = sizeof next, next.dwFlags = DDSD_LPSURFACE | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH;
    next.lpSurface = more, next.dwWidth = next.dwHeight = 2, next.lPitch = 8;
    CHECK(surface->SetSurfaceDesc(&next, 0) == DDERR_SURFACEBUSY && surface->Unlock(NULL) == DD_OK);
    CHECK(surface->SetSurfaceDesc(&next, 1) == DDERR_INVALIDPARAMS && surface->SetSurfaceDesc(&next, 0) == DD_OK);
    CHECK(surface->GetSurfaceDesc(&locked) == DD_OK && locked.dwWidth == 2 && locked.dwHeight == 2 && locked.lPitch == 8);
    CHECK(surface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx) == DD_OK && more[3] == 0x123456);
    next.dwFlags = DDSD_LPSURFACE | DDSD_WIDTH; /* a width without a pitch */
    next.dwWidth = 1;
    CHECK(surface->SetSurfaceDesc(&next, 0) == DDERR_INVALIDPARAMS);
    next.dwFlags = DDSD_CAPS;
    CHECK(surface->SetSurfaceDesc(&next, 0) == DDERR_INVALIDCAPS);
    desc = offscreen<DDSURFACEDESC2>(4, 6);
    CHECK(draw->CreateSurface(&desc, &video, NULL) == DD_OK);
    next.dwFlags = DDSD_LPSURFACE, next.lpSurface = pixels;
    CHECK(video->SetSurfaceDesc(&next, 0) == DDERR_INVALIDSURFACETYPE);
    CHECK(video->Release() == 0 && surface->Release() == 0);

    HDC dc = NULL;
    CHECK(draw->CreateSurface(&desc, &surface, NULL) == DD_OK && surface->GetDC(&dc) == DD_OK);
    CHECK(draw->GetSurfaceFromDC(dc, &video) == DD_OK && video == surface && surface->Release() == 1);
    CHECK(surface->ReleaseDC(dc) == DD_OK && draw->GetSurfaceFromDC(dc, &video) == DDERR_NOTFOUND && !video);
    CHECK(surface->Release() == 0);
    return 0;
}

static int locks(IDirectDraw7 *draw)
{
    DDSURFACEDESC2 desc = offscreen<DDSURFACEDESC2>(16, 16), one = {}, two = {};
    one.dwSize = two.dwSize = sizeof one;
    IDirectDrawSurface7 *surface = NULL;
    RECT top = {0, 0, 16, 4}, middle = {4, 6, 8, 8}, across = {0, 3, 4, 7};
    CHECK(draw->CreateSurface(&desc, &surface, NULL) == DD_OK);
    CHECK(surface->Lock(&top, &one, 0, NULL) == DD_OK && surface->Lock(&middle, &two, 0, NULL) == DD_OK);
    CHECK(static_cast<BYTE *>(two.lpSurface) - static_cast<BYTE *>(one.lpSurface) == 6 * one.lPitch + 4 * 4);
    CHECK(surface->Lock(&across, &desc, 0, NULL) == DDERR_SURFACEBUSY && surface->Unlock(&across) == DDERR_INVALIDRECT);
    CHECK(surface->Unlock(&top) == DD_OK && surface->Lock(&top, &one, 0, NULL) == DD_OK);
    CHECK(surface->Unlock(&top) == DD_OK && surface->Unlock(&middle) == DD_OK && surface->Unlock(NULL) == DDERR_NOTLOCKED);

    /* Before version 4 the place of the pixels tells which. */
    IDirectDrawSurface *old = as<IDirectDrawSurface>(surface, IID_IDirectDrawSurface);
    DDSURFACEDESC first = {}, second = {};
    first.dwSize = second.dwSize = sizeof first;
    CHECK(old && old->Lock(&top, &first, 0, NULL) == DD_OK && old->Lock(&middle, &second, 0, NULL) == DD_OK);
    CHECK(old->Unlock(second.lpSurface) == DD_OK && old->Lock(&middle, &second, 0, NULL) == DD_OK);
    CHECK(old->Unlock(first.lpSurface) == DD_OK && old->Unlock(second.lpSurface) == DD_OK && old->Unlock(NULL) == DDERR_NOTLOCKED);
    CHECK(old->Release() == 1 && surface->Release() == 0);
    return 0;
}

static int gamma(IDirectDraw7 *draw)
{
    static DDGAMMARAMP ramp, got;
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc, desc.dwFlags = DDSD_CAPS, desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    IDirectDrawSurface7 *primary = NULL;
    CHECK(draw->CreateSurface(&desc, &primary, NULL) == DD_OK);
    IDirectDrawGammaControl *control = as<IDirectDrawGammaControl>(primary, IID_IDirectDrawGammaControl);
    CHECK(control && control->GetGammaRamp(0, &got) == DD_OK && got.red[0] == 0 && got.green[128] == 0x8080 && got.blue[255] == 0xffff);
    for (int i = 0; i < 256; ++i) ramp.red[i] = (WORD)(65535 - i * 257), ramp.green[i] = 0x1234, ramp.blue[i] = (WORD)(i * 100);
    CHECK(control->SetGammaRamp(0, &ramp) == DD_OK && control->GetGammaRamp(0, &got) == DD_OK && !memcmp(&ramp, &got, sizeof got));
    CHECK(control->SetGammaRamp(0, NULL) == DDERR_INVALIDPARAMS);
    CHECK(control->Release() == 1 && primary->Release() == 0);
    return 0;
}

/* A full-screen program's colours go through the ramp on their way to the screen, and stay as they are in the surface. */
static int shown_gamma(HWND hwnd)
{
    static DDGAMMARAMP ramp;
    void *made = NULL;
    CHECK(DirectDrawCreateEx(NULL, &made, IID_IDirectDraw7, NULL) == DD_OK);
    IDirectDraw7 *draw = static_cast<IDirectDraw7 *>(made);
    CHECK(draw->SetCooperativeLevel(hwnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK && draw->SetDisplayMode(640, 480, 32, 0, 0) == DD_OK);
    DDSURFACEDESC2 desc = {}, locked = {};
    desc.dwSize = locked.dwSize = sizeof desc, desc.dwFlags = DDSD_CAPS, desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    IDirectDrawSurface7 *primary = NULL;
    CHECK(draw->CreateSurface(&desc, &primary, NULL) == DD_OK);
    IDirectDrawGammaControl *control = as<IDirectDrawGammaControl>(primary, IID_IDirectDrawGammaControl);
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx, fx.dwFillColor = 0x102030;
    auto seen = [] {
        SDL_Surface *picture = kit_display_picture();
        DWORD color = static_cast<DWORD *>(picture->pixels)[5] & 0xffffff;
        SDL_DestroySurface(picture);
        return color;
    };
    CHECK(control && primary->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx) == DD_OK && seen() == 0x102030);
    for (int i = 0; i < 256; ++i) ramp.red[i] = (WORD)(65535 - i * 257), ramp.green[i] = 0x7700, ramp.blue[i] = (WORD)(i * 257);
    CHECK(control->SetGammaRamp(0, &ramp) == DD_OK && seen() == 0xef7730);
    CHECK(primary->Lock(NULL, &locked, 0, NULL) == DD_OK && *static_cast<DWORD *>(locked.lpSurface) == 0x102030 && primary->Unlock(NULL) == DD_OK);
    CHECK(control->Release() == 1 && primary->Release() == 0 && draw->Release() == 0);
    return 0;
}

/* The structure of a program may be one of three sizes, and nothing past its end is touched. */
static int capabilities(IDirectDraw7 *draw, bool with_3d)
{
    const DWORD sizes[] = {sizeof(DDCAPS_DX3), sizeof(DDCAPS_DX5), sizeof(DDCAPS_DX7)};
    CHECK(sizes[0] == 316 && sizes[1] == 364 && sizes[2] == 380);
    for (DWORD size : sizes) {
        DWORD room[100];
        memset(room, 0xcc, sizeof room);
        DDCAPS_DX7 *caps = reinterpret_cast<DDCAPS_DX7 *>(room);
        caps->dwSize = size;
        CHECK(draw->GetCaps(reinterpret_cast<LPDDCAPS>(caps), NULL) == DD_OK && caps->dwSize == size);
        CHECK(room[size / 4] == 0xcccccccc && room[size / 4 - 1] != 0xcccccccc);
        CHECK(caps->dwCaps & DDCAPS_BLT && caps->ddsOldCaps.dwCaps & DDSCAPS_PRIMARYSURFACE);
        CHECK(!(caps->dwCaps & DDCAPS_3D) == !with_3d && !(caps->ddsOldCaps.dwCaps & DDSCAPS_TEXTURE) == !with_3d);
        CHECK(!caps->dwZBufferBitDepths == !with_3d);
        if (size == sizeof *caps) CHECK(caps->ddsCaps.dwCaps == caps->ddsOldCaps.dwCaps && !(caps->ddsCaps.dwCaps2 & DDSCAPS2_CUBEMAP) == !with_3d);
    }
    DWORD count = 2, codes[5] = {};
    CHECK(draw->GetFourCCCodes(&count, codes) == DD_OK && count == (with_3d ? 5u : 0u));
    CHECK(codes[0] == (with_3d ? FOURCC_DXT1 : 0u) && !codes[2]);
    return 0;
}

static int devices;
static BOOL CALLBACK on_device(GUID *guid, LPSTR description, LPSTR name, LPVOID, HMONITOR monitor)
{
    devices += !guid && !monitor && !strcmp(description, "Primary Display Driver") && !strcmp(name, "display");
    return TRUE;
}
static BOOL CALLBACK on_device_w(GUID *guid, LPWSTR description, LPWSTR name, LPVOID)
{
    devices += !guid && description[0] == 'P' && name[0] == 'd' && name[7] == 0;
    return TRUE;
}
static BOOL CALLBACK on_device_ex_w(GUID *guid, LPWSTR description, LPWSTR name, LPVOID context, HMONITOR monitor)
{
    return !monitor && on_device_w(guid, description, name, context);
}

/* Direct3D's place: it sees each object the program asks for, and may refuse. */
static int wrapped[8], last_version;
static void *last_object;
static bool refuse;
static HRESULT wrap(void **object, int version)
{
    ++wrapped[version], last_version = version, last_object = *object;
    return refuse ? DDERR_NODIRECTDRAWHW : DD_OK;
}
static int hook(HWND hwnd)
{
    IDirectDraw *draw = NULL;
    IDirectDrawClipper *clipper = NULL, *inner = NULL;
    void *draw7 = NULL;
    kit_ddraw_wrap = wrap;
    CHECK(DirectDrawCreate(NULL, &draw, NULL) == DD_OK && wrapped[1] == 1 && last_object == draw);
    CHECK(DirectDrawCreateEx(NULL, &draw7, IID_IDirectDraw7, NULL) == DD_OK && wrapped[7] == 1 && last_object == draw7);
    CHECK(DirectDrawCreateClipper(0, &clipper, NULL) == DD_OK && wrapped[0] == 1 && last_object == clipper);
    CHECK(draw->CreateClipper(0, &inner, NULL) == DD_OK && wrapped[0] == 1);
    CHECK(static_cast<IDirectDraw7 *>(draw7)->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    if (capabilities(static_cast<IDirectDraw7 *>(draw7), true)) return 1;
    CHECK(inner->Release() == 0 && clipper->Release() == 0 && draw->Release() == 0 && static_cast<IUnknown *>(draw7)->Release() == 0);
    refuse = true;
    CHECK(DirectDrawCreate(NULL, &draw, NULL) == DDERR_NODIRECTDRAWHW && !draw);
    kit_ddraw_wrap = NULL;
    return 0;
}

/* Pixels where a converted program can reach them. */
static int taken, given;
static size_t most;
static void *take(size_t size) { ++taken; return size > most ? NULL : calloc(1, size); }
static void give(void *memory, size_t) { ++given, free(memory); }
static int lent_memory(IDirectDraw7 *draw)
{
    kit_take_memory = take, kit_give_memory = give, most = 1 << 24;
    DDSURFACEDESC2 desc = offscreen<DDSURFACEDESC2>(256, 256), small = offscreen<DDSURFACEDESC2>(4, 4), locked = {};
    locked.dwSize = sizeof locked;
    IDirectDrawSurface7 *surface = NULL, *pieces[40] = {};
    CHECK(draw->CreateSurface(&desc, &surface, NULL) == DD_OK && taken == 1 && surface->Release() == 0 && given == 1);
    for (IDirectDrawSurface7 *&piece : pieces) CHECK(draw->CreateSurface(&small, &piece, NULL) == DD_OK);
    CHECK(taken == 2); /* all of them out of one block */
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx, fx.dwFillColor = 0xffffffff;
    CHECK(pieces[7]->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx) == DD_OK);
    CHECK(pieces[7]->Release() == 0 && draw->CreateSurface(&small, &pieces[7], NULL) == DD_OK);
    CHECK(pieces[7]->Lock(NULL, &locked, 0, NULL) == DD_OK && *static_cast<DWORD *>(locked.lpSurface) == 0 && pieces[7]->Unlock(NULL) == DD_OK);
    for (IDirectDrawSurface7 *piece : pieces) CHECK(piece->Release() == 0);
    CHECK(taken == 2 && given == 1);
    most = 0; /* no room there */
    CHECK(draw->CreateSurface(&desc, &surface, NULL) == DD_OK && taken == 3 && surface->Release() == 0 && given == 1);
    kit_take_memory = NULL, kit_give_memory = NULL;
    return 0;
}

/* A program that loads the library itself finds all of its functions, and they are the same ones. */
static int looked_up(void)
{
    HMODULE library = LoadLibraryA("ddraw.dll");
    CHECK(library);
    static const char *const names[] = {"DirectDrawCreate", "DirectDrawCreateEx", "DirectDrawCreateClipper", "DirectDrawEnumerateA",
        "DirectDrawEnumerateW", "DirectDrawEnumerateExA", "DirectDrawEnumerateExW"};
    for (const char *name : names) CHECK(GetProcAddress(library, name));
    CHECK(GetProcAddress(library, "DirectDrawCreateEx") == (FARPROC)(void (*)(void))DirectDrawCreateEx);
    CHECK(!GetProcAddress(library, "DirectDrawNothing"));
    FreeLibrary(library);
    return 0;
}

int main(void)
{
    if (looked_up()) return 1;
    WNDCLASSA window_class = {};
    window_class.lpfnWndProc = procedure;
    window_class.lpszClassName = "test";
    RegisterClassA(&window_class);
    HWND hwnd = CreateWindowExA(0, "TEST", "test", WS_POPUP, 0, 0, 240, 280, NULL, NULL, NULL, NULL);
    CHECK(hwnd);
    if (one_object(hwnd) || own_kinds(hwnd) || lifetimes(hwnd) || two_objects(hwnd) || shown_gamma(hwnd)) return 1;

    void *made = NULL;
    CHECK(DirectDrawCreateEx(NULL, &made, IID_IDirectDraw7, NULL) == DD_OK);
    IDirectDraw7 *draw = static_cast<IDirectDraw7 *>(made);
    CHECK(draw->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    if (kept_data(draw) || own_pixels(draw) || locks(draw) || gamma(draw) || capabilities(draw, false) || lent_memory(draw)) return 1;
    CHECK(draw->Release() == 0);

    CHECK(DirectDrawEnumerateExA(on_device, NULL, DDENUM_ATTACHEDSECONDARYDEVICES) == DD_OK && devices == 1);
    CHECK(DirectDrawEnumerateW(on_device_w, NULL) == DD_OK && devices == 2);
    CHECK(DirectDrawEnumerateExW(on_device_ex_w, NULL, 0) == DD_OK && devices == 3);
    CHECK(DirectDrawEnumerateExA(NULL, NULL, 0) == DDERR_INVALIDPARAMS && DirectDrawEnumerateExA(on_device, NULL, 0x80) == DDERR_INVALIDPARAMS);
    if (hook(hwnd)) return 1;
    DestroyWindow(hwnd);
    return 0;
}
