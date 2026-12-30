/* Clear, triangles, textures, blending and depth. */
#include "check.h"

#include <math.h>

static void clear()
{
    Rig rig;
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xff123456, 1, 0));
    Shot whole = rig.read();
    CHECK(whole.count(0x123456) == 64 * 64);
    D3DRECT part = {8, 16, 24, 48};
    OK(rig.device->Clear(1, &part, D3DCLEAR_TARGET, RED, 1, 0));
    Shot shot = rig.read();
    CHECK(shot.count(RED) == 16 * 32 && shot.count(0x123456) == 64 * 64 - 16 * 32);
    PIXEL(shot, 8, 16, RED, 0);
    PIXEL(shot, 23, 47, RED, 0);
    PIXEL(shot, 24, 47, 0x123456, 0);
    shot.save();
}

/* Corners red, green, blue; clockwise on screen, which is the front in Direct3D. */
static void winding()
{
    Rig rig;
    const Screen clockwise[] = {{32, 4, 0.5f, 1, RED, 0, 0}, {60, 60, 0.5f, 1, GREEN, 0, 0}, {4, 60, 0.5f, 1, BLUE, 0, 0}};
    const Screen other[] = {clockwise[0], clockwise[2], clockwise[1]};
    UINT drawn[4][2];
    const D3DCULL modes[] = {D3DCULL_NONE, D3DCULL_CW, D3DCULL_CCW};
    for (int mode = 0; mode < 3; ++mode) {
        for (int way = 0; way < 2; ++way) {
            OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
            OK(rig.device->SetRenderState(D3DRS_CULLMODE, modes[mode]));
            OK(rig.device->SetFVF(Screen::FVF));
            OK(rig.device->BeginScene());
            OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, way ? other : clockwise, sizeof(Screen)));
            OK(rig.device->EndScene());
            Shot shot = rig.read();
            drawn[mode][way] = 64 * 64 - shot.count(BLACK);
            if (mode == 2 && !way) {
                shot.save();
                PIXEL(shot, 32, 6, 0xf6040a, 12);
                PIXEL(shot, 57, 59, 0x04f60a, 16);
                PIXEL(shot, 7, 59, 0x040af6, 16);
                PIXEL(shot, 32, 41, 0x565455, 4); /* near the middle, a third of each */
                PIXEL(shot, 4, 4, BLACK, 0);
            }
        }
    }
    printf("pixels drawn: no cull %u and %u, cull clockwise %u and %u, cull counter %u and %u\n", drawn[0][0], drawn[0][1],
           drawn[1][0], drawn[1][1], drawn[2][0], drawn[2][1]);
    CHECK(drawn[0][0] == drawn[0][1] && abs(int(drawn[0][0]) - 56 * 56 / 2) < 30);
    CHECK(drawn[1][0] == 0 && drawn[1][1] == drawn[0][0]);
    CHECK(drawn[2][1] == 0 && drawn[2][0] == drawn[0][0]);
}

static const DWORD four[] = {RED, GREEN, BLUE, WHITE};

static void texture_point()
{
    Rig rig;
    DWORD texels[64];
    for (UINT i = 0; i < 64; ++i) texels[i] = D3DCOLOR_XRGB(i % 8 * 32, i / 8 * 32, 255 - i * 4);
    IDirect3DTexture9 *texture = rig.texture(8, 8, D3DFMT_X8R8G8B8, texels, 32);
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT));
    OK(rig.device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT));
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    rig.quad(0, 0, 8, 8, WHITE);     /* one texel to one pixel */
    rig.quad(16, 16, 48, 48, WHITE); /* four pixels to a texel each way */
    Shot shot = rig.read();
    UINT wrong = 0;
    for (UINT i = 0; i < 64; ++i) wrong += shot.at(i % 8, i / 8) != (texels[i] & 0xffffff);
    for (UINT y = 0; y < 32; ++y)
        for (UINT x = 0; x < 32; ++x) wrong += shot.at(16 + x, 16 + y) != (texels[y / 4 * 8 + x / 4] & 0xffffff);
    printf("%u of 1088 pixels wrong\n", wrong);
    CHECK(!wrong);
    PIXEL(shot, 8, 0, BLACK, 0);
    PIXEL(shot, 0, 8, BLACK, 0);
    shot.save();
    texture->Release();
}

/* A 2 by 2 texture over 32 by 32 pixels: each value is worked out here and compared. */
static void texture_linear()
{
    Rig rig;
    IDirect3DTexture9 *texture = rig.texture(2, 2, D3DFMT_X8R8G8B8, four, 8);
    OK(rig.device->SetTexture(0, texture));
    for (int i = 0; i < 2; ++i) {
        OK(rig.device->SetSamplerState(0, i ? D3DSAMP_MINFILTER : D3DSAMP_MAGFILTER, D3DTEXF_LINEAR));
        OK(rig.device->SetSamplerState(0, i ? D3DSAMP_ADDRESSU : D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP));
    }
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    rig.quad(0, 0, 32, 32, WHITE);
    Shot shot = rig.read();
    shot.save();
    int worst = 0;
    for (UINT y = 0; y < 32; ++y) {
        for (UINT x = 0; x < 32; ++x) {
            float across = fminf(1, fmaxf(0, (float(x) + 0.5f) / 16 - 0.5f)), down = fminf(1, fmaxf(0, (float(y) + 0.5f) / 16 - 0.5f));
            for (int shift = 0; shift < 24; shift += 8) {
                auto c = [&](int i) { return float(four[i] >> shift & 255); };
                float value = (c(0) * (1 - across) + c(1) * across) * (1 - down) + (c(2) * (1 - across) + c(3) * across) * down;
                int off = abs(int(shot.at(x, y) >> shift & 255) - int(value + 0.5f));
                if (off > worst) worst = off;
            }
        }
    }
    printf("worst difference from bilinear: %d of 255\n", worst);
    CHECK(worst <= 2);
    PIXEL(shot, 0, 0, RED, 0);
    PIXEL(shot, 31, 31, WHITE, 0);
    texture->Release();
}

static void alpha_blend()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLUE, 1, 0));
    OK(d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE));
    OK(d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA));
    OK(d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA));
    rig.quad(0, 0, 16, 16, 0x80ff0000);
    rig.quad(16, 0, 32, 16, 0x40ff0000);
    OK(d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE));
    OK(d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE));
    rig.quad(0, 16, 16, 32, 0x00402040);
    OK(d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR));
    OK(d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO));
    rig.quad(16, 16, 32, 32, 0xffffff80);
    OK(d->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE));
    OK(d->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE));
    OK(d->SetRenderState(D3DRS_ALPHAREF, 0x80));
    OK(d->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL));
    rig.quad(32, 0, 48, 16, 0x7fffffff);
    rig.quad(48, 0, 64, 16, 0x80ffffff);
    Shot shot = rig.read();
    shot.save();
    PIXEL(shot, 8, 8, 0x80007f, 1);
    PIXEL(shot, 24, 8, 0x4000bf, 1);
    PIXEL(shot, 8, 24, 0x4020ff, 0);
    PIXEL(shot, 24, 24, 0x000080, 0);
    PIXEL(shot, 40, 8, BLUE, 0);
    PIXEL(shot, 56, 8, WHITE, 0);
}

static void z_test()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    OK(d->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE));
    OK(d->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
    rig.quad(8, 8, 40, 40, RED, 0.25f);
    rig.quad(24, 24, 56, 56, GREEN, 0.75f); /* behind */
    OK(d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE));
    rig.quad(8, 8, 16, 16, BLUE, 0.1f); /* in front, leaves no depth */
    OK(d->SetRenderState(D3DRS_ZWRITEENABLE, TRUE));
    rig.quad(12, 12, 16, 16, WHITE, 0.2f);
    OK(d->SetRenderState(D3DRS_ZFUNC, D3DCMP_GREATER));
    rig.quad(32, 32, 48, 48, GREY, 0.5f); /* only over the red */
    Shot shot = rig.read();
    shot.save();
    PIXEL(shot, 20, 20, RED, 0);
    PIXEL(shot, 30, 30, RED, 0);
    PIXEL(shot, 50, 50, GREEN, 0);
    PIXEL(shot, 9, 9, BLUE, 0);
    PIXEL(shot, 13, 13, WHITE, 0);
    PIXEL(shot, 36, 36, GREY, 0);
    PIXEL(shot, 44, 44, GREEN, 0);
}

/* Depth beyond the ends of the range is cut off when clipping is on, for triangles through the transform. */
static void clipping()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    D3DMATRIX one = identity();
    OK(d->SetTransform(D3DTS_WORLD, &one));
    OK(d->SetTransform(D3DTS_VIEW, &one));
    OK(d->SetTransform(D3DTS_PROJECTION, &one));
    struct Flat { float x, y, z; DWORD colour; };
    /* z runs from -1 on the left to 2 on the right, so only the middle third is inside. */
    const Flat corners[] = {{-1, 1, -1, RED}, {1, 1, 2, RED}, {-1, -1, -1, RED}, {1, -1, 2, RED}};
    for (int clip = 1; clip >= 0; --clip) {
        OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
        OK(d->SetRenderState(D3DRS_CLIPPING, DWORD(clip)));
        OK(d->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE));
        OK(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Flat)));
        Shot shot = rig.read();
        printf("clipping %d: %u of 4096 pixels\n", clip, shot.count(RED));
        if (!clip) continue; /* what an unclipped triangle does is up to the card */
        shot.save();
        PIXEL(shot, 10, 32, BLACK, 0);
        PIXEL(shot, 32, 32, RED, 0);
        PIXEL(shot, 54, 32, BLACK, 0);
    }
}

const Case drawing_cases[] = {{"clear", clear}, {"winding", winding}, {"texture_point", texture_point}, {"texture_linear", texture_linear},
                              {"alpha_blend", alpha_blend}, {"z_test", z_test}, {"clipping", clipping}, {nullptr, nullptr}};
