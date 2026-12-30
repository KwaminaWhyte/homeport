/* What games do around their drawing: depth filled by a blit, several targets, new modes, copies out of the picture. */
#include "check.h"

#include "../../../kit/src/window/kit.h"

#include <string.h>

static Shot read(IDirectDrawSurface7 *surface) { return read_surface<IDirectDrawSurface7, DDSURFACEDESC2>(surface); }
static void fill(IDirectDrawSurface7 *surface, const std::function<DWORD(int, int)> &colour) { fill_surface<IDirectDrawSurface7, DDSURFACEDESC2>(surface, colour); }
static DDPIXELFORMAT xrgb() { return rgb_format(32, 0xff0000, 0xff00, 0xff); }

/* The usual way before Clear could do it. */
static void depth_fill()
{
    Rig rig;
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ZENABLE, D3DZB_TRUE));
    rig.clear(BLACK, 0); /* nothing passes */
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx, fx.dwFillDepth = 0xffff;
    RECT left = {0, 0, 320, 480};
    OK(rig.depth->Blt(&left, nullptr, nullptr, DDBLT_DEPTHFILL | DDBLT_WAIT, &fx));
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 640, 100, RED));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 160, 50, RED, 0);
    PIXEL(shot, 480, 50, BLACK, 0);
    fx.dwFillDepth = 0x4000;
    OK(rig.depth->Blt(nullptr, nullptr, nullptr, DDBLT_DEPTHFILL | DDBLT_WAIT, &fx));
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 200, 640, 300, GREEN, 0.5f));
    rig.quad(Quad(0, 300, 640, 400, BLUE, 0.1f));
    OK(rig.device->EndScene());
    shot = read(rig.back);
    PIXEL(shot, 160, 250, BLACK, 0);
    PIXEL(shot, 480, 250, BLACK, 0);
    PIXEL(shot, 160, 350, BLUE, 0);
    PIXEL(shot, 480, 350, BLUE, 0);
}

/* Two pictures drawn in turn, each keeping its own. */
static void two_targets()
{
    Rig rig;
    DDPIXELFORMAT format = xrgb();
    IDirectDrawSurface7 *one = rig.surface(DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY, WIDTH, HEIGHT, &format),
                        *two = rig.surface(DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY, WIDTH, HEIGHT, &format);
    struct { IDirectDrawSurface7 *surface; DWORD colour; } all[] = {{one, RED}, {two, GREEN}, {rig.back, BLUE}};
    for (auto &it : all) {
        OK(rig.device->SetRenderTarget(it.surface, 0));
        OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, it.colour, 1, 0));
    }
    for (auto &it : all) {
        OK(rig.device->SetRenderTarget(it.surface, 0));
        OK(rig.device->BeginScene());
        rig.quad(Quad(0, 0, 100, 100, WHITE));
        OK(rig.device->EndScene());
    }
    for (auto &it : all) {
        Shot shot = read(it.surface);
        PIXEL(shot, 50, 50, WHITE, 0);
        PIXEL(shot, 200, 200, it.colour, 0);
    }
    OK(rig.device->SetRenderTarget(rig.back, 0));
    one->Release(), two->Release();
}

/* Out of the 3D picture and back into it with blits. */
static void copies()
{
    Rig rig;
    DDPIXELFORMAT format = xrgb();
    IDirectDrawSurface7 *plain = rig.surface(DDSCAPS_OFFSCREENPLAIN, WIDTH, HEIGHT), *texture = rig.surface(DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY, 64, 64, &format);
    rig.clear(BLUE);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 64, 64, RED));
    OK(rig.device->EndScene());
    OK(plain->Blt(nullptr, rig.back, nullptr, DDBLT_WAIT, nullptr));
    RECT corner = {0, 0, 128, 64}, all = {0, 0, 64, 64};
    OK(texture->Blt(&all, rig.back, &corner, DDBLT_WAIT, nullptr)); /* squeezed to half */
    rig.clear(BLACK);
    DDCOLORKEY key = {0x0000ff, 0x0000ff};
    OK(plain->SetColorKey(DDCKEY_SRCBLT, &key));
    RECT from = {32, 32, 96, 96}, to = {200, 200, 328, 328};
    OK(rig.back->Blt(&to, plain, &from, DDBLT_KEYSRC | DDBLT_WAIT, nullptr)); /* twice the size, the blue left out */
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    OK(rig.device->BeginScene());
    rig.quad(Quad(400, 0, 464, 64, WHITE));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back), kept = read(plain);
    PIXEL(kept, 32, 32, RED, 0);
    PIXEL(kept, 300, 300, BLUE, 0);
    PIXEL(shot, 230, 230, RED, 0);
    PIXEL(shot, 300, 230, BLACK, 0);
    PIXEL(shot, 10, 10, BLACK, 0);
    PIXEL(shot, 416, 32, RED, 0);
    PIXEL(shot, 448, 32, BLUE, 0);
    OK(rig.device->SetTexture(0, nullptr));
    plain->Release(), texture->Release();
}

/* The same DirectDraw in another mode, as after a change in the options. */
static void new_mode()
{
    Rig rig(16);
    rig.clear(RED);
    OK(rig.front->Flip(nullptr, DDFLIP_WAIT));
    CHECK(rig.device->Release() == 0);
    rig.device = nullptr;
    rig.depth->Release(), rig.back->Release(), rig.front->Release();
    OK(rig.draw->SetDisplayMode(800, 600, 32, 0, 0));
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT, desc.dwBackBufferCount = 1;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE;
    OK(rig.draw->CreateSurface(&desc, &rig.front, nullptr));
    DDSCAPS2 caps = {};
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    OK(rig.front->GetAttachedSurface(&caps, &rig.back));
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format, format.dwFlags = DDPF_ZBUFFER, format.dwZBufferBitDepth = 32, format.dwZBitMask = 0xffffff;
    rig.depth = rig.surface(DDSCAPS_ZBUFFER | DDSCAPS_VIDEOMEMORY, 800, 600, &format);
    OK(rig.back->AddAttachedSurface(rig.depth));
    rig.make_device();
    D3DVIEWPORT7 view = {0, 0, 800, 600, 0, 1};
    OK(rig.device->SetViewport(&view));
    auto frame = [&] {
        rig.clear(GREEN);
        OK(rig.device->BeginScene());
        rig.quad(Quad(700, 500, 800, 600, BLUE));
        OK(rig.device->EndScene());
        /* 24 bits of depth filled by a blit: nearly at the front, so the square behind it stays away. */
        DDBLTFX fx = {};
        fx.dwSize = sizeof fx, fx.dwFillDepth = 0x400000;
        OK(rig.depth->Blt(nullptr, nullptr, nullptr, DDBLT_DEPTHFILL | DDBLT_WAIT, &fx));
        OK(rig.device->SetRenderState(D3DRENDERSTATE_ZENABLE, D3DZB_TRUE));
        OK(rig.device->BeginScene());
        rig.quad(Quad(0, 500, 100, 600, RED, 0.3f));
        rig.quad(Quad(100, 500, 200, 600, RED, 0.2f));
        OK(rig.device->EndScene());
        OK(rig.device->SetRenderState(D3DRENDERSTATE_ZENABLE, D3DZB_FALSE));
        OK(rig.front->Flip(nullptr, DDFLIP_WAIT));
    };
    frame();
    Shot shot = shown(frame);
    CHECK(shot.width == 800 && shot.height == 600);
    PIXEL(shot, 750, 550, BLUE, 0);
    PIXEL(shot, 50, 550, GREEN, 0);
    PIXEL(shot, 150, 550, RED, 0);
    PIXEL(shot, 5, 5, GREEN, 0);
}

/* The player makes the window larger while the game draws. The picture grows with it. */
static void resized()
{
    Rig rig;
    auto frame = [&] {
        rig.clear(GREEN);
        OK(rig.device->BeginScene());
        rig.quad(Quad(0, 0, 320, 480, RED));
        OK(rig.device->EndScene());
        OK(rig.front->Flip(nullptr, DDFLIP_WAIT));
        pump();
    };
    frame();
    CHECK(kit_test_option("--size", "0:900,700") == 2);
    for (int i = 0; i < 3; ++i) frame();
    Shot shot = shown(frame);
    PIXEL(shot, shot.width / 4, shot.height / 2, RED, 0);
    PIXEL(shot, shot.width * 3 / 4, shot.height / 2, GREEN, 0);
}

static void compressed()
{
    Rig rig;
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format, format.dwFlags = DDPF_FOURCC, format.dwFourCC = MAKEFOURCC('D', 'X', 'T', '1');
    IDirectDrawSurface7 *texture = rig.surface(DDSCAPS_TEXTURE, 8, 8, &format, DDSCAPS2_TEXTUREMANAGE);
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    OK(texture->Lock(nullptr, &desc, DDLOCK_WAIT | DDLOCK_WRITEONLY, nullptr));
    const WORD blocks[4][4] = {{0xf800, 0, 0, 0}, {0x07e0, 0, 0, 0}, {0x001f, 0, 0, 0}, {0xffff, 0, 0, 0}};
    memcpy(desc.lpSurface, blocks, sizeof blocks);
    OK(texture->Unlock(nullptr));
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 100, 100, WHITE));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 25, 25, RED, 0);
    PIXEL(shot, 75, 25, GREEN, 0);
    PIXEL(shot, 25, 75, BLUE, 0);
    PIXEL(shot, 75, 75, WHITE, 0);
    OK(rig.device->SetTexture(0, nullptr));
    texture->Release();
}

/* The modes of a texture's edges, a constant colour, and the alpha test. */
static void stages()
{
    Rig rig;
    DDPIXELFORMAT format = rgb_format(32, 0xff0000, 0xff00, 0xff, 0xff000000);
    IDirectDrawSurface7 *texture = rig.surface(DDSCAPS_TEXTURE, 8, 8, &format, DDSCAPS2_TEXTUREMANAGE);
    fill(texture, [](int x, int) { return x < 4 ? DWORD(RED) : 0x4000ff00; });
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 100, 50, WHITE, 0.5f, 2, 1)); /* repeats */
    OK(rig.device->SetTextureStageState(0, D3DTSS_ADDRESS, D3DTADDRESS_MIRROR));
    rig.quad(Quad(100, 0, 200, 50, WHITE, 0.5f, 2, 1));
    OK(rig.device->SetTextureStageState(0, D3DTSS_ADDRESS, D3DTADDRESS_CLAMP));
    rig.quad(Quad(200, 0, 300, 50, WHITE, 0.5f, 2, 1));
    /* Metal has borders of black, white and nothing only. */
    OK(rig.device->SetTextureStageState(0, D3DTSS_BORDERCOLOR, WHITE));
    OK(rig.device->SetTextureStageState(0, D3DTSS_ADDRESS, D3DTADDRESS_BORDER));
    rig.quad(Quad(300, 0, 400, 50, WHITE, 0.5f, 2, 1));
    OK(rig.device->SetTextureStageState(0, D3DTSS_ADDRESS, D3DTADDRESS_WRAP));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHAREF, 0x80));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATEREQUAL));
    rig.quad(Quad(400, 0, 500, 50, WHITE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_TEXTUREFACTOR, 0xff204060));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR));
    rig.quad(Quad(500, 0, 600, 50, WHITE));
    DWORD passes = 0;
    OK(rig.device->ValidateDevice(&passes));
    CHECK(passes == 1);
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    const DWORD wanted[6][4] = {{RED, GREEN, RED, GREEN}, {RED, GREEN, GREEN, RED}, {RED, GREEN, GREEN, GREEN}, {RED, GREEN, WHITE, WHITE},
        {RED, RED, BLACK, BLACK}, {0x204060, 0x204060, 0x204060, 0x204060}};
    for (UINT i = 0; i < 6; ++i)
        for (UINT part = 0; part < 4; ++part) PIXEL(shot, i * 100 + part * 25 + 12, 25, wanted[i][part], 0);
    OK(rig.device->SetTexture(0, nullptr));
    texture->Release();
}

/* The processor transforms the vertices, and the program looks at them. */
static void process_vertices()
{
    Rig rig;
    D3DMATRIX same = identity();
    for (D3DTRANSFORMSTATETYPE which : {D3DTRANSFORMSTATE_WORLD, D3DTRANSFORMSTATE_VIEW, D3DTRANSFORMSTATE_PROJECTION}) OK(rig.device->SetTransform(which, &same));
    D3DVERTEXBUFFERDESC desc = {sizeof desc, D3DVBCAPS_SYSTEMMEMORY, D3DFVF_VERTEX, 4};
    IDirect3DVertexBuffer7 *from = nullptr, *to = nullptr;
    OK(rig.d3d->CreateVertexBuffer(&desc, &from, 0));
    desc.dwFVF = D3DFVF_TLVERTEX;
    OK(rig.d3d->CreateVertexBuffer(&desc, &to, 0));
    void *data = nullptr;
    OK(from->Lock(DDLOCK_WAIT, &data, nullptr));
    auto corners = square(0.5f, 0.25f);
    memcpy(data, corners.data(), corners.size() * sizeof corners[0]);
    OK(from->Unlock());
    OK(to->ProcessVertices(D3DVOP_TRANSFORM, 0, 4, from, 0, rig.device, 0));
    OK(to->Lock(DDLOCK_WAIT | DDLOCK_READONLY, &data, nullptr));
    Screen first = {}, last = {};
    if (data) first = static_cast<Screen *>(data)[0], last = static_cast<Screen *>(data)[3];
    OK(to->Unlock());
    CHECK(first.x == 160 && first.y == 120 && first.z == 0.25f && first.w == 1);
    CHECK(last.x == 480 && last.y == 360 && last.u == 1 && last.v == 1);
    D3DVECTOR centres[] = {{{0}, {0}, {0.5f}}, {{5}, {0}, {0.5f}}};
    D3DVALUE sizes[] = {0.1f, 0.1f};
    DWORD hidden[2] = {};
    OK(rig.device->ComputeSphereVisibility(centres, sizes, 2, 0, hidden));
    CHECK(hidden[0] == 0 && hidden[1] == (D3DSTATUS_CLIPUNIONRIGHT | D3DSTATUS_CLIPINTERSECTIONRIGHT));
    CHECK(from->Release() == 0);
    CHECK(to->Release() == 0);
}

const Case frame_cases[] = {{"depth_fill", depth_fill}, {"two_targets", two_targets}, {"copies", copies}, {"new_mode", new_mode}, {"resized", resized},
    {"compressed", compressed}, {"stages", stages}, {"process_vertices", process_vertices}, {nullptr, nullptr}};
