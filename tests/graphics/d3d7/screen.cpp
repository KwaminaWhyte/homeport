/* How 2D and 3D share the window: before, during and after a device, in a full screen and in a window. */
#include "check.h"

#include "../../../kit/src/window/kit.h"

#include <string.h>

static Shot read(IDirectDrawSurface7 *surface) { return read_surface<IDirectDrawSurface7, DDSURFACEDESC2>(surface); }
static void fill(IDirectDrawSurface7 *surface, DWORD colour) { fill_surface<IDirectDrawSurface7, DDSURFACEDESC2>(surface, [=](int, int) { return colour; }); }

static void colour_fill(IDirectDrawSurface7 *surface, RECT *rect, DWORD value)
{
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx;
    fx.dwFillColor = value;
    OK(surface->Blt(rect, nullptr, nullptr, DDBLT_COLORFILL | DDBLT_WAIT, &fx));
}

/* 2D drawing on the picture that 3D has made, in the same frame, and 3D over it again. */
static void mixed_with(int bits)
{
    Rig rig(bits);
    IDirectDrawSurface7 *sprite = rig.surface(DDSCAPS_OFFSCREENPLAIN, 40, 40);
    fill(sprite, YELLOW);
    rig.clear(BLUE);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 300, 300, RED));
    OK(rig.device->EndScene());
    RECT place = {100, 100, 140, 140};
    OK(rig.back->Blt(&place, sprite, nullptr, DDBLT_WAIT, nullptr));
    OK(rig.back->BltFast(400, 100, sprite, nullptr, DDBLTFAST_WAIT));
    RECT locked = {200, 100, 210, 110};
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    OK(rig.back->Lock(&locked, &desc, DDLOCK_WAIT, nullptr));
    for (int y = 0; y < 10; ++y) memset(static_cast<BYTE *>(desc.lpSurface) + y * desc.lPitch, 0xff, size_t(10 * bits / 8));
    OK(rig.back->Unlock(&locked));
    HDC dc = nullptr;
    OK(rig.back->GetDC(&dc));
    HBRUSH brush = CreateSolidBrush(RGB(0, 255, 0));
    RECT box = {500, 10, 560, 60};
    FillRect(dc, &box, brush);
    SetBkColor(dc, RGB(255, 255, 255)), SetTextColor(dc, RGB(0, 0, 0));
    TextOutA(dc, 20, 400, "MMMMMMMM", 8);
    OK(rig.back->ReleaseDC(dc));
    DeleteObject(brush);
    OK(rig.device->BeginScene());
    rig.quad(Quad(120, 100, 140, 140, GREEN));
    OK(rig.device->EndScene());
    OK(rig.front->Flip(nullptr, DDFLIP_WAIT));
    Shot shot = shown([&] { OK(rig.front->Flip(nullptr, DDFLIP_WAIT)); });
    PIXEL(shot, 50, 50, RED, 0);
    PIXEL(shot, 110, 120, YELLOW, 0);
    PIXEL(shot, 130, 120, GREEN, 0);
    PIXEL(shot, 420, 120, YELLOW, 0);
    PIXEL(shot, 205, 105, WHITE, 0);
    PIXEL(shot, 530, 30, GREEN, 0);
    PIXEL(shot, 600, 400, BLUE, 0);
    int dark = 0, light = 0;
    for (UINT y = 400; y < 420; ++y)
        for (UINT x = 20; x < 100; ++x) dark += shot.at(x, y) == 0, light += shot.at(x, y) == 0xffffff;
    CHECK(dark > 50 && light > 50);
    CHECK(sprite->Release() == 0);
}
static void mixed() { mixed_with(32); }
static void mixed_16() { mixed_with(16); }

/* The kit's own DirectDraw shows the screen before there is a device and after it has gone. */
static void before_and_after()
{
    Rig rig(16, false);
    colour_fill(rig.back, nullptr, 0xf800);
    OK(rig.front->Flip(nullptr, DDFLIP_WAIT));
    auto nothing = [] {};
    PIXEL(shown(nothing), 320, 240, RED, 0);
    for (int again = 0; again < 2; ++again) {
        rig.make_device();
        rig.clear(GREEN);
        OK(rig.front->Flip(nullptr, DDFLIP_WAIT));
        PIXEL(shown([&] { OK(rig.front->Flip(nullptr, DDFLIP_WAIT)); }), 320, 240, GREEN, 0);
        CHECK(rig.device->Release() == 0);
        rig.device = nullptr;
        /* The last picture stays. */
        PIXEL(shown(nothing), 320, 240, GREEN, 0);
        PIXEL(read(rig.front), 320, 240, GREEN, 0);
        RECT part = {0, 0, 100, 100};
        colour_fill(rig.front, &part, 0x001f);
        Shot shot = shown(nothing);
        PIXEL(shot, 50, 50, BLUE, 0);
        PIXEL(shot, 320, 240, GREEN, 0);
        colour_fill(rig.back, nullptr, 0xffff);
        OK(rig.front->Flip(nullptr, DDFLIP_WAIT));
        PIXEL(shown(nothing), 320, 240, WHITE, 0);
    }
}

/* Drawing on the screen itself while there is a device: it lies over the last 3D picture, and the next one covers it. */
static void on_the_front()
{
    Rig rig;
    auto nothing = [] {};
    auto flip = [&] { OK(rig.front->Flip(nullptr, DDFLIP_WAIT)); };
    rig.clear(RED);
    flip();
    RECT part = {100, 100, 200, 200};
    colour_fill(rig.front, &part, 0x0000ff);
    Shot shot = shown(nothing);
    PIXEL(shot, 150, 150, BLUE, 0);
    PIXEL(shot, 50, 50, RED, 0);
    rig.clear(GREEN);
    flip();
    shot = shown(flip);
    PIXEL(shot, 150, 150, GREEN, 0);
    PIXEL(shot, 50, 50, GREEN, 0);
    PIXEL(read(rig.front), 150, 150, GREEN, 0); /* a program's own screen shot */
    /* Shown by a blit of the whole picture in place of a flip. */
    rig.clear(YELLOW);
    OK(rig.front->Blt(nullptr, rig.back, nullptr, DDBLT_WAIT, nullptr));
    PIXEL(shown([&] { OK(rig.front->Blt(nullptr, rig.back, nullptr, DDBLT_WAIT, nullptr)); }), 50, 50, YELLOW, 0);
    /* And by a blit of a part of it. */
    rig.clear(BLUE);
    OK(rig.front->Blt(&part, rig.back, &part, DDBLT_WAIT, nullptr));
    shot = shown(nothing);
    PIXEL(shot, 150, 150, BLUE, 0);
    PIXEL(shot, 50, 50, YELLOW, 0);
}

static void modes()
{
    Rig rig;
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    OK(rig.draw->GetDisplayMode(&desc));
    CHECK(desc.dwWidth == WIDTH && desc.dwHeight == HEIGHT && desc.ddpfPixelFormat.dwRGBBitCount == 32);
    struct Seen { bool small, large; } seen = {};
    OK(rig.draw->EnumDisplayModes(0, nullptr, &seen, [](DDSURFACEDESC2 *mode, void *context) -> HRESULT {
        auto &found = *static_cast<Seen *>(context);
        if (mode->ddpfPixelFormat.dwRGBBitCount == 16) found.small |= mode->dwWidth == 640 && mode->dwHeight == 480, found.large |= mode->dwWidth == 1024 && mode->dwHeight == 768;
        return DDENUMRET_OK;
    }));
    CHECK(seen.small && seen.large);
    struct Kinds { int hal, tnl; } kinds = {};
    OK(rig.d3d->EnumDevices([](char *, char *, D3DDEVICEDESC7 *device, void *context) -> HRESULT {
        auto &found = *static_cast<Kinds *>(context);
        found.hal += device->deviceGUID == IID_IDirect3DHALDevice, found.tnl += device->deviceGUID == IID_IDirect3DTnLHalDevice;
        return D3DENUMRET_OK;
    }, &kinds));
    CHECK(kinds.hal == 1 && kinds.tnl == 1);
}

/* A windowed program draws on a surface of its own and blits it to the desktop, clipped to its window. */
static void windowed()
{
    HWND window = make_window(320, 240);
    IDirectDraw7 *draw = nullptr;
    IDirect3D7 *d3d = nullptr;
    IDirect3DDevice7 *device = nullptr;
    IDirectDrawSurface7 *front = nullptr, *target = nullptr;
    IDirectDrawClipper *clipper = nullptr;
    OK(DirectDrawCreateEx(nullptr, reinterpret_cast<void **>(&draw), IID_IDirectDraw7, nullptr));
    OK(draw->SetCooperativeLevel(window, DDSCL_NORMAL));
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS, desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    OK(draw->CreateSurface(&desc, &front, nullptr));
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE;
    desc.dwWidth = 320, desc.dwHeight = 240;
    OK(draw->CreateSurface(&desc, &target, nullptr));
    OK(DirectDrawCreateClipper(0, &clipper, nullptr));
    OK(clipper->SetHWnd(0, window));
    OK(front->SetClipper(clipper));
    OK(draw->QueryInterface(IID_IDirect3D7, reinterpret_cast<void **>(&d3d)));
    OK(d3d->CreateDevice(IID_IDirect3DHALDevice, target, &device));
    if (device) {
        RECT client = {};
        GetClientRect(window, &client);
        ClientToScreen(window, reinterpret_cast<POINT *>(&client)), ClientToScreen(window, reinterpret_cast<POINT *>(&client) + 1);
        CHECK(client.right - client.left == 320 && client.bottom - client.top == 240);
        OK(device->Clear(0, nullptr, D3DCLEAR_TARGET, RED, 1, 0));
        auto present = [&] { OK(front->Blt(&client, target, nullptr, DDBLT_WAIT, nullptr)); };
        present();
        Shot shot = shown(present);
        CHECK(shot.width == 320 && shot.height == 240);
        PIXEL(shot, 5, 5, RED, 0);
        PIXEL(shot, 310, 230, RED, 0);
        /* Into a part of the window: the rest keeps the picture before. */
        OK(device->Clear(0, nullptr, D3DCLEAR_TARGET, BLUE, 1, 0));
        RECT half = client;
        half.right = client.left + 160;
        OK(front->Blt(&half, target, nullptr, DDBLT_WAIT, nullptr));
        shot = shown([] {});
        PIXEL(shot, 80, 120, BLUE, 0);
        PIXEL(shot, 240, 120, RED, 0);
        CHECK(device->Release() == 0);
        /* GDI has the window to itself again. */
        HDC dc = GetDC(window);
        HBRUSH brush = CreateSolidBrush(RGB(0, 255, 0));
        RECT all = {0, 0, 320, 240};
        FillRect(dc, &all, brush);
        ReleaseDC(window, dc);
        DeleteObject(brush);
        PIXEL(shown([] {}), 160, 120, GREEN, 0);
    }
    if (d3d) d3d->Release();
    clipper->Release(), target->Release(), front->Release();
    CHECK(draw->Release() == 0);
    DestroyWindow(window);
}

/* Two back buffers, and a depth buffer made together with nothing else. */
static void three_buffers()
{
    HWND window = make_window(WIDTH, HEIGHT);
    IDirectDraw7 *draw = nullptr;
    IDirect3D7 *d3d = nullptr;
    IDirect3DDevice7 *device = nullptr;
    IDirectDrawSurface7 *front = nullptr, *back = nullptr;
    OK(DirectDrawCreateEx(nullptr, reinterpret_cast<void **>(&draw), IID_IDirectDraw7, nullptr));
    OK(draw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
    OK(draw->SetDisplayMode(WIDTH, HEIGHT, 16, 0, 0));
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT, desc.dwBackBufferCount = 2;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE;
    OK(draw->CreateSurface(&desc, &front, nullptr));
    DDSCAPS2 caps = {};
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    OK(front->GetAttachedSurface(&caps, &back));
    OK(draw->QueryInterface(IID_IDirect3D7, reinterpret_cast<void **>(&d3d)));
    OK(d3d->CreateDevice(IID_IDirect3DHALDevice, back, &device));
    const DWORD colours[] = {RED, GREEN, BLUE, WHITE};
    for (DWORD colour : colours) {
        auto frame = [&] {
            OK(device->Clear(0, nullptr, D3DCLEAR_TARGET, colour, 1, 0));
            OK(front->Flip(nullptr, DDFLIP_WAIT));
        };
        frame();
        PIXEL(shown(frame), 320, 240, colour, 0);
    }
    CHECK(device->Release() == 0);
    d3d->Release(), back->Release(), front->Release();
    CHECK(draw->Release() == 0);
    DestroyWindow(window);
}

const Case screen_cases[] = {{"mixed", mixed}, {"mixed_16", mixed_16}, {"before_and_after", before_and_after}, {"on_the_front", on_the_front}, {"modes", modes},
    {"windowed", windowed}, {"three_buffers", three_buffers}, {nullptr, nullptr}};
