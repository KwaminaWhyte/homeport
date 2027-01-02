/* Buffers, compressed textures, render targets, Reset, display modes and Present. */
#include "check.h"
#include "../../../kit/src/d3dx/surface_dc.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

/* kit/src/window/kit.h is C */
extern "C" void (*kit_take_picture)(const char *file);
extern "C" bool kit_picture_waiting;

/* 64 quads, each written with DISCARD or NOOVERWRITE while the card may still be reading the others. */
static void indexed_dynamic()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    IDirect3DVertexBuffer9 *vertices = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    enum { BATCHES = 8 }; /* the buffer holds this many quads and is filled eight times over */
    OK(d->CreateVertexBuffer(BATCHES * 4 * sizeof(Screen), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, Screen::FVF, D3DPOOL_DEFAULT, &vertices, nullptr));
    OK(d->CreateIndexBuffer(BATCHES * 6 * sizeof(WORD), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &indices, nullptr));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    OK(d->SetFVF(Screen::FVF));
    OK(d->SetStreamSource(0, vertices, 0, sizeof(Screen)));
    OK(d->SetIndices(indices));
    OK(d->BeginScene());
    auto colour = [](UINT i) { return D3DCOLOR_XRGB(i * 3 + 20, 255 - i * 3, i * 37 % 256); };
    for (UINT i = 0; i < 64; ++i) {
        UINT slot = i % BATCHES;
        DWORD how = slot ? D3DLOCK_NOOVERWRITE : D3DLOCK_DISCARD;
        float x = float(i % 8 * 8) - 0.5f, y = float(i / 8 * 8) - 0.5f;
        const Screen corners[] = {{x, y, 0.5f, 1, colour(i), 0, 0}, {x + 8, y, 0.5f, 1, colour(i), 0, 0},
                                  {x, y + 8, 0.5f, 1, colour(i), 0, 0}, {x + 8, y + 8, 0.5f, 1, colour(i), 0, 0}};
        const WORD order[] = {0, 1, 2, 2, 1, 3};
        void *to = nullptr;
        OK(vertices->Lock(slot * sizeof corners, sizeof corners, &to, how));
        memcpy(to, corners, sizeof corners);
        OK(vertices->Unlock());
        OK(indices->Lock(slot * sizeof order, sizeof order, &to, how));
        memcpy(to, order, sizeof order);
        OK(indices->Unlock());
        OK(d->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, INT(slot * 4), 0, 4, slot * 6, 2));
    }
    OK(d->EndScene());
    Shot shot = rig.read();
    shot.save();
    UINT wrong = 0;
    for (UINT i = 0; i < 4096; ++i) wrong += shot.at(i % 64, i / 64) != (colour(i / 64 / 8 * 8 + i % 64 / 8) & 0xffffff);
    printf("%u of 4096 pixels wrong\n", wrong);
    CHECK(!wrong);
    OK(d->SetStreamSource(0, nullptr, 0, 0));
    OK(d->SetIndices(nullptr));
    vertices->Release();
    indices->Release();
}

/* One block made by hand for each kind, drawn one texel to a pixel. */
static void dxt()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    /* Red and blue ends; the four rows use index 0, 1, 2 and 3. */
    const BYTE colours[] = {0x00, 0xf8, 0x1f, 0x00, 0x00, 0x55, 0xaa, 0xff};
    const BYTE holes[] = {0x1f, 0x00, 0x00, 0xf8, 0x00, 0x55, 0xaa, 0xff}; /* first below second: index 3 is clear */
    BYTE dxt3[16] = {0xff, 0xff, 0x88, 0x88, 0x00, 0x00, 0xff, 0xff}, dxt5[16] = {255, 0}; /* alphas 0xff, 0x88, 0, 0xff by row */
    memcpy(dxt3 + 8, colours, 8);
    memcpy(dxt5 + 8, colours, 8);
    unsigned long long levels = 0; /* DXT5 alphas by row: 255, 0, 6/7, 1/7 */
    for (int i = 0; i < 16; ++i) levels |= (const unsigned long long[]){0, 1, 2, 7}[i / 4] << (3 * i);
    for (int i = 0; i < 6; ++i) dxt5[2 + i] = BYTE(levels >> (8 * i));
    IDirect3DTexture9 *textures[] = {rig.texture(4, 4, D3DFMT_DXT1, colours, 8), rig.texture(4, 4, D3DFMT_DXT1, holes, 8),
                                     rig.texture(4, 4, D3DFMT_DXT3, dxt3, 16), rig.texture(4, 4, D3DFMT_DXT5, dxt5, 16)};
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, WHITE, 1, 0));
    OK(d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE));
    OK(d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA));
    OK(d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA));
    OK(d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1));
    OK(d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE));
    for (int i = 0; i < 4; ++i) {
        OK(d->SetTexture(0, textures[i]));
        rig.quad(float(i * 16), 0, float(i * 16 + 16), 16, WHITE);
    }
    OK(d->SetTexture(0, nullptr));
    Shot shot = rig.read();
    shot.save();
    const DWORD wanted[4][4] = {{0xff0000, 0x0000ff, 0xaa0055, 0x5500aa}, {0x0000ff, 0xff0000, 0x800080, 0xffffff},
                                {0xff0000, 0x7777ff, 0xffffff, 0x5500aa}, {0xff0000, 0xffffff, 0xb6246d, 0xe7dbf3}};
    for (UINT i = 0; i < 4; ++i)
        for (UINT row = 0; row < 4; ++row) PIXEL(shot, i * 16 + 8, row * 4 + 2, wanted[i][row], 2);
    for (IDirect3DTexture9 *t : textures) t->Release();
}

/* Each level has its own colour, so the picture says which was used. */
static void mipmaps()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    IDirect3DTexture9 *texture = nullptr;
    OK(d->CreateTexture(32, 32, 0, 0, D3DFMT_R5G6B5, D3DPOOL_MANAGED, &texture, nullptr));
    CHECK(texture->GetLevelCount() == 6);
    const WORD colours[] = {0xf800, 0x07e0, 0x001f, 0xffff, 0xffe0, 0x07ff};
    for (UINT level = 0; level < 6; ++level) {
        D3DLOCKED_RECT locked;
        OK(texture->LockRect(level, &locked, nullptr, 0));
        for (UINT i = 0; i < (32u >> level) * (32u >> level); ++i)
            reinterpret_cast<WORD *>(static_cast<BYTE *>(locked.pBits) + int(i / (32 >> level)) * locked.Pitch)[i % (32 >> level)] = colours[level];
        OK(texture->UnlockRect(level));
    }
    OK(d->SetTexture(0, texture));
    OK(d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    rig.quad(0, 0, 32, 32, WHITE);
    rig.quad(32, 0, 48, 16, WHITE);
    rig.quad(48, 0, 56, 8, WHITE);
    rig.quad(56, 0, 60, 4, WHITE);
    OK(d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE));
    rig.quad(32, 32, 40, 40, WHITE);
    Shot shot = rig.read();
    shot.save();
    PIXEL(shot, 16, 16, RED, 0);
    PIXEL(shot, 40, 8, GREEN, 0);
    PIXEL(shot, 52, 4, BLUE, 0);
    PIXEL(shot, 58, 2, WHITE, 0);
    PIXEL(shot, 36, 36, RED, 0);
    OK(d->SetTexture(0, nullptr));
    texture->Release();
}

/* Draws into a texture, then with it; and a 16-bit back buffer format, blending against its contents. */
static void render_target()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    IDirect3DTexture9 *texture = nullptr;
    IDirect3DSurface9 *surface = nullptr, *back = nullptr, *depth = nullptr, *own_depth = nullptr;
    OK(d->CreateTexture(32, 32, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &texture, nullptr));
    OK(texture->GetSurfaceLevel(0, &surface));
    OK(d->GetRenderTarget(0, &back));
    OK(d->GetDepthStencilSurface(&depth));
    OK(d->CreateDepthStencilSurface(32, 32, D3DFMT_D16, D3DMULTISAMPLE_NONE, 0, TRUE, &own_depth, nullptr));
    OK(d->SetRenderTarget(0, surface));
    OK(d->SetDepthStencilSurface(own_depth));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, GREEN, 1, 0));
    rig.quad(0, 0, 16, 16, RED);
    RECT corner = {24, 24, 32, 32};
    OK(d->ColorFill(surface, &corner, WHITE));
    Shot inner = rig.read(surface);
    PIXEL(inner, 8, 8, RED, 0);
    PIXEL(inner, 20, 20, GREEN, 0);
    PIXEL(inner, 28, 28, WHITE, 0);
    OK(d->SetRenderTarget(0, back));
    OK(d->SetDepthStencilSurface(depth));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLUE, 1, 0));
    OK(d->SetTexture(0, texture));
    rig.quad(16, 16, 48, 48, WHITE);
    OK(d->SetTexture(0, nullptr));
    Shot shot = rig.read();
    shot.save();
    PIXEL(shot, 8, 8, BLUE, 0);
    PIXEL(shot, 24, 24, RED, 0);
    PIXEL(shot, 40, 24, GREEN, 0);
    PIXEL(shot, 44, 44, WHITE, 0);
    for (IDirect3DSurface9 *s : {surface, back, depth, own_depth}) s->Release();
    texture->Release();
}

static void reset()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    const DWORD texel = 0xff336699;
    IDirect3DTexture9 *kept = rig.texture(1, 1, D3DFMT_X8R8G8B8, &texel, 4), *lost = nullptr;
    OK(d->CreateTexture(16, 16, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &lost, nullptr));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, RED, 1, 0));
    OK(d->TestCooperativeLevel());
    D3DPRESENT_PARAMETERS larger = rig.params;
    larger.BackBufferWidth = 96, larger.BackBufferHeight = 48;
    /* A default pool object still alive makes Reset fail, and the device wait for another. */
    HRESULT hr = d->Reset(&larger);
    printf("Reset with a default pool texture alive = %08x, then %08x\n", unsigned(hr), unsigned(d->TestCooperativeLevel()));
    CHECK(hr == D3DERR_INVALIDCALL && d->TestCooperativeLevel() == D3DERR_DEVICENOTRESET);
    lost->Release();
    larger = rig.params;
    larger.BackBufferWidth = 96, larger.BackBufferHeight = 48;
    OK(d->Reset(&larger));
    OK(d->TestCooperativeLevel());
    DWORD state = 0;
    OK(d->GetRenderState(D3DRS_LIGHTING, &state));
    CHECK(state == TRUE); /* states go back to their defaults */
    rig.plain();
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, GREEN, 1, 0));
    OK(d->SetTexture(0, kept)); /* managed textures live through it */
    rig.quad(64, 0, 96, 48, WHITE);
    OK(d->SetTexture(0, nullptr));
    Shot shot = rig.read();
    shot.save();
    CHECK(shot.width == 96 && shot.height == 48);
    PIXEL(shot, 63, 47, GREEN, 0);
    PIXEL(shot, 64, 47, 0x336699, 0);
    kept->Release();
    for (int i = 0; i < 5; ++i) {
        D3DPRESENT_PARAMETERS next = rig.params;
        next.BackBufferWidth = UINT(64 + i * 32);
        OK(d->Reset(&next));
        OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, RED, 1, 0));
        OK(d->Present(nullptr, nullptr, nullptr, nullptr));
    }
}

/* What a game asks before it makes a device. */
static void modes()
{
    IDirect3D9 *d3d = Direct3DCreate9(D3D_SDK_VERSION);
    CHECK(d3d != nullptr);
    if (!d3d) return;
    D3DADAPTER_IDENTIFIER9 id = {};
    D3DDISPLAYMODE now = {};
    D3DCAPS9 caps = {};
    CHECK(d3d->GetAdapterCount() == 1);
    OK(d3d->GetAdapterIdentifier(0, 0, &id));
    OK(d3d->GetAdapterDisplayMode(0, &now));
    OK(d3d->GetDeviceCaps(0, D3DDEVTYPE_HAL, &caps));
    CHECK(d3d->GetAdapterMonitor(0) != nullptr);
    printf("%s, %s, %ux%u format %u, textures to %u, vertex shader %x\n", id.Description, id.DeviceName, now.Width, now.Height,
           unsigned(now.Format), unsigned(caps.MaxTextureWidth), unsigned(caps.VertexShaderVersion));
    CHECK(now.Format == D3DFMT_X8R8G8B8 && now.Width >= 640 && caps.MaxTextureWidth >= 2048);
    CHECK((caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) && caps.MaxActiveLights >= 8);
    for (D3DFORMAT format : {D3DFMT_X8R8G8B8, D3DFMT_R5G6B5}) {
        UINT count = d3d->GetAdapterModeCount(0, format), found = 0;
        for (UINT i = 0; i < count; ++i) {
            D3DDISPLAYMODE mode = {};
            OK(d3d->EnumAdapterModes(0, format, i, &mode));
            found += mode.Width == 800 && mode.Height == 600 && mode.Format == format;
        }
        printf("format %u: %u modes\n", unsigned(format), count);
        CHECK(found >= 1);
        CHECK(d3d->CheckDeviceType(0, D3DDEVTYPE_HAL, format, format, FALSE) == D3D_OK);
        for (D3DFORMAT depth : {D3DFMT_D16, D3DFMT_D24S8, D3DFMT_D24X8}) {
            CHECK(d3d->CheckDeviceFormat(0, D3DDEVTYPE_HAL, format, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, depth) == D3D_OK);
            CHECK(d3d->CheckDepthStencilMatch(0, D3DDEVTYPE_HAL, format, format, depth) == D3D_OK);
        }
    }
    const struct { D3DFORMAT format; const char *name; } all[] = {
        {D3DFMT_A8R8G8B8, "A8R8G8B8"}, {D3DFMT_X8R8G8B8, "X8R8G8B8"}, {D3DFMT_R5G6B5, "R5G6B5"}, {D3DFMT_A1R5G5B5, "A1R5G5B5"},
        {D3DFMT_X1R5G5B5, "X1R5G5B5"}, {D3DFMT_A4R4G4B4, "A4R4G4B4"}, {D3DFMT_L8, "L8"}, {D3DFMT_A8L8, "A8L8"}, {D3DFMT_A8, "A8"},
        {D3DFMT_A2R10G10B10, "A2R10G10B10"}, {D3DFMT_A8B8G8R8, "A8B8G8R8"}, {D3DFMT_X8B8G8R8, "X8B8G8R8"}, {D3DFMT_A16B16G16R16, "A16B16G16R16"},
        {D3DFMT_DXT1, "DXT1"}, {D3DFMT_DXT3, "DXT3"}, {D3DFMT_DXT5, "DXT5"}, {D3DFMT_R8G8B8, "R8G8B8"}, {D3DFMT_P8, "P8"}};
    printf("textures:");
    for (const auto &f : all) {
        bool has = d3d->CheckDeviceFormat(0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, 0, D3DRTYPE_TEXTURE, f.format) == D3D_OK;
        printf(" %s%s", has ? "" : "no ", f.name);
        if (&f - all < 7 || (&f - all >= 13 && &f - all < 16)) CHECK(has);
    }
    printf("\n");
    /* The display mode that the program has set itself is the current one. */
    DEVMODEA wanted = {};
    wanted.dmSize = sizeof wanted, wanted.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT, wanted.dmPelsWidth = 640, wanted.dmPelsHeight = 480;
    D3DDISPLAYMODE own = {}, after = {};
    CHECK(ChangeDisplaySettingsA(&wanted, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL);
    OK(d3d->GetAdapterDisplayMode(0, &own));
    CHECK(own.Width == 640 && own.Height == 480);
    CHECK(ChangeDisplaySettingsA(nullptr, 0) == DISP_CHANGE_SUCCESSFUL);
    OK(d3d->GetAdapterDisplayMode(0, &after));
    CHECK(after.Width == now.Width && after.Height == now.Height);
    CHECK(d3d->Release() == 0);
}

/* The way Allegiance presents: FLIP, a lockable back buffer, waiting for the display or not; and multisampling. */
/* A game makes its window hidden, asks for its settings in a dialog, and shows the window when Direct3D is there. */
static void hidden_window()
{
    for (const BOOL windowed : {FALSE, TRUE}) {
        HWND window = CreateWindowExA(0, "STATIC", "game", WS_POPUP, 0, 0, 640, 480, nullptr, nullptr, nullptr, nullptr);
        HWND asks = CreateWindowExA(0, "STATIC", "settings", WS_POPUP | WS_VISIBLE, 0, 0, 200, 100, nullptr, nullptr, nullptr, nullptr);
        DestroyWindow(asks);
        IDirect3D9 *d3d = Direct3DCreate9(D3D_SDK_VERSION);
        IDirect3DDevice9 *device = nullptr;
        D3DPRESENT_PARAMETERS params = {};
        params.BackBufferWidth = 640, params.BackBufferHeight = 480, params.BackBufferFormat = D3DFMT_X8R8G8B8, params.BackBufferCount = 1;
        params.SwapEffect = D3DSWAPEFFECT_DISCARD, params.hDeviceWindow = window, params.Windowed = windowed;
        OK(d3d->CreateDevice(0, D3DDEVTYPE_HAL, window, D3DCREATE_HARDWARE_VERTEXPROCESSING, &params, &device));
        CHECK(!IsWindowVisible(window));
        ShowWindow(window, SW_SHOW);
        CHECK(IsWindowVisible(window));
        if (device) {
            OK(device->Clear(0, nullptr, D3DCLEAR_TARGET, RED, 1, 0));
            OK(device->Present(nullptr, nullptr, nullptr, nullptr));
            CHECK(device->Release() == 0);
        }
        d3d->Release();
        DestroyWindow(window);
    }
}

static void present()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    D3DPRESENT_PARAMETERS flip = rig.params;
    flip.SwapEffect = D3DSWAPEFFECT_FLIP, flip.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER | D3DPRESENTFLAG_DISCARD_DEPTHSTENCIL;
    flip.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    OK(d->Reset(&flip));
    rig.plain();
    for (DWORD i = 0; i < 10; ++i) {
        OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(i, 0, 0), 1, 0));
        OK(d->Present(nullptr, nullptr, nullptr, nullptr));
    }
    D3DCAPS9 caps;
    OK(d->GetDeviceCaps(&caps));
    if (SUCCEEDED(rig.d3d->CheckDeviceMultiSampleType(0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, TRUE, D3DMULTISAMPLE_4_SAMPLES, nullptr))) {
        D3DPRESENT_PARAMETERS smooth = rig.params;
        smooth.MultiSampleType = D3DMULTISAMPLE_4_SAMPLES;
        OK(d->Reset(&smooth));
        rig.plain();
        OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
        const Screen slope[] = {{0, 0, 0.5f, 1, WHITE, 0, 0}, {64, 0, 0.5f, 1, WHITE, 0, 0}, {0, 64, 0.5f, 1, WHITE, 0, 0}};
        OK(d->SetFVF(Screen::FVF));
        OK(d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, slope, sizeof(Screen)));
        IDirect3DSurface9 *back = nullptr, *plain = nullptr;
        OK(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back));
        OK(d->CreateRenderTarget(64, 64, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &plain, nullptr));
        OK(d->StretchRect(back, nullptr, plain, nullptr, D3DTEXF_NONE));
        Shot shot = rig.read(plain);
        shot.save("_4_samples");
        UINT between = 4096 - shot.count(WHITE) - shot.count(BLACK);
        printf("%u pixels on the slope are neither black nor white\n", between);
        CHECK(between > 40);
        OK(d->Present(nullptr, nullptr, nullptr, nullptr));
        back->Release();
        plain->Release();
    } else {
        CHECK(!"4 samples");
    }
}

/* A program may make a back buffer as large as the screen and show a part of it, as those made with Game Maker 7 do. A picture of it is that part. */
static void present_part()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    const D3DRECT drawn = {8, 16, 40, 40};
    const RECT part = {8, 16, 40, 40}, outside = {8, 16, 400, 40};
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLUE, 1, 0));
    OK(d->Present(nullptr, nullptr, nullptr, nullptr));
    char file[1024];
    snprintf(file, sizeof file, "%s/present_part.png", getenv("PICTURES") ? getenv("PICTURES") : "/tmp");
    for (const RECT *shown : {&part, &outside}) {
        OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLUE, 1, 0));
        OK(d->Clear(1, &drawn, D3DCLEAR_TARGET, RED, 1, 0));
        kit_take_picture(file);
        OK(d->Present(shown, nullptr, nullptr, nullptr));
        CHECK(!kit_picture_waiting);
        SDL_Surface *loaded = SDL_LoadPNG(file), *picture = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_XRGB8888) : nullptr;
        CHECK(picture);
        if (!picture) return;
        const int width = shown == &part ? 32 : 64, height = shown == &part ? 24 : 64; /* one that is not in the buffer: all of it */
        if (picture->w != width || picture->h != height) fprintf(stderr, "the picture is %d x %d\n", picture->w, picture->h), ++failures;
        int red = 0;
        for (int y = 0; y < picture->h; ++y)
            for (int x = 0; x < picture->w; ++x) red += (reinterpret_cast<DWORD *>(static_cast<char *>(picture->pixels) + y * picture->pitch)[x] & 0xffffff) == 0xff0000;
        CHECK(red == 32 * 24);
        SDL_DestroySurface(picture), SDL_DestroySurface(loaded);
    }
}

/* Drawing with GDI on a surface: what was there stays, and what is drawn is there after ReleaseDC. */
static void surface_dc()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    for (const D3DFORMAT format : {D3DFMT_X8R8G8B8, D3DFMT_R5G6B5, D3DFMT_A16B16G16R16F}) {
        IDirect3DTexture9 *texture = nullptr;
        IDirect3DSurface9 *surface = nullptr;
        OK(d->CreateTexture(64, 64, 1, D3DUSAGE_DYNAMIC, format, D3DPOOL_DEFAULT, &texture, nullptr));
        OK(texture->GetSurfaceLevel(0, &surface));
        HDC dc = nullptr, again = nullptr;
        if (format == D3DFMT_A16B16G16R16F) { /* GDI knows no such pixels */
            CHECK(kit_surface_get_dc(surface, &dc) == D3DERR_INVALIDCALL && !dc);
            surface->Release(), texture->Release();
            continue;
        }
        D3DLOCKED_RECT locked;
        OK(surface->LockRect(&locked, nullptr, 0));
        for (UINT y = 0; y < 64; ++y) {
            for (UINT x = 0; x < 64; ++x) {
                BYTE *row = static_cast<BYTE *>(locked.pBits) + y * UINT(locked.Pitch);
                if (format == D3DFMT_R5G6B5) reinterpret_cast<WORD *>(row)[x] = 0xf800;
                else reinterpret_cast<DWORD *>(row)[x] = RED;
            }
        }
        OK(surface->UnlockRect());
        OK(kit_surface_get_dc(surface, &dc));
        CHECK(dc && GetPixel(dc, 5, 5) == RGB(255, 0, 0));
        CHECK(kit_surface_get_dc(surface, &again) == D3DERR_INVALIDCALL && !again);
        CHECK(kit_surface_release_dc(surface, nullptr) == D3DERR_INVALIDCALL);
        HBRUSH brush = CreateSolidBrush(RGB(0, 255, 0));
        const RECT part = {16, 8, 40, 24}; /* from the top, as the surface has its lines */
        FillRect(dc, &part, brush);
        DeleteObject(brush);
        OK(kit_surface_release_dc(surface, dc));
        CHECK(kit_surface_release_dc(surface, dc) == D3DERR_INVALIDCALL);
        OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
        OK(d->BeginScene());
        OK(d->SetTexture(0, texture));
        OK(d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
        rig.quad(0, 0, 64, 64, WHITE);
        OK(d->EndScene());
        const Shot shot = rig.read();
        shot.save(format == D3DFMT_R5G6B5 ? "_16" : "_32");
        PIXEL(shot, 4, 4, RED, 1);
        PIXEL(shot, 20, 12, GREEN, 1);
        PIXEL(shot, 20, 30, RED, 1);
        OK(d->SetTexture(0, nullptr));
        surface->Release(), texture->Release();
    }
}

const Case resource_cases[] = {{"indexed_dynamic", indexed_dynamic}, {"dxt", dxt}, {"mipmaps", mipmaps}, {"render_target", render_target},
                               {"reset", reset}, {"modes", modes}, {"hidden_window", hidden_window}, {"present", present}, {"present_part", present_part}, {"surface_dc", surface_dc}, {nullptr, nullptr}};
