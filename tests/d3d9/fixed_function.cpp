/* The fixed-function transform, lights, fog and texture stages. */
#include "check.h"

#include <algorithm>
#include <math.h>

/* A square 2 by 2 facing the eye, in the xy plane. */
static const Solid square[] = {{-1, 1, 0, 0, 0, -1, 0, 0}, {1, 1, 0, 0, 0, -1, 1, 0}, {-1, -1, 0, 0, 0, -1, 0, 1}, {1, -1, 0, 0, 0, -1, 1, 1}};

static void draw(Rig &rig)
{
    OK(rig.device->SetFVF(Solid::FVF));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, square, sizeof square[0]));
}

static void look(Rig &rig, const D3DMATRIX &world, float distance)
{
    D3DMATRIX view = identity(), projection = perspective(1, 1, 1, 101);
    view._43 = distance;
    OK(rig.device->SetTransform(D3DTS_WORLD, &world));
    OK(rig.device->SetTransform(D3DTS_VIEW, &view));
    OK(rig.device->SetTransform(D3DTS_PROJECTION, &projection));
}

static void white_light(Rig &rig, float x, float y, float z)
{
    D3DLIGHT9 light = {};
    light.Type = D3DLIGHT_DIRECTIONAL;
    light.Diffuse = {1, 1, 1, 1};
    light.Direction = {x, y, z};
    OK(rig.device->SetLight(0, &light));
    OK(rig.device->LightEnable(0, TRUE));
    OK(rig.device->SetRenderState(D3DRS_LIGHTING, TRUE));
}

static void material(Rig &rig, float r, float g, float b, float ambient = 0)
{
    D3DMATERIAL9 m = {};
    m.Diffuse = {r, g, b, 1};
    m.Ambient = {ambient, ambient, ambient, 1};
    OK(rig.device->SetMaterial(&m));
}

static void transform()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    material(rig, 0, 0, 0);
    D3DMATERIAL9 bright = {};
    bright.Emissive = {1, 1, 0, 1};
    OK(d->SetMaterial(&bright));
    OK(d->SetRenderState(D3DRS_LIGHTING, TRUE));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
    /* Half size, one unit to the right, a half up, 4 away: in clip space x from 0.25 to 0.75, y from 0 to 0.5. */
    D3DMATRIX world = identity();
    world._11 = world._22 = 0.5f, world._41 = 1, world._42 = 0.5f, world._43 = 1;
    look(rig, world, 3);
    draw(rig);
    Shot shot = rig.read();
    shot.save();
    UINT lit = shot.count(0xffff00), left = 64, right = 0, top = 64, bottom = 0;
    for (UINT i = 0; i < 4096; ++i) {
        if (shot.at(i % 64, i / 64) != 0xffff00) continue;
        left = std::min(left, i % 64), right = std::max(right, i % 64), top = std::min(top, i / 64), bottom = std::max(bottom, i / 64);
    }
    printf("%u pixels, x %u to %u, y %u to %u\n", lit, left, right, top, bottom);
    /* Direct3D 9 pixel centres are whole numbers, so 40 to 56 across covers pixels 40 to 56 less one edge. */
    CHECK(lit == 16 * 16);
    CHECK(right - left == 15 && bottom - top == 15);
    CHECK((left == 40 || left == 41) && (top == 16 || top == 17));

    D3DVIEWPORT9 view = {32, 0, 32, 32, 0, 1}, back;
    OK(d->SetViewport(&view));
    OK(d->GetViewport(&back));
    CHECK(back.X == 32 && back.Width == 32 && back.MaxZ == 1);
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLUE, 1, 0)); /* only the viewport */
    draw(rig);
    shot = rig.read();
    shot.save("_viewport");
    CHECK(shot.count(BLUE) + 8 * 8 == 32 * 32);
}

/* Diffuse is the cosine of the angle between the light and the surface. */
static void light()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    look(rig, identity(), 2);
    OK(d->SetRenderState(D3DRS_AMBIENT, 0xff202020));
    const float angles[] = {0, 30, 60, 100};
    for (float degrees : angles) {
        float a = degrees * float(M_PI) / 180;
        white_light(rig, sinf(a) * 2, 0, cosf(a) * 2); /* not of unit length: Direct3D makes it so */
        material(rig, 1, 0.5f, 0);
        OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
        draw(rig);
        float share = fmaxf(0, cosf(a));
        DWORD wanted = D3DCOLOR_XRGB(DWORD(255 * share + 0.5f), DWORD(127.5f * share + 0.5f), 0);
        Shot shot = rig.read();
        printf("%g degrees: %06x\n", double(degrees), unsigned(shot.at(32, 32)));
        PIXEL(shot, 32, 32, wanted, 1);
        if (degrees == 30) shot.save();
    }
    material(rig, 0, 0, 0, 1); /* ambient alone: the render state */
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
    draw(rig);
    Shot shot = rig.read();
    PIXEL(shot, 32, 32, 0x202020, 1);
    /* Turned about y, the normal turns with it. */
    float a = float(M_PI) / 4;
    D3DMATRIX world = identity();
    world._11 = cosf(a), world._13 = -sinf(a), world._31 = sinf(a), world._33 = cosf(a);
    look(rig, world, 2);
    white_light(rig, 0, 0, 1);
    material(rig, 1, 1, 1);
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
    draw(rig);
    shot = rig.read();
    PIXEL(shot, 32, 32, 0xb4b4b4, 1);
}

static void fog()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    auto number = [](float f) { union { float f; DWORD d; } u = {f}; return u.d; };
    D3DMATERIAL9 bright = {};
    bright.Emissive = {1, 0, 0, 1};
    OK(d->SetMaterial(&bright));
    OK(d->SetRenderState(D3DRS_LIGHTING, TRUE));
    OK(d->SetRenderState(D3DRS_FOGENABLE, TRUE));
    OK(d->SetRenderState(D3DRS_FOGCOLOR, BLUE));
    OK(d->SetRenderState(D3DRS_FOGSTART, number(2)));
    OK(d->SetRenderState(D3DRS_FOGEND, number(10)));
    OK(d->SetRenderState(D3DRS_FOGDENSITY, number(0.25f)));
    for (int kind = 0; kind < 3; ++kind) { /* linear by vertex, linear by pixel, exponential by vertex */
        OK(d->SetRenderState(D3DRS_FOGVERTEXMODE, kind == 0 ? D3DFOG_LINEAR : kind == 2 ? D3DFOG_EXP : D3DFOG_NONE));
        OK(d->SetRenderState(D3DRS_FOGTABLEMODE, kind == 1 ? D3DFOG_LINEAR : D3DFOG_NONE));
        for (float distance : {1.5f, 4.f, 8.f, 12.f}) {
            look(rig, identity(), distance);
            OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
            draw(rig);
            float left = kind == 2 ? expf(-0.25f * distance) : fminf(1, fmaxf(0, (10 - distance) / 8));
            Shot shot = rig.read();
            printf("kind %d, %g away: %06x\n", kind, double(distance), unsigned(shot.at(32, 32)));
            PIXEL(shot, 32, 32, D3DCOLOR_XRGB(DWORD(255 * left + 0.5f), 0, DWORD(255 * (1 - left) + 0.5f)), 2);
            if (distance == 4) shot.save(kind == 0 ? "" : kind == 1 ? "_table" : "_exp");
        }
    }
}

static void stages()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    const DWORD first = 0xff80ff40, second = 0xff4080ff;
    IDirect3DTexture9 *one = rig.texture(1, 1, D3DFMT_A8R8G8B8, &first, 4), *two = rig.texture(1, 1, D3DFMT_A8R8G8B8, &second, 4);
    const DWORD vertex = 0xffff8080;
    OK(d->SetTexture(0, one));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    OK(d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE));
    OK(d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE));
    auto step = [&](D3DTEXTUREOP op, int x, int y) {
        OK(d->SetTextureStageState(0, D3DTSS_COLOROP, op));
        rig.quad(float(x), float(y), float(x + 16), float(y + 16), vertex);
    };
    step(D3DTOP_MODULATE, 0, 0);
    step(D3DTOP_SELECTARG1, 16, 0);
    step(D3DTOP_SELECTARG2, 32, 0);
    step(D3DTOP_MODULATE2X, 48, 0);
    step(D3DTOP_ADD, 0, 16);
    OK(d->SetRenderState(D3DRS_TEXTUREFACTOR, 0xff102030));
    OK(d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR));
    step(D3DTOP_SELECTARG2, 16, 16);
    /* Two stages: the second texture times the first. */
    OK(d->SetTexture(1, two));
    OK(d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE));
    OK(d->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE));
    OK(d->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT));
    OK(d->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 0));
    step(D3DTOP_SELECTARG1, 32, 16);
    Shot shot = rig.read();
    shot.save();
    PIXEL(shot, 8, 8, 0x808020, 1);
    PIXEL(shot, 24, 8, 0x80ff40, 0);
    PIXEL(shot, 40, 8, 0xff8080, 0);
    PIXEL(shot, 56, 8, 0xffff40, 1);
    PIXEL(shot, 8, 24, 0xffffc0, 1);
    PIXEL(shot, 24, 24, 0x102030, 0);
    PIXEL(shot, 40, 24, 0x208040, 1);
    OK(d->SetTexture(0, nullptr));
    OK(d->SetTexture(1, nullptr));
    one->Release();
    two->Release();
}

/* MoltenVK has no null descriptors: things the game left out must still read as Direct3D 9 says. */
static void missing_inputs()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    /* Vertices with no colour are white; with no texture coordinates they use 0, 0. */
    struct Bare { float x, y, z, w; };
    const Bare corners[] = {{0, 0, 0.5f, 1}, {16, 0, 0.5f, 1}, {0, 16, 0.5f, 1}, {16, 16, 0.5f, 1}};
    OK(d->SetFVF(D3DFVF_XYZRHW));
    OK(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Bare)));
    /* A stage whose texture is missing. */
    OK(d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2));
    OK(d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE));
    OK(d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE));
    rig.quad(16, 0, 32, 16, GREEN);
    OK(d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE));
    rig.quad(32, 0, 48, 16, GREEN);
    OK(d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    rig.quad(48, 0, 64, 16, GREEN);
    Shot shot = rig.read();
    shot.save();
    printf("no texture: modulate %06x, select texture %06x\n", unsigned(shot.at(40, 8)), unsigned(shot.at(56, 8)));
    PIXEL(shot, 8, 8, WHITE, 0);
    PIXEL(shot, 24, 8, GREEN, 0);
    CHECK(shot.at(8, 40) == 0);
}

/* Shaders go through another part of DXVK than the fixed functions. ps_1_1: tex t0; mul r0, t0, v0. */
static void pixel_shader()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    const DWORD code[] = {0xffff0101, 0x42, 0xb00f0000, 0x05, 0x800f0000, 0xb0e40000, 0x90e40000, 0xffff};
    const DWORD texel = 0xffff8040;
    IDirect3DPixelShader9 *shader = nullptr;
    IDirect3DTexture9 *texture = rig.texture(1, 1, D3DFMT_X8R8G8B8, &texel, 4);
    OK(d->CreatePixelShader(code, &shader));
    OK(d->SetPixelShader(shader));
    OK(d->SetTexture(0, texture));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    rig.quad(0, 0, 32, 32, WHITE);
    rig.quad(32, 0, 64, 32, 0xff8080ff);
    Shot shot = rig.read();
    shot.save();
    PIXEL(shot, 16, 16, 0xff8040, 0);
    PIXEL(shot, 48, 16, 0x804040, 1);
    OK(d->SetPixelShader(nullptr));
    OK(d->SetTexture(0, nullptr));
    texture->Release();
    if (shader) shader->Release();
}

/* A depth texture gives 1 where the third coordinate is not beyond it, or 0. Our DXVK patch does the comparing. */
static void depth_compare()
{
    Rig rig;
    IDirect3DDevice9 *d = rig.device;
    IDirect3DTexture9 *depth = nullptr;
    IDirect3DSurface9 *surface = nullptr, *old = nullptr;
    OK(d->CreateTexture(64, 64, 1, D3DUSAGE_DEPTHSTENCIL, D3DFMT_D24S8, D3DPOOL_DEFAULT, &depth, nullptr));
    OK(depth->GetSurfaceLevel(0, &surface));
    OK(d->GetDepthStencilSurface(&old));
    OK(d->SetDepthStencilSurface(surface));
    OK(d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, RED, 0.5f, 0));
    OK(d->SetDepthStencilSurface(old));
    OK(d->SetTexture(0, depth));
    OK(d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    struct Deep { float x, y, z, w, u, v, r; };
    const Deep corners[] = {{-0.5f, -0.5f, 0, 1, 0, 0, 0}, {63.5f, -0.5f, 0, 1, 1, 0, 1}, {-0.5f, 63.5f, 0, 1, 0, 1, 0}, {63.5f, 63.5f, 0, 1, 1, 1, 1}};
    OK(d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0)));
    OK(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(Deep)));
    OK(d->SetTexture(0, nullptr));
    Shot shot = rig.read();
    shot.save();
    PIXEL(shot, 30, 32, WHITE, 0);
    PIXEL(shot, 34, 32, BLACK, 0);
    surface->Release(), old->Release(), depth->Release();
}

const Case fixed_function_cases[] = {{"transform", transform}, {"light", light}, {"fog", fog}, {"stages", stages},
                                     {"missing_inputs", missing_inputs}, {"pixel_shader", pixel_shader},
                                     {"depth_compare", depth_compare}, {nullptr, nullptr}};
