/* The surfaces Direct3D draws with: depth buffers, mip chains, cube maps, managed textures, and their pixel formats. */
#include <ddraw.h>
#include <stdio.h>
#include <vector>

#include "../../kit/include_d3d7/d3d.h"
#include "../../kit/src/ddraw/kit_ddraw.h"

extern "C" const char kit_program_name[] = "ddraw_3d_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }

typedef IDirectDrawSurface7 S7;

static DDPIXELFORMAT pixels(DWORD flags, DWORD bits, DWORD red, DWORD green, DWORD blue, DWORD alpha)
{
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format, format.dwFlags = flags, format.dwRGBBitCount = bits;
    format.dwRBitMask = red, format.dwGBitMask = green, format.dwBBitMask = blue, format.dwRGBAlphaBitMask = alpha;
    return format;
}
static DDPIXELFORMAT fourcc(DWORD code)
{
    DDPIXELFORMAT format = pixels(DDPF_FOURCC, 0, 0, 0, 0, 0);
    format.dwFourCC = code;
    return format;
}
static const DDPIXELFORMAT RGB565 = pixels(DDPF_RGB, 16, 0xf800, 0x07e0, 0x001f, 0);
static const DDPIXELFORMAT ARGB8888 = pixels(DDPF_RGB | DDPF_ALPHAPIXELS, 32, 0xff0000, 0xff00, 0xff, 0xff000000);
static const DDPIXELFORMAT Z16 = pixels(DDPF_ZBUFFER, 16, 0, 0xffff, 0, 0);
static const DDPIXELFORMAT Z24S8 = pixels(DDPF_ZBUFFER | DDPF_STENCILBUFFER, 32, 8, 0x00ffffff, 0xff000000, 0);

static DDSURFACEDESC2 wanted(DWORD width, DWORD height, DWORD caps, const DDPIXELFORMAT &format, DWORD caps2 = 0)
{
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    desc.dwWidth = width, desc.dwHeight = height;
    desc.ddsCaps.dwCaps = caps, desc.ddsCaps.dwCaps2 = caps2;
    desc.ddpfPixelFormat = format;
    return desc;
}
static S7 *make(IDirectDraw7 *draw, DDSURFACEDESC2 desc)
{
    S7 *surface = NULL;
    return draw->CreateSurface(&desc, &surface, NULL) == DD_OK ? surface : NULL;
}
static HRESULT refused(IDirectDraw7 *draw, DDSURFACEDESC2 desc)
{
    S7 *surface = NULL;
    HRESULT result = draw->CreateSurface(&desc, &surface, NULL);
    if (surface) surface->Release();
    return result;
}
static DDSURFACEDESC2 told(S7 *surface)
{
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    surface->GetSurfaceDesc(&desc);
    return desc;
}
static S7 *attached(S7 *surface, DWORD caps, DWORD caps2)
{
    DDSCAPS2 want = {};
    want.dwCaps = caps, want.dwCaps2 = caps2;
    S7 *found = NULL;
    return surface->GetAttachedSurface(&want, &found) == DD_OK ? found : NULL;
}
static DWORD at(S7 *surface, int x, int y)
{
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    if (surface->Lock(NULL, &desc, DDLOCK_READONLY, NULL) != DD_OK) return 0xdeadbeef;
    const DWORD bytes = desc.ddpfPixelFormat.dwRGBBitCount / 8;
    DWORD value = 0;
    memcpy(&value, static_cast<const BYTE *>(desc.lpSurface) + y * desc.lPitch + x * (int)bytes, bytes);
    surface->Unlock(NULL);
    return value;
}
static HRESULT fill(S7 *surface, DWORD color, DWORD how = DDBLT_COLORFILL, RECT *rect = NULL)
{
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx, fx.dwFillColor = color; /* and dwFillDepth, the same place */
    return surface->Blt(rect, NULL, NULL, how, &fx);
}

struct Listed {
    std::vector<S7 *> surfaces;
};
static HRESULT CALLBACK list(LPDIRECTDRAWSURFACE7 surface, LPDDSURFACEDESC2, LPVOID context)
{
    static_cast<Listed *>(context)->surfaces.push_back(surface);
    surface->Release();
    return DDENUMRET_OK;
}
static std::vector<S7 *> attachments(S7 *surface)
{
    Listed listed;
    surface->EnumAttachedSurfaces(&listed, list);
    return listed.surfaces;
}

static int depth(IDirectDraw7 *draw)
{
    S7 *target = make(draw, wanted(64, 32, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE, RGB565));
    S7 *z = make(draw, wanted(64, 32, DDSCAPS_ZBUFFER | DDSCAPS_VIDEOMEMORY, Z16)), *next = make(draw, wanted(64, 32, DDSCAPS_ZBUFFER, Z24S8));
    CHECK(target && z && next && told(target).ddsCaps.dwCaps & DDSCAPS_3DDEVICE);
    DDSURFACEDESC2 desc = told(next);
    CHECK(desc.dwFlags & DDSD_PIXELFORMAT && desc.ddpfPixelFormat.dwFlags == (DDPF_ZBUFFER | DDPF_STENCILBUFFER));
    CHECK(desc.ddpfPixelFormat.dwZBufferBitDepth == 32 && desc.ddpfPixelFormat.dwStencilBitDepth == 8);
    CHECK(desc.ddpfPixelFormat.dwZBitMask == 0xffffff && desc.ddpfPixelFormat.dwStencilBitMask == 0xff000000);
    CHECK(refused(draw, wanted(8, 8, DDSCAPS_ZBUFFER, RGB565)) == DDERR_INVALIDPIXELFORMAT);
    CHECK(refused(draw, wanted(8, 8, DDSCAPS_OFFSCREENPLAIN, Z16)) == DDERR_INVALIDPIXELFORMAT);

    CHECK(target->DeleteAttachedSurface(0, z) == DDERR_SURFACENOTATTACHED);
    CHECK(target->AddAttachedSurface(z) == DD_OK && target->AddAttachedSurface(z) == DDERR_SURFACEALREADYATTACHED);
    S7 *found = attached(target, DDSCAPS_ZBUFFER, 0);
    CHECK(found == z && z->Release() == 2);
    CHECK(attachments(target) == std::vector<S7 *>{z});
    CHECK(target->AddAttachedSurface(next) == DD_OK && z->AddRef() == 2 && z->Release() == 1); /* the new one takes its place */
    CHECK(attachments(target) == std::vector<S7 *>{next} && next->Release() == 1);
    CHECK(z->AddAttachedSurface(target) != DD_OK && target->AddAttachedSurface(target) != DD_OK);

    /* A depth fill leaves the stencil alone, and only fills depth. */
    CHECK(fill(next, 0x55abcdef) == DD_OK && fill(next, 0x123456, DDBLT_DEPTHFILL) == DD_OK && at(next, 63, 31) == 0x55123456);
    RECT corner = {0, 0, 2, 2};
    CHECK(fill(z, 0xffff, DDBLT_DEPTHFILL) == DD_OK && fill(z, 3, DDBLT_DEPTHFILL, &corner) == DD_OK && at(z, 1, 1) == 3 && at(z, 2, 1) == 0xffff);
    CHECK(fill(target, 0, DDBLT_DEPTHFILL) == DDERR_INVALIDPARAMS);
    HDC dc = NULL;
    CHECK(z->GetDC(&dc) == DDERR_CANTCREATEDC);
    CHECK(target->DeleteAttachedSurface(0, NULL) == DD_OK && attachments(target).empty());
    CHECK(z->Release() == 0 && target->Release() == 0);

    /* Before version 4 a number of bits is enough, and is told again. */
    IDirectDraw *old = NULL;
    IDirectDrawSurface *surface = NULL, *chain[3] = {};
    CHECK(draw->QueryInterface(IID_IDirectDraw, reinterpret_cast<void **>(&old)) == DD_OK);
    const DWORD bits[] = {16, 24, 32};
    for (DWORD bit : bits) {
        DDSURFACEDESC first = {}, got = {};
        first.dwSize = got.dwSize = sizeof first;
        first.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_ZBUFFERBITDEPTH;
        first.ddsCaps.dwCaps = DDSCAPS_ZBUFFER, first.dwWidth = first.dwHeight = 8, first.dwZBufferBitDepth = bit;
        CHECK(old->CreateSurface(&first, &surface, NULL) == DD_OK && surface->GetSurfaceDesc(&got) == DD_OK);
        CHECK(got.dwFlags & DDSD_ZBUFFERBITDEPTH && got.dwZBufferBitDepth == bit && got.ddpfPixelFormat.dwFlags == DDPF_ZBUFFER);
        CHECK(got.ddpfPixelFormat.dwZBitMask == (bit == 16 ? 0xffffu : bit == 24 ? 0xffffffu : 0xffffffffu) && got.lPitch == (bit == 16 ? 16 : 32));
        CHECK(surface->Release() == 0);
    }

    /* And a program may build its flipping chain by hand. */
    for (IDirectDrawSurface *&one : chain) {
        DDSURFACEDESC plain = {};
        plain.dwSize = sizeof plain, plain.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
        plain.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN, plain.dwWidth = plain.dwHeight = 8;
        CHECK(old->CreateSurface(&plain, &one, NULL) == DD_OK);
    }
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx;
    for (DWORD i = 0; i < 3; ++i) fx.dwFillColor = i, chain[i]->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx);
    CHECK(chain[0]->Flip(NULL, 0) == DDERR_NOTFLIPPABLE);
    CHECK(chain[0]->AddAttachedSurface(chain[1]) == DD_OK && chain[1]->AddAttachedSurface(chain[2]) == DD_OK);
    CHECK(chain[2]->AddAttachedSurface(chain[1]) != DD_OK && chain[0]->Flip(NULL, 0) == DD_OK);
    S7 *front = NULL;
    CHECK(chain[0]->QueryInterface(IID_IDirectDrawSurface7, reinterpret_cast<void **>(&front)) == DD_OK && at(front, 0, 0) == 1);
    CHECK(chain[0]->Flip(NULL, 0) == DD_OK && at(front, 0, 0) == 2 && front->Release() == 1);
    CHECK(chain[0]->DeleteAttachedSurface(0, chain[1]) == DD_OK && chain[0]->Flip(NULL, 0) == DDERR_NOTFLIPPABLE);
    CHECK(chain[1]->Release() == 0 && chain[2]->Release() == 0 && chain[0]->Release() == 0 && old->Release() == 1);
    return 0;
}

static int back_buffers(IDirectDraw7 *draw)
{
    DDSURFACEDESC2 desc = wanted(16, 16, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE, RGB565);
    desc.dwFlags |= DDSD_BACKBUFFERCOUNT, desc.dwBackBufferCount = 2;
    S7 *front = make(draw, desc), *back, *third, *again;
    CHECK(front && told(front).dwBackBufferCount == 2 && (back = attached(front, DDSCAPS_BACKBUFFER, 0)) != NULL);
    CHECK(told(back).ddsCaps.dwCaps & DDSCAPS_3DDEVICE && !(told(back).dwFlags & DDSD_BACKBUFFERCOUNT));
    CHECK((third = attached(back, DDSCAPS_FLIP, 0)) != NULL && third != front && !(told(third).ddsCaps.dwCaps & DDSCAPS_BACKBUFFER));
    CHECK((again = attached(third, DDSCAPS_FLIP, 0)) == front && front->Release() == 1); /* a ring */
    CHECK(front->DeleteAttachedSurface(0, back) == DDERR_CANNOTDETACHSURFACE);
    fill(front, 1), fill(back, 2), fill(third, 3);
    CHECK(front->Flip(NULL, 0) == DD_OK && at(front, 0, 0) == 2 && at(back, 0, 0) == 3 && at(third, 0, 0) == 1);
    CHECK(front->Flip(third, 0) == DD_OK && at(front, 0, 0) == 1 && at(back, 0, 0) == 3 && at(third, 0, 0) == 2);
    CHECK(back->Flip(NULL, 0) == DDERR_NOTFLIPPABLE);

    /* One that is let go stays, as part of the chain. After the chain it is only a shell. */
    CHECK(third->Release() == 0 && at(third, 0, 0) == 2 && third->AddRef() == 1);
    CHECK(back->Release() == 0 && front->Release() == 0);
    CHECK(third->IsLost() == DDERR_SURFACELOST && fill(third, 1) == DDERR_SURFACELOST && third->Flip(NULL, 0) == DDERR_SURFACELOST);
    void *none;
    CHECK(third->GetDDInterface(&none) == DDERR_INVALIDOBJECT && third->Release() == 0);
    return 0;
}

static int mip_maps(IDirectDraw7 *draw)
{
    const DWORD chain = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
    S7 *top = make(draw, wanted(32, 8, chain, RGB565));
    CHECK(top && told(top).dwFlags & DDSD_MIPMAPCOUNT && told(top).dwMipMapCount == 6 && !(told(top).ddsCaps.dwCaps2 & DDSCAPS2_MIPMAPSUBLEVEL));
    DWORD width = 32, height = 8, left = 6;
    for (S7 *level = top; level; level = attached(level, DDSCAPS_TEXTURE | DDSCAPS_MIPMAP, 0)) {
        DDSURFACEDESC2 desc = told(level);
        CHECK(desc.dwWidth == width && desc.dwHeight == height && desc.dwMipMapCount == left--);
        CHECK(fill(level, width) == DD_OK && at(level, (int)width - 1, (int)height - 1) == width);
        if (level != top) CHECK(desc.ddsCaps.dwCaps2 & DDSCAPS2_MIPMAPSUBLEVEL && level->Release() == 0);
        CHECK(attachments(level).size() == (width > 1 ? 1u : 0u));
        width = width > 1 ? width / 2 : 1, height = height > 1 ? height / 2 : 1;
    }
    CHECK(left == 0);

    DDSURFACEDESC2 desc = wanted(32, 32, chain, RGB565);
    desc.dwFlags |= DDSD_MIPMAPCOUNT, desc.dwMipMapCount = 3;
    S7 *counted = make(draw, desc), *second, *last;
    CHECK(counted && (second = attached(counted, DDSCAPS_MIPMAP, 0)) && (last = attached(second, DDSCAPS_MIPMAP, 0)));
    CHECK(told(last).dwWidth == 8 && told(last).dwMipMapCount == 1 && !attached(last, DDSCAPS_MIPMAP, 0));
    CHECK(second->Release() == 0 && last->Release() == 0);
    desc.dwMipMapCount = 0;
    CHECK(refused(draw, desc) == DDERR_INVALIDPARAMS);
    CHECK(refused(draw, wanted(8, 8, DDSCAPS_MIPMAP | DDSCAPS_COMPLEX, RGB565)) == DDERR_INVALIDCAPS);
    S7 *single = make(draw, wanted(32, 8, DDSCAPS_TEXTURE | DDSCAPS_MIPMAP, RGB565));
    CHECK(single && told(single).dwMipMapCount == 1 && attachments(single).empty() && single->Release() == 0);
    CHECK(counted->Release() == 0 && top->Release() == 0);
    return 0;
}

static int cube_maps(IDirectDraw7 *draw)
{
    const DWORD chain = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX, all = DDSCAPS2_CUBEMAP | DDSCAPS2_CUBEMAP_ALLFACES;
    S7 *root = make(draw, wanted(8, 8, chain, ARGB8888, all));
    CHECK(root && (told(root).ddsCaps.dwCaps2 & all) == (DDSCAPS2_CUBEMAP | DDSCAPS2_CUBEMAP_POSITIVEX));
    std::vector<S7 *> on_root = attachments(root);
    CHECK(on_root.size() == 6 && told(on_root[0]).ddsCaps.dwCaps2 & DDSCAPS2_MIPMAPSUBLEVEL);
    DWORD number = 1;
    for (DWORD face = DDSCAPS2_CUBEMAP_NEGATIVEX; face <= DDSCAPS2_CUBEMAP_NEGATIVEZ; face <<= 1, ++number) {
        S7 *side = attached(root, 0, DDSCAPS2_CUBEMAP | face), *level;
        CHECK(side && side == on_root[number] && (told(side).ddsCaps.dwCaps2 & all) == (DDSCAPS2_CUBEMAP | face) && told(side).dwMipMapCount == 4);
        CHECK((level = attached(side, 0, DDSCAPS2_MIPMAPSUBLEVEL)) && told(level).dwWidth == 4 && !(told(level).ddsCaps.dwCaps2 & all));
        CHECK(fill(level, number) == DD_OK && at(level, 3, 3) == number && level->Release() == 0 && side->Release() == 0);
    }
    CHECK(root->Release() == 0);
    S7 *some = make(draw, wanted(8, 8, DDSCAPS_TEXTURE | DDSCAPS_COMPLEX, ARGB8888, DDSCAPS2_CUBEMAP | DDSCAPS2_CUBEMAP_POSITIVEY | DDSCAPS2_CUBEMAP_NEGATIVEZ));
    CHECK(some && told(some).ddsCaps.dwCaps2 & DDSCAPS2_CUBEMAP_POSITIVEY && attachments(some).size() == 1 && some->Release() == 0);
    CHECK(refused(draw, wanted(8, 4, chain, ARGB8888, all)) == DDERR_INVALIDPARAMS);
    CHECK(refused(draw, wanted(8, 8, chain, ARGB8888, DDSCAPS2_CUBEMAP)) == DDERR_INVALIDPARAMS);
    CHECK(refused(draw, wanted(8, 8, DDSCAPS_TEXTURE, ARGB8888, all)) == DDERR_INVALIDCAPS);
    return 0;
}

static int managed(IDirectDraw7 *draw)
{
    const DWORD chain = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
    DWORD value = 9;
    S7 *texture = make(draw, wanted(16, 16, chain, RGB565, DDSCAPS2_TEXTUREMANAGE)), *level, *plain = make(draw, wanted(16, 16, chain, RGB565));
    CHECK(texture && plain && told(texture).ddsCaps.dwCaps & DDSCAPS_SYSTEMMEMORY && told(plain).ddsCaps.dwCaps & DDSCAPS_VIDEOMEMORY);
    CHECK(texture->GetPriority(&value) == DD_OK && value == 0 && texture->SetPriority(5) == DD_OK && texture->GetPriority(&value) == DD_OK && value == 5);
    CHECK(texture->SetLOD(2) == DD_OK && texture->GetLOD(&value) == DD_OK && value == 2 && texture->SetLOD(5) == DDERR_INVALIDPARAMS);
    CHECK((level = attached(texture, DDSCAPS_MIPMAP, 0)) && level->SetLOD(1) == DDERR_INVALIDOBJECT && level->Release() == 0);
    CHECK(plain->SetPriority(1) == DDERR_INVALIDOBJECT && plain->GetLOD(&value) == DDERR_INVALIDOBJECT);
    CHECK(refused(draw, wanted(8, 8, DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY, RGB565, DDSCAPS2_TEXTUREMANAGE)) == DDERR_INVALIDCAPS);
    CHECK(refused(draw, wanted(8, 8, DDSCAPS_OFFSCREENPLAIN, RGB565, DDSCAPS2_TEXTUREMANAGE)) == DDERR_INVALIDCAPS);
    CHECK(texture->Release() == 0 && plain->Release() == 0);
    return 0;
}

static int formats(IDirectDraw7 *draw)
{
    const DWORD rgba = DDPF_RGB | DDPF_ALPHAPIXELS;
    const DDPIXELFORMAT known[] = {
        RGB565, ARGB8888, pixels(DDPF_RGB, 16, 0x7c00, 0x3e0, 0x1f, 0), pixels(rgba, 16, 0x7c00, 0x3e0, 0x1f, 0x8000),
        pixels(rgba, 16, 0xf00, 0xf0, 0xf, 0xf000), pixels(DDPF_RGB, 24, 0xff0000, 0xff00, 0xff, 0), pixels(DDPF_RGB, 32, 0xff0000, 0xff00, 0xff, 0),
        pixels(DDPF_RGB, 8, 0xe0, 0x1c, 0x03, 0), pixels(rgba, 16, 0xe0, 0x1c, 0x03, 0xff00), pixels(DDPF_RGB | DDPF_PALETTEINDEXED8, 8, 0, 0, 0, 0),
        pixels(DDPF_LUMINANCE, 8, 0xff, 0, 0, 0), pixels(DDPF_LUMINANCE | DDPF_ALPHAPIXELS, 16, 0xff, 0, 0, 0xff00),
        pixels(DDPF_LUMINANCE | DDPF_ALPHAPIXELS, 8, 0x0f, 0, 0, 0xf0), pixels(DDPF_BUMPDUDV, 16, 0xff, 0xff00, 0, 0),
        pixels(DDPF_BUMPDUDV | DDPF_BUMPLUMINANCE, 16, 0x1f, 0x3e0, 0xfc00, 0), pixels(DDPF_BUMPDUDV | DDPF_BUMPLUMINANCE, 32, 0xff, 0xff00, 0xff0000, 0)};
    for (const DDPIXELFORMAT &format : known) {
        S7 *one = make(draw, wanted(6, 5, DDSCAPS_TEXTURE, format)), *two = make(draw, wanted(6, 5, DDSCAPS_TEXTURE, format));
        CHECK(one && two);
        DDPIXELFORMAT got = {};
        got.dwSize = sizeof got;
        CHECK(one->GetPixelFormat(&got) == DD_OK && !memcmp(&got, &format, sizeof got));
        const DWORD value = 0xa5c3b796u & (0xffffffffu >> (32 - format.dwRGBBitCount));
        CHECK(fill(one, value) == DD_OK && two->BltFast(0, 0, one, NULL, 0) == DD_OK && at(two, 5, 4) == value);
        CHECK(one->Release() == 0 && two->Release() == 0);
    }
    CHECK(refused(draw, wanted(8, 8, DDSCAPS_TEXTURE, fourcc(MAKEFOURCC('Y', 'U', 'Y', '2')))) == DDERR_INVALIDPIXELFORMAT);

    /* 332 is seen through GDI as colours, not as palette numbers. */
    S7 *small = make(draw, wanted(4, 4, DDSCAPS_OFFSCREENPLAIN, known[7]));
    HDC dc = NULL;
    CHECK(small && fill(small, 0xe0) == DD_OK && small->GetDC(&dc) == DD_OK && GetPixel(dc, 1, 1) == RGB(255, 0, 0));
    SetPixel(dc, 2, 2, RGB(0, 0, 255));
    CHECK(small->ReleaseDC(dc) == DD_OK && at(small, 2, 2) == 0x03 && at(small, 1, 1) == 0xe0);
    PALETTEENTRY colors[256] = {};
    colors[3] = {255, 255, 0, 0};
    IDirectDrawPalette *palette = NULL, *nibbles = NULL, *got = NULL;
    CHECK(draw->CreatePalette(DDPCAPS_8BIT | DDPCAPS_ALLOW256, colors, &palette, NULL) == DD_OK);
    CHECK(small->SetPalette(palette) == DDERR_INVALIDPIXELFORMAT && small->Release() == 0);

    /* A texture's palette serves its smaller levels too. */
    S7 *indexed = make(draw, wanted(4, 4, DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX, known[9])), *level;
    CHECK(indexed && indexed->SetPalette(palette) == DD_OK && (level = attached(indexed, DDSCAPS_MIPMAP, 0)));
    CHECK(fill(level, 3) == DD_OK && level->GetDC(&dc) == DD_OK && GetPixel(dc, 0, 0) == RGB(255, 255, 0) && level->ReleaseDC(dc) == DD_OK);
    CHECK(level->Release() == 0 && indexed->Release() == 0 && palette->Release() == 0);

    /* Two pixels to a byte: copied, not drawn on. */
    const DDPIXELFORMAT four = pixels(DDPF_RGB | DDPF_PALETTEINDEXED4, 4, 0, 0, 0, 0);
    S7 *one = make(draw, wanted(5, 2, DDSCAPS_TEXTURE, four)), *two = make(draw, wanted(5, 2, DDSCAPS_TEXTURE, four));
    DDSURFACEDESC2 locked = {};
    locked.dwSize = sizeof locked;
    CHECK(one && two && draw->CreatePalette(DDPCAPS_4BIT, colors, &nibbles, NULL) == DD_OK && one->SetPalette(nibbles) == DD_OK);
    CHECK(nibbles->GetEntries(0, 0, 17, colors) == DDERR_INVALIDPARAMS && nibbles->GetEntries(0, 0, 16, colors) == DD_OK);
    CHECK(one->GetPalette(&got) == DD_OK && got == nibbles && nibbles->Release() == 2 && nibbles->Release() == 1);
    CHECK(one->Lock(NULL, &locked, 0, NULL) == DD_OK && locked.lPitch >= 3);
    memset(locked.lpSurface, 0x42, (size_t)locked.lPitch * 2);
    CHECK(one->Unlock(NULL) == DD_OK && two->BltFast(0, 0, one, NULL, 0) == DD_OK && two->Lock(NULL, &locked, 0, NULL) == DD_OK);
    CHECK(static_cast<BYTE *>(locked.lpSurface)[locked.lPitch + 2] == 0x42 && two->Unlock(NULL) == DD_OK);
    CHECK(fill(one, 1) == DDERR_UNSUPPORTED && one->GetDC(&dc) == DDERR_CANTCREATEDC && one->Release() == 0 && two->Release() == 0);
    return 0;
}

static int compressed(IDirectDraw7 *draw)
{
    /* Red and blue, and what lies between: a row of each of the four. Then the same with alpha in front of it. */
    const BYTE colors[8] = {0x00, 0xf8, 0x1f, 0x00, 0x00, 0x55, 0xaa, 0xff};
    const BYTE plain[8] = {0x10, 0x32, 0x54, 0x76, 0x98, 0xba, 0xdc, 0xfe}, stepped[8] = {255, 0, 0x88, 0xc6, 0xfa, 0x88, 0xc6, 0xfa};
    const DWORD codes[] = {FOURCC_DXT1, FOURCC_DXT2, FOURCC_DXT3, FOURCC_DXT4, FOURCC_DXT5};
    for (DWORD code : codes) {
        const DWORD block = code == FOURCC_DXT1 ? 8 : 16;
        S7 *one = make(draw, wanted(10, 6, DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX, fourcc(code)));
        S7 *two = make(draw, wanted(10, 6, DDSCAPS_TEXTURE, fourcc(code))), *shown = make(draw, wanted(10, 6, DDSCAPS_OFFSCREENPLAIN, ARGB8888));
        CHECK(one && two && shown);
        DDSURFACEDESC2 desc = told(one), locked = {};
        CHECK(desc.dwFlags & DDSD_LINEARSIZE && !(desc.dwFlags & DDSD_PITCH) && desc.dwLinearSize == 3 * 2 * block);
        CHECK(desc.ddpfPixelFormat.dwFlags == DDPF_FOURCC && desc.ddpfPixelFormat.dwFourCC == code && desc.dwMipMapCount == 4);
        locked.dwSize = sizeof locked;
        CHECK(one->Lock(NULL, &locked, 0, NULL) == DD_OK);
        BYTE *bytes = static_cast<BYTE *>(locked.lpSurface);
        for (DWORD i = 0; i < 6; ++i, bytes += block) {
            if (block == 16) memcpy(bytes, code <= FOURCC_DXT3 ? plain : stepped, 8);
            memcpy(bytes + block - 8, colors, 8);
        }
        CHECK(one->Unlock(NULL) == DD_OK && two->BltFast(0, 0, one, NULL, 0) == DD_OK && two->Lock(NULL, &locked, 0, NULL) == DD_OK);
        CHECK(!memcmp(static_cast<BYTE *>(locked.lpSurface) + 6 * block - 8, colors, 8) && two->Unlock(NULL) == DD_OK);
        CHECK(shown->Blt(NULL, two, NULL, 0, NULL) == DD_OK);
        const DWORD row[4] = {0xff0000, 0x0000ff, 0xaa0055, 0x5500aa};
        for (int y = 0; y < 4; ++y) CHECK((at(shown, 9, y) & 0xffffff) == row[y]);
        const DWORD alpha = at(shown, 1, 0) >> 24, later = at(shown, 0, 5) >> 24;
        if (code == FOURCC_DXT1) CHECK(alpha == 255 && later == 255);
        else if (code <= FOURCC_DXT3) CHECK(alpha == 0x11 && later == 0x44);
        else CHECK(alpha == 0 + 0x00 && at(shown, 0, 0) >> 24 == 255 && at(shown, 2, 0) >> 24 == 255 * 6 / 7);
        RECT part = {4, 0, 8, 4}, uneven = {1, 0, 5, 4};
        CHECK(one->BltFast(0, 0, two, &part, 0) == DD_OK && one->BltFast(0, 0, two, &uneven, 0) == DDERR_INVALIDRECT);
        CHECK(one->Release() == 0 && two->Release() == 0 && shown->Release() == 0);
    }

    /* Three colours and nothing, when the first is not the larger. */
    const BYTE clear[8] = {0x1f, 0x00, 0x00, 0xf8, 0x00, 0x55, 0xaa, 0xff};
    S7 *one = make(draw, wanted(4, 4, DDSCAPS_TEXTURE, fourcc(FOURCC_DXT1))), *shown = make(draw, wanted(4, 4, DDSCAPS_TEXTURE, ARGB8888));
    DDSURFACEDESC2 locked = {};
    locked.dwSize = sizeof locked;
    CHECK(one && shown && one->Lock(NULL, &locked, 0, NULL) == DD_OK);
    memcpy(locked.lpSurface, clear, 8);
    CHECK(one->Unlock(NULL) == DD_OK && shown->Blt(NULL, one, NULL, 0, NULL) == DD_OK);
    CHECK(at(shown, 0, 0) == 0xff0000ff && at(shown, 0, 1) == 0xffff0000 && at(shown, 0, 2) == 0xff7f007f && at(shown, 0, 3) == 0);
    CHECK(one->Release() == 0 && shown->Release() == 0);
    return 0;
}

/* Alpha is copied with the colours, and the key given with the surface is there from the start. */
static int keys_and_alpha(IDirectDraw7 *draw)
{
    DDSURFACEDESC2 desc = wanted(4, 4, DDSCAPS_TEXTURE, ARGB8888);
    desc.dwFlags |= DDSD_CKSRCBLT, desc.ddckCKSrcBlt = {5, 5};
    S7 *one = make(draw, desc), *two = make(draw, wanted(4, 4, DDSCAPS_TEXTURE, pixels(DDPF_RGB, 32, 0xff0000, 0xff00, 0xff, 0)));
    DDCOLORKEY key = {};
    CHECK(one && two && one->GetColorKey(DDCKEY_SRCBLT, &key) == DD_OK && key.dwColorSpaceLowValue == 5 && told(one).dwFlags & DDSD_CKSRCBLT);
    CHECK(fill(one, 0x80112233) == DD_OK && two->Blt(NULL, one, NULL, DDBLT_KEYSRC, NULL) == DD_OK && at(two, 0, 0) == 0x80112233);

    /* Alpha and unused bits have no part in the comparison. */
    CHECK(fill(one, 0xff000005) == DD_OK && two->Blt(NULL, one, NULL, DDBLT_KEYSRC, NULL) == DD_OK && at(two, 0, 0) == 0x80112233);
    CHECK(two->BltFast(0, 0, one, NULL, DDBLTFAST_SRCCOLORKEY) == DD_OK && at(two, 3, 3) == 0x80112233);
    const DDPIXELFORMAT x555 = pixels(DDPF_RGB, 16, 0x7c00, 0x3e0, 0x1f, 0);
    S7 *high = make(draw, wanted(4, 4, DDSCAPS_TEXTURE, x555)), *low = make(draw, wanted(4, 4, DDSCAPS_TEXTURE, x555));
    key = {0x8011, 0x8011};
    CHECK(high && low && fill(high, 0x11) == DD_OK && fill(low, 3) == DD_OK && high->SetColorKey(DDCKEY_SRCBLT, &key) == DD_OK);
    CHECK(low->Blt(NULL, high, NULL, DDBLT_KEYSRC, NULL) == DD_OK && at(low, 0, 0) == 3 && high->Release() == 0 && low->Release() == 0);
    CHECK(one->Release() == 0 && two->Release() == 0);
    return 0;
}

static HRESULT pass(void **, int) { return DD_OK; }

/* Direct3D 3 and 5 load one texture from another by an interface of the surface. */
static int loading(IDirectDraw7 *draw)
{
    const GUID texture_id = {0x2cdcd9e0, 0x25a0, 0x11cf, {0xa3, 0x1a, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}};
    const GUID texture2_id = {0x93281502, 0x8cf8, 0x11d0, {0x89, 0xab, 0x00, 0xa0, 0xc9, 0x05, 0x41, 0x29}};
    const DWORD chain = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
    S7 *from = make(draw, wanted(8, 8, chain | DDSCAPS_SYSTEMMEMORY, RGB565)), *to = make(draw, wanted(8, 8, chain | DDSCAPS_ALLOCONLOAD, RGB565));
    S7 *plain = make(draw, wanted(8, 8, DDSCAPS_OFFSCREENPLAIN, RGB565)), *level;
    void *source = NULL, *destination = NULL, *old = NULL;
    CHECK(from && to && plain && from->QueryInterface(texture2_id, &source) == E_NOINTERFACE); /* without Direct3D */
    kit_ddraw_wrap = pass;
    CHECK(plain->QueryInterface(texture2_id, &source) == E_NOINTERFACE && !source && plain->Release() == 0);
    CHECK(from->QueryInterface(texture2_id, &source) == DD_OK && to->QueryInterface(texture2_id, &destination) == DD_OK);
    CHECK(from->QueryInterface(texture_id, &old) == DD_OK && old != source && static_cast<IUnknown *>(old)->Release() == 2);
    CHECK(fill(from, 7) == DD_OK && (level = attached(from, DDSCAPS_MIPMAP, 0)) && fill(level, 8) == DD_OK && level->Release() == 0);
    DDCOLORKEY key = {7, 7};
    CHECK(from->SetColorKey(DDCKEY_SRCBLT, &key) == DD_OK);
    IDirect3DTexture2 *loaded = static_cast<IDirect3DTexture2 *>(destination);
    CHECK(loaded->Load(static_cast<IDirect3DTexture2 *>(source)) == DD_OK && loaded->Load(NULL) == DDERR_INVALIDPARAMS);
    CHECK(at(to, 7, 7) == 7 && (level = attached(to, DDSCAPS_MIPMAP, 0)) && at(level, 3, 3) == 8 && level->Release() == 0);
    CHECK(to->GetColorKey(DDCKEY_SRCBLT, &key) == DD_OK && !(told(to).ddsCaps.dwCaps & DDSCAPS_ALLOCONLOAD));
    CHECK(loaded->Release() == 1 && static_cast<IUnknown *>(source)->Release() == 1 && from->Release() == 0 && to->Release() == 0);
    kit_ddraw_wrap = NULL;
    return 0;
}

int main(void)
{
    WNDCLASSA window_class = {};
    window_class.lpfnWndProc = procedure;
    window_class.lpszClassName = "test";
    RegisterClassA(&window_class);
    HWND hwnd = CreateWindowExA(0, "TEST", "test", WS_POPUP, 0, 0, 240, 280, NULL, NULL, NULL, NULL);
    void *made = NULL;
    CHECK(hwnd && DirectDrawCreateEx(NULL, &made, IID_IDirectDraw7, NULL) == DD_OK);
    IDirectDraw7 *draw = static_cast<IDirectDraw7 *>(made);
    CHECK(draw->SetCooperativeLevel(hwnd, DDSCL_NORMAL) == DD_OK);
    if (depth(draw) || back_buffers(draw) || mip_maps(draw) || cube_maps(draw) || managed(draw) || formats(draw) || compressed(draw)) return 1;
    if (keys_and_alpha(draw) || loading(draw)) return 1;
    CHECK(draw->Release() == 0);
    DestroyWindow(hwnd);
    return 0;
}
