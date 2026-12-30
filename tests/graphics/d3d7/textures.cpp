/* Direct3D 7 textures: formats, palettes, colour keys, mipmaps, two at once, cube maps, and drawing into one. */
#include "check.h"

#include <string.h>

static Shot read(IDirectDrawSurface7 *surface) { return read_surface<IDirectDrawSurface7, DDSURFACEDESC2>(surface); }
static void fill(IDirectDrawSurface7 *surface, const std::function<DWORD(int, int)> &colour) { fill_surface<IDirectDrawSurface7, DDSURFACEDESC2>(surface, colour); }

/* Red, green, blue and white in the four quarters. */
static DWORD quarters(int x, int y, int half) { return y < half ? x < half ? RED : GREEN : x < half ? BLUE : WHITE; }

static void textured(Rig &rig, IDirectDrawSurface7 *texture)
{
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE));
}

static void check_quarters(const Shot &shot, int left)
{
    PIXEL(shot, UINT(left) + 25, 25, RED, 0);
    PIXEL(shot, UINT(left) + 75, 25, GREEN, 0);
    PIXEL(shot, UINT(left) + 25, 75, BLUE, 0);
    PIXEL(shot, UINT(left) + 75, 75, WHITE, 0);
}

static void formats()
{
    Rig rig;
    const DDPIXELFORMAT all[] = {rgb_format(16, 0xf800, 0x7e0, 0x1f), rgb_format(16, 0x7c00, 0x3e0, 0x1f), rgb_format(16, 0x7c00, 0x3e0, 0x1f, 0x8000),
        rgb_format(16, 0xf00, 0xf0, 0xf, 0xf000), rgb_format(32, 0xff0000, 0xff00, 0xff), rgb_format(32, 0xff0000, 0xff00, 0xff, 0xff000000)};
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    int left = 0;
    for (const DDPIXELFORMAT &format : all) {
        /* Alternately where Direct3D manages it, in system memory and in video memory. */
        DWORD caps[] = {DDSCAPS_TEXTURE, DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY, DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY};
        int which = left / 100 % 3;
        IDirectDrawSurface7 *texture = rig.surface(caps[which], 8, 8, &format, which ? 0 : DDSCAPS2_TEXTUREMANAGE);
        fill(texture, [](int x, int y) { return quarters(x, y, 4); });
        textured(rig, texture);
        rig.quad(Quad(float(left), 0, float(left) + 100, 100, WHITE));
        OK(rig.device->SetTexture(0, nullptr));
        CHECK(texture->Release() == 0);
        left += 100;
    }
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    for (left = 0; left < 600; left += 100) check_quarters(shot, left);
}

static HRESULT CALLBACK hear_format(DDPIXELFORMAT *format, void *seen)
{
    auto &found = *static_cast<int *>(seen);
    if (format->dwFlags & DDPF_PALETTEINDEXED8) found |= 1;
    if (format->dwRGBBitCount == 16 && format->dwRBitMask == 0xf800) found |= 2;
    if (format->dwRGBBitCount == 32 && format->dwFlags & DDPF_ALPHAPIXELS) found |= 4;
    if (format->dwFlags & DDPF_FOURCC && format->dwFourCC == MAKEFOURCC('D', 'X', 'T', '1')) found |= 8;
    return D3DENUMRET_OK;
}

static void palette()
{
    Rig rig;
    int seen = 0;
    OK(rig.device->EnumTextureFormats(hear_format, &seen));
    CHECK(seen == 15);
    PALETTEENTRY entries[256] = {};
    const DWORD colours[] = {RED, GREEN, BLUE, WHITE};
    for (int i = 0; i < 4; ++i) entries[10 + i] = {BYTE(colours[i] >> 16), BYTE(colours[i] >> 8), BYTE(colours[i]), 0};
    IDirectDrawPalette *colours_of = nullptr;
    OK(rig.draw->CreatePalette(DDPCAPS_8BIT | DDPCAPS_ALLOW256, entries, &colours_of, nullptr));
    DDPIXELFORMAT format = palette_format();
    IDirectDrawSurface7 *texture = rig.surface(DDSCAPS_TEXTURE, 8, 8, &format, DDSCAPS2_TEXTUREMANAGE);
    OK(texture->SetPalette(colours_of));
    fill(texture, [](int x, int y) { return DWORD(10 + (x < 4 ? 0 : 1) + (y < 4 ? 0 : 2)); });
    textured(rig, texture);
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 100, 100, WHITE));
    PALETTEENTRY yellow = {255, 255, 0, 0};
    OK(colours_of->SetEntries(0, 10, 1, &yellow)); /* the texture changes with it */
    rig.quad(Quad(100, 0, 200, 100, WHITE));
    /* Two entries of the same colour, and only one of them is the key. */
    OK(colours_of->SetEntries(0, 11, 1, &yellow));
    DDCOLORKEY key = {10, 10};
    OK(texture->SetColorKey(DDCKEY_SRCBLT, &key));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, TRUE));
    OK(rig.device->SetTexture(0, texture));
    rig.quad(Quad(200, 0, 300, 100, WHITE));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    check_quarters(shot, 0);
    PIXEL(shot, 125, 25, YELLOW, 0);
    PIXEL(shot, 175, 25, GREEN, 0);
    PIXEL(shot, 225, 25, BLACK, 0);
    PIXEL(shot, 275, 25, YELLOW, 1);
    PIXEL(shot, 225, 75, BLUE, 0);
    OK(rig.device->SetTexture(0, nullptr));
    CHECK(texture->Release() == 0);
    CHECK(colours_of->Release() == 0);
}

static void colour_key()
{
    Rig rig;
    const DDPIXELFORMAT both[] = {rgb_format(16, 0xf800, 0x7e0, 0x1f), rgb_format(32, 0xff0000, 0xff00, 0xff)};
    rig.clear(GREY);
    OK(rig.device->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, TRUE));
    OK(rig.device->BeginScene());
    for (int i = 0; i < 2; ++i) {
        IDirectDrawSurface7 *texture = rig.surface(DDSCAPS_TEXTURE, 8, 8, &both[i], DDSCAPS2_TEXTUREMANAGE);
        /* A key with a green that is no round number of 255ths in 16 bits, and beside it the nearest other colour. */
        DWORD key_colour = i ? 0xff808080 : 0xff848284, near_by = i ? 0xff808081 : 0xff8c8284;
        fill(texture, [&](int x, int y) { return y < 4 ? x < 4 ? key_colour : near_by : x < 4 ? BLUE : WHITE; });
        DDSURFACEDESC2 desc = {};
        desc.dwSize = sizeof desc;
        OK(texture->Lock(nullptr, &desc, DDLOCK_WAIT | DDLOCK_READONLY, nullptr));
        DDCOLORKEY key = {};
        key.dwColorSpaceLowValue = key.dwColorSpaceHighValue = i ? *static_cast<DWORD *>(desc.lpSurface) : *static_cast<WORD *>(desc.lpSurface);
        OK(texture->Unlock(nullptr));
        OK(texture->SetColorKey(DDCKEY_SRCBLT, &key));
        textured(rig, texture);
        float left = float(i) * 200;
        rig.quad(Quad(left, 0, left + 100, 100, WHITE));
        OK(rig.device->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, FALSE));
        rig.quad(Quad(left + 100, 0, left + 200, 100, WHITE));
        OK(rig.device->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, TRUE));
        OK(rig.device->SetTexture(0, nullptr));
        CHECK(texture->Release() == 0);
        Shot shot = read(rig.back);
        UINT at = UINT(i) * 200;
        PIXEL(shot, at + 25, 25, GREY, 0);
        PIXEL(shot, at + 75, 25, near_by, 0);
        PIXEL(shot, at + 25, 75, BLUE, 0);
        PIXEL(shot, at + 125, 25, key_colour, 0);
    }
    OK(rig.device->EndScene());
}

static void mipmaps()
{
    Rig rig;
    DDPIXELFORMAT format = rgb_format(16, 0xf800, 0x7e0, 0x1f);
    IDirectDrawSurface7 *texture = rig.surface(DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX, 64, 64, &format, DDSCAPS2_TEXTUREMANAGE, 3), *level = texture;
    const DWORD colours[] = {RED, GREEN, BLUE};
    level->AddRef();
    for (int i = 0; i < 3; ++i) {
        fill(level, [&](int, int) { return colours[i]; });
        DDSCAPS2 caps = {};
        caps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
        IDirectDrawSurface7 *next = nullptr;
        HRESULT hr = level->GetAttachedSurface(&caps, &next);
        CHECK(SUCCEEDED(hr) == (i < 2));
        level->Release(), level = next;
    }
    textured(rig, texture);
    OK(rig.device->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_POINT));
    OK(rig.device->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTFP_POINT));
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 64, 64, WHITE));
    rig.quad(Quad(100, 0, 132, 32, WHITE));
    rig.quad(Quad(200, 0, 216, 16, WHITE));
    OK(rig.device->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTFP_NONE));
    rig.quad(Quad(300, 0, 316, 16, WHITE));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 32, 32, RED, 0);
    PIXEL(shot, 116, 16, GREEN, 0);
    PIXEL(shot, 208, 8, BLUE, 0);
    PIXEL(shot, 308, 8, RED, 0);
    OK(rig.device->SetTexture(0, nullptr));
    CHECK(texture->Release() == 0);
}

static void multitexture()
{
    Rig rig;
    DDPIXELFORMAT format = rgb_format(32, 0xff0000, 0xff00, 0xff);
    IDirectDrawSurface7 *first = rig.surface(DDSCAPS_TEXTURE, 8, 8, &format, DDSCAPS2_TEXTUREMANAGE), *second = rig.surface(DDSCAPS_TEXTURE, 8, 8, &format, DDSCAPS2_TEXTUREMANAGE);
    fill(first, [](int x, int) { return x < 4 ? 0xffff8000 : 0xff00ff80; });
    fill(second, [](int, int y) { return y < 4 ? 0xff808080 : WHITE; });
    textured(rig, first);
    OK(rig.device->SetTexture(1, second));
    OK(rig.device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE));
    OK(rig.device->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE));
    OK(rig.device->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT));
    OK(rig.device->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1));
    struct Two { float x, y, z, w; DWORD colour; float u, v, s, t; } corners[] = {{0, 0, 0, 1, WHITE, 0, 0, 0, 0}, {100, 0, 0, 1, WHITE, 1, 0, 1, 0},
        {0, 100, 0, 1, WHITE, 0, 1, 0, 1}, {100, 100, 0, 1, WHITE, 1, 1, 1, 1}};
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    OK(rig.device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX2, corners, 4, 0));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 25, 25, 0x804000, 1);
    PIXEL(shot, 75, 25, 0x008040, 1);
    PIXEL(shot, 25, 75, 0xff8000, 1);
    PIXEL(shot, 75, 75, 0x00ff80, 1);
    OK(rig.device->SetTexture(0, nullptr));
    OK(rig.device->SetTexture(1, nullptr));
    first->Release(), second->Release();
}

static void into_texture()
{
    Rig rig;
    DDPIXELFORMAT format = rgb_format(32, 0xff0000, 0xff00, 0xff);
    IDirectDrawSurface7 *texture = rig.surface(DDSCAPS_TEXTURE | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY, 64, 64, &format);
    rig.clear(BLACK);
    OK(rig.device->SetRenderTarget(texture, 0));
    D3DVIEWPORT7 small = {0, 0, 64, 64, 0, 1}, all = {0, 0, WIDTH, HEIGHT, 0, 1};
    OK(rig.device->SetViewport(&small));
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLUE, 1, 0));
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 32, 64, RED));
    OK(rig.device->EndScene());
    OK(rig.device->SetRenderTarget(rig.back, 0));
    OK(rig.device->SetViewport(&all));
    textured(rig, texture);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 200, 200, WHITE));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back), inside = read(texture);
    PIXEL(shot, 50, 100, RED, 0);
    PIXEL(shot, 150, 100, BLUE, 0);
    PIXEL(shot, 250, 100, BLACK, 0);
    PIXEL(inside, 10, 10, RED, 0);
    PIXEL(inside, 50, 10, BLUE, 0);
    OK(rig.device->SetTexture(0, nullptr));
    texture->Release();
}

static void cube()
{
    Rig rig;
    DDPIXELFORMAT format = rgb_format(32, 0xff0000, 0xff00, 0xff);
    IDirectDrawSurface7 *texture = rig.surface(DDSCAPS_TEXTURE | DDSCAPS_COMPLEX, 16, 16, &format, DDSCAPS2_CUBEMAP | DDSCAPS2_CUBEMAP_ALLFACES | DDSCAPS2_TEXTUREMANAGE);
    fill(texture, [](int, int) { return DWORD(RED); });
    const struct { DWORD face, colour; } others[] = {{DDSCAPS2_CUBEMAP_NEGATIVEX, GREEN}, {DDSCAPS2_CUBEMAP_POSITIVEY, BLUE}, {DDSCAPS2_CUBEMAP_NEGATIVEY, WHITE},
        {DDSCAPS2_CUBEMAP_POSITIVEZ, YELLOW}, {DDSCAPS2_CUBEMAP_NEGATIVEZ, GREY}};
    for (auto &other : others) {
        DDSCAPS2 caps = {};
        caps.dwCaps = DDSCAPS_TEXTURE, caps.dwCaps2 = DDSCAPS2_CUBEMAP | other.face;
        IDirectDrawSurface7 *face = nullptr;
        OK(texture->GetAttachedSurface(&caps, &face));
        if (face) fill(face, [&](int, int) { return other.colour; }), face->Release();
    }
    textured(rig, texture);
    struct Way { float x, y, z, w, u, v, r; };
    const struct { float u, v, r; DWORD colour; } ways[] = {{1, 0, 0, RED}, {-1, 0, 0, GREEN}, {0, 1, 0, BLUE}, {0, -1, 0, WHITE}, {0, 0, 1, YELLOW}, {0, 0, -1, GREY}};
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    for (int i = 0; i < 6; ++i) {
        float left = float(i) * 100;
        Way corners[] = {{left, 0, 0, 1, ways[i].u, ways[i].v, ways[i].r}, {left + 100, 0, 0, 1, ways[i].u, ways[i].v, ways[i].r},
            {left, 100, 0, 1, ways[i].u, ways[i].v, ways[i].r}, {left + 100, 100, 0, 1, ways[i].u, ways[i].v, ways[i].r}};
        OK(rig.device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_XYZRHW | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0), corners, 4, 0));
    }
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    for (int i = 0; i < 6; ++i) PIXEL(shot, UINT(i) * 100 + 50, 50, ways[i].colour, 0);
    OK(rig.device->SetTexture(0, nullptr));
    CHECK(texture->Release() == 0);
}

static void load()
{
    Rig rig;
    DDPIXELFORMAT format = rgb_format(16, 0xf800, 0x7e0, 0x1f);
    IDirectDrawSurface7 *from = rig.surface(DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY, 16, 16, &format), *to = rig.surface(DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY, 16, 16, &format);
    fill(from, [](int x, int y) { return quarters(x, y, 8); });
    OK(rig.device->Load(to, nullptr, from, nullptr, 0));
    textured(rig, to);
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 100, 100, WHITE));
    /* And with a blit, after it has been drawn with. */
    fill(from, [](int, int) { return DWORD(YELLOW); });
    RECT corner = {0, 0, 8, 8};
    OK(to->Blt(&corner, from, &corner, DDBLT_WAIT, nullptr));
    rig.quad(Quad(100, 0, 200, 100, WHITE));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    check_quarters(shot, 0);
    PIXEL(shot, 125, 25, YELLOW, 0);
    PIXEL(shot, 175, 25, GREEN, 0);
    OK(rig.device->SetTexture(0, nullptr));
    from->Release(), to->Release();
}

const Case texture_cases[] = {{"formats", formats}, {"palette", palette}, {"colour_key", colour_key}, {"mipmaps", mipmaps}, {"multitexture", multitexture},
    {"into_texture", into_texture}, {"cube", cube}, {"load", load}, {nullptr, nullptr}};
