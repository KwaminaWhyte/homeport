/* What films and careless programs ask of DirectDraw: surfaces in YUV, copies from one format of colours to another, and surfaces that
 * share their memory. The colours are worked out from Microsoft's formulas for BT.601. */
#include <ddraw.h>
#include <initializer_list>
#include <stdio.h>
#include <string.h>

extern "C" const char kit_program_name[] = "ddraw_films_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }
typedef IDirectDrawSurface7 S7;

static DDPIXELFORMAT rgb(DWORD bits, DWORD red, DWORD green, DWORD blue, DWORD alpha = 0)
{
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format, format.dwFlags = DDPF_RGB | (alpha ? DDPF_ALPHAPIXELS : 0), format.dwRGBBitCount = bits;
    format.dwRBitMask = red, format.dwGBitMask = green, format.dwBBitMask = blue, format.dwRGBAlphaBitMask = alpha;
    return format;
}
static DDPIXELFORMAT film(DWORD code, DWORD bits)
{
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format, format.dwFlags = DDPF_FOURCC, format.dwFourCC = code, format.dwYUVBitCount = bits;
    return format;
}
static S7 *make(IDirectDraw7 *draw, DWORD width, DWORD height, const DDPIXELFORMAT &format, DWORD caps = DDSCAPS_OFFSCREENPLAIN)
{
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc, desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    desc.dwWidth = width, desc.dwHeight = height, desc.ddsCaps.dwCaps = caps, desc.ddpfPixelFormat = format;
    S7 *made = NULL;
    return draw->CreateSurface(&desc, &made, NULL) == DD_OK ? made : NULL;
}
static BYTE *open(S7 *surface, LONG *pitch)
{
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    if (surface->Lock(NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK) return NULL;
    if (!(desc.dwFlags & DDSD_PITCH)) return NULL;
    *pitch = desc.lPitch;
    return static_cast<BYTE *>(desc.lpSurface);
}
static DWORD at(S7 *surface, int x, int y, int bytes)
{
    LONG pitch = 0;
    DWORD value = 0;
    const BYTE *pixels = open(surface, &pitch);
    if (!pixels) return 0xdeadbeef;
    memcpy(&value, pixels + y * pitch + x * bytes, (size_t)bytes);
    surface->Unlock(NULL);
    return value;
}
static HRESULT fill(S7 *surface, DWORD color)
{
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx, fx.dwFillColor = color;
    return surface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
}

enum : DWORD { RED = 0xfe0000, GREEN = 0x00ff01, BLUE = 0x0000fe }; /* as the whole numbers give them */
static const DDPIXELFORMAT XRGB = rgb(32, 0xff0000, 0xff00, 0xff), ARGB = rgb(32, 0xff0000, 0xff00, 0xff, 0xff000000), RGB565 = rgb(16, 0xf800, 0x7e0, 0x1f),
                           RGB555 = rgb(16, 0x7c00, 0x3e0, 0x1f), RGB24 = rgb(24, 0xff0000, 0xff00, 0xff);

static bool alike(DWORD a, DWORD b)
{
    for (int i = 0; i < 24; i += 8) if (abs((int)(a >> i & 255) - (int)(b >> i & 255)) > 2) return false;
    return true;
}

static int films(IDirectDraw7 *draw)
{
    /* Red, green, blue and white, two pixels of each: brightness and the differences to blue and red. */
    static const BYTE yuv[4][3] = {{82, 90, 240}, {145, 54, 34}, {41, 240, 110}, {235, 128, 128}};
    static const DWORD colors[4] = {RED, GREEN, BLUE, 0xffffff};
    static const struct { DWORD code; int y, u, v; } packed[] = {{FOURCC_YUY2, 0, 1, 3}, {FOURCC_UYVY, 1, 0, 2}, {FOURCC_YVYU, 0, 3, 1}};
    S7 *shown = make(draw, 8, 4, XRGB), *small = make(draw, 8, 4, RGB565);
    CHECK(shown && small);
    LONG pitch = 0;
    for (const auto &format : packed) {
        S7 *from = make(draw, 8, 4, film(format.code, 16)), *other = make(draw, 8, 4, film(format.code, 16));
        CHECK(from && other);
        BYTE *pixels = open(from, &pitch);
        CHECK(pixels && pitch >= 16);
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
            BYTE *pair = pixels + y * pitch + x * 4;
            const BYTE *color = yuv[(x + y) % 4];
            pair[format.y] = pair[format.y + 2] = color[0], pair[format.u] = color[1], pair[format.v] = color[2];
        }
        CHECK(from->Unlock(NULL) == DD_OK && shown->Blt(NULL, from, NULL, DDBLT_WAIT, NULL) == DD_OK);
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 8; ++x) CHECK(alike(at(shown, x, y, 4), colors[(x / 2 + y) % 4]));
        /* Between two of the same kind the bytes are copied, in whole pairs. */
        RECT pairs = {2, 1, 6, 3}, odd = {1, 0, 3, 1};
        CHECK(fill(other, 0) == DD_OK && other->Blt(&pairs, from, &pairs, 0, NULL) == DD_OK && other->Blt(&odd, from, &odd, 0, NULL) == DDERR_INVALIDRECT);
        CHECK(at(other, 2, 1, 2) == at(from, 2, 1, 2) && at(other, 5, 2, 2) == at(from, 5, 2, 2) && !at(other, 1, 1, 2) && !at(other, 6, 2, 2));
        /* Larger, a part of it, into 16 bits. */
        RECT half = {0, 0, 4, 2};
        CHECK(small->Blt(NULL, from, &half, 0, NULL) == DD_OK && at(small, 0, 0, 2) == 0xf800 && at(small, 3, 1, 2) == 0xf800 && at(small, 4, 0, 2) == 0x07e0 && at(small, 7, 3, 2) == 0x001f);
        HDC dc = NULL;
        CHECK(from->GetDC(&dc) == DDERR_CANTCREATEDC && from->Blt(NULL, shown, NULL, 0, NULL) == DDERR_UNSUPPORTED);
        CHECK(from->Release() == 0 && other->Release() == 0);
    }
    /* Brightness, and behind it the differences for four pixels each: to red first in YV12, to blue first in the others. */
    for (const DWORD code : {FOURCC_YV12, FOURCC_IYUV, FOURCC_I420}) {
        S7 *from = make(draw, 8, 4, film(code, 12)), *other = make(draw, 8, 4, film(code, 12));
        CHECK(from && other);
        BYTE *pixels = open(from, &pitch);
        CHECK(pixels && pitch >= 8);
        BYTE *first = pixels + pitch * 4, *second = first + pitch / 2 * 2;
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 8; ++x) {
            const BYTE *color = yuv[(x / 2 + y / 2) % 4];
            pixels[y * pitch + x] = color[0];
            first[y / 2 * (pitch / 2) + x / 2] = color[code == FOURCC_YV12 ? 2 : 1], second[y / 2 * (pitch / 2) + x / 2] = color[code == FOURCC_YV12 ? 1 : 2];
        }
        CHECK(from->Unlock(NULL) == DD_OK && other->Blt(NULL, from, NULL, 0, NULL) == DD_OK && shown->Blt(NULL, other, NULL, 0, NULL) == DD_OK);
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 8; ++x) CHECK(alike(at(shown, x, y, 4), colors[(x / 2 + y / 2) % 4]));
        DDPIXELFORMAT got = {};
        got.dwSize = sizeof got;
        CHECK(from->GetPixelFormat(&got) == DD_OK && got.dwFourCC == code && got.dwYUVBitCount == 12 && from->Release() == 0 && other->Release() == 0);
    }
    CHECK(!make(draw, 8, 8, film(FOURCC_YUY2, 16), DDSCAPS_TEXTURE) && !make(draw, 8, 8, film(MAKEFOURCC('A', 'B', 'C', 'D'), 16)));
    DDCAPS caps = {};
    caps.dwSize = sizeof caps;
    CHECK(draw->GetCaps(&caps, NULL) == DD_OK && caps.dwCaps & DDCAPS_BLTFOURCC && !(caps.dwCaps & DDCAPS_OVERLAY) && caps.dwNumFourCCCodes >= 6);
    CHECK(shown->Release() == 0 && small->Release() == 0);
    return 0;
}

static int formats(IDirectDraw7 *draw)
{
    S7 *wide = make(draw, 4, 2, XRGB), *narrow = make(draw, 4, 2, RGB565), *older = make(draw, 4, 2, RGB555), *three = make(draw, 4, 2, RGB24), *clear = make(draw, 4, 2, ARGB);
    CHECK(wide && narrow && older && three && clear);
    LONG pitch = 0;
    BYTE *pixels = open(wide, &pitch);
    static const DWORD row[4] = {0xff0000, 0x00ff00, 0x0000ff, 0xffffff};
    CHECK(pixels);
    memcpy(pixels, row, 16), memcpy(pixels + pitch, row, 16);
    CHECK(wide->Unlock(NULL) == DD_OK);
    CHECK(narrow->Blt(NULL, wide, NULL, 0, NULL) == DD_OK && at(narrow, 0, 0, 2) == 0xf800 && at(narrow, 1, 1, 2) == 0x07e0 && at(narrow, 3, 1, 2) == 0xffff);
    CHECK(older->BltFast(0, 0, narrow, NULL, 0) == DD_OK && at(older, 0, 0, 2) == 0x7c00 && at(older, 1, 0, 2) == 0x03e0 && at(older, 2, 1, 2) == 0x001f);
    CHECK(three->Blt(NULL, older, NULL, 0, NULL) == DD_OK && at(three, 0, 0, 3) == 0xff0000 && at(three, 3, 1, 3) == 0xffffff);
    CHECK(clear->Blt(NULL, three, NULL, 0, NULL) == DD_OK && at(clear, 2, 0, 4) == 0xff0000ff);

    /* Keys: the source's in its own format, the destination's in the other one. */
    DDCOLORKEY green = {0x07e0, 0x07e0};
    CHECK(fill(wide, 0x123456) == DD_OK && narrow->SetColorKey(DDCKEY_SRCBLT, &green) == DD_OK && wide->Blt(NULL, narrow, NULL, DDBLT_KEYSRC, NULL) == DD_OK);
    CHECK(at(wide, 0, 0, 4) == 0xff0000 && at(wide, 1, 0, 4) == 0x123456 && at(wide, 2, 1, 4) == 0x0000ff);
    DDCOLORKEY there = {0x123456, 0x123456};
    CHECK(wide->SetColorKey(DDCKEY_DESTBLT, &there) == DD_OK && fill(narrow, 0x001f) == DD_OK && wide->Blt(NULL, narrow, NULL, DDBLT_KEYDEST, NULL) == DD_OK);
    CHECK(at(wide, 0, 0, 4) == 0xff0000 && at(wide, 1, 0, 4) == 0x0000ff);
    /* A part, turned round. */
    pixels = open(narrow, &pitch);
    CHECK(pixels);
    for (int x = 0; x < 4; ++x) ((WORD *)(void *)pixels)[x] = (WORD)(x + 1), ((WORD *)(void *)(pixels + pitch))[x] = 0xf800;
    CHECK(narrow->Unlock(NULL) == DD_OK);
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx, fx.dwDDFX = DDBLTFX_MIRRORLEFTRIGHT;
    RECT from = {1, 0, 4, 1}, to = {0, 1, 3, 2};
    CHECK(older->Blt(&to, narrow, &from, DDBLT_DDFX, &fx) == DD_OK && at(older, 0, 1, 2) == 4 && at(older, 2, 1, 2) == 2 && at(older, 3, 1, 2) == 0x7fff);
    CHECK(wide->Release() == 0 && narrow->Release() == 0 && older->Release() == 0 && three->Release() == 0 && clear->Release() == 0);
    return 0;
}

static int duplicates(IDirectDraw7 *draw)
{
    S7 *one = make(draw, 4, 4, RGB565), *two = NULL, *none = one;
    CHECK(one && draw->DuplicateSurface(one, &two) == DD_OK && two && two != one);
    CHECK(fill(one, 0x1234) == DD_OK && at(two, 3, 3, 2) == 0x1234 && fill(two, 0x4321) == DD_OK && at(one, 0, 0, 2) == 0x4321);
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    CHECK(two->GetSurfaceDesc(&desc) == DD_OK && desc.dwWidth == 4 && desc.dwHeight == 4 && desc.ddpfPixelFormat.dwRGBBitCount == 16);
    CHECK(one->Release() == 0 && at(two, 1, 1, 2) == 0x4321 && two->Release() == 0); /* the last one takes the memory along */
    DDSURFACEDESC2 primary = {};
    primary.dwSize = sizeof primary, primary.dwFlags = DDSD_CAPS, primary.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    CHECK(draw->CreateSurface(&primary, &one, NULL) == DD_OK && draw->DuplicateSurface(one, &none) == DDERR_CANTDUPLICATE && !none && one->Release() == 0);
    CHECK(draw->DuplicateSurface(NULL, &none) == DDERR_INVALIDPARAMS);
    return 0;
}

int main(void)
{
    WNDCLASSA kind = {};
    kind.lpfnWndProc = procedure, kind.lpszClassName = "films";
    RegisterClassA(&kind);
    HWND hwnd = CreateWindowExA(0, "films", "films", WS_POPUP, 0, 0, 64, 64, NULL, NULL, NULL, NULL);
    IDirectDraw7 *draw = NULL;
    CHECK(DirectDrawCreateEx(NULL, reinterpret_cast<void **>(&draw), IID_IDirectDraw7, NULL) == DD_OK && draw->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    if (films(draw) || formats(draw) || duplicates(draw)) return 1;
    CHECK(draw->Release() == 0);
    DestroyWindow(hwnd);
    return 0;
}
