/* What Direct3D 8 draws without shaders. */
#include "check.h"

static void clear()
{
    Rig rig;
    const D3DRECT corner = {0, 0, 16, 16};
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0xff123456, 1, 0));
    OK(rig.device->Clear(1, &corner, D3DCLEAR_TARGET, RED, 1, 0));
    Shot shot = rig.read();
    PIXEL(shot, 5, 5, RED, 0);
    PIXEL(shot, 16, 16, 0x123456, 0);
    PIXEL(shot, 63, 63, 0x123456, 0);
}

static void texture()
{
    static const DWORD four[] = {RED, GREEN, BLUE, WHITE};
    Rig rig;
    IDirect3DTexture8 *texture = rig.texture(2, 2, four);
    IDirect3DBaseTexture8 *set = nullptr;
    OK(rig.device->BeginScene());
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_POINT)); /* the samplers' states are the stages' here */
    rig.quad(0, 0, 32, 32, WHITE);
    OK(rig.device->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
    OK(rig.device->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
    OK(rig.device->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
    rig.quad(32, 32, 64, 64, WHITE);
    OK(rig.device->EndScene());
    Shot shot = rig.read();
    PIXEL(shot, 4, 4, RED, 0);
    PIXEL(shot, 28, 4, GREEN, 0);
    PIXEL(shot, 4, 28, BLUE, 0);
    PIXEL(shot, 28, 28, WHITE, 0);
    PIXEL(shot, 34, 34, RED, 2);
    PIXEL(shot, 48, 34, 0x788700, 3); /* half a pixel past the middle */
    PIXEL(shot, 40, 8, BLACK, 0);
    OK(rig.device->GetTexture(0, &set));
    CHECK(set == texture);
    if (set) set->Release();
    OK(rig.device->SetTexture(0, nullptr));
    CHECK(texture->Release() == 0);
}

static void transform()
{
    static const struct { float x, y, z; DWORD colour; } corners[] = {{-1, 1, 0, GREEN}, {1, 1, 0, GREEN}, {-1, -1, 0, GREEN}, {1, -1, 0, GREEN}};
    static const WORD order[] = {0, 1, 2, 2, 1, 3};
    Rig rig;
    D3DMATRIX world = identity(), read = {};
    world._11 = world._22 = 0.5f, world._41 = 0.5f; /* the middle of the right half */
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    OK(rig.device->SetTransform(D3DTS_WORLD, &world));
    OK(rig.device->GetTransform(D3DTS_WORLD, &read));
    CHECK(read._41 == 0.5f);
    OK(rig.device->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE));
    OK(rig.device->BeginScene());
    OK(rig.device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, 4, 2, order, D3DFMT_INDEX16, corners, sizeof corners[0]));
    OK(rig.device->EndScene());
    Shot shot = rig.read();
    PIXEL(shot, 48, 32, GREEN, 0);
    PIXEL(shot, 34, 18, GREEN, 0);
    PIXEL(shot, 30, 32, BLACK, 0);
    PIXEL(shot, 48, 14, BLACK, 0);
}

static void light()
{
    static const Solid facing[] = {{-1, 1, 0, 0, 0, -1}, {1, 1, 0, 0, 0, -1}, {-1, -1, 0, 0, 0, -1}, {1, -1, 0, 0, 0, -1}};
    Rig rig;
    D3DLIGHT8 light = {}, read = {};
    D3DMATERIAL8 material = {};
    BOOL on = FALSE;
    light.Type = D3DLIGHT_DIRECTIONAL, light.Diffuse = {1, 0.5f, 0, 1}, light.Direction = {0, 0, 1};
    material.Diffuse = {1, 1, 1, 1}, material.Emissive = {0, 0, 1, 1};
    OK(rig.device->SetRenderState(D3DRS_LIGHTING, TRUE));
    OK(rig.device->SetRenderState(D3DRS_AMBIENT, 0));
    OK(rig.device->SetLight(0, &light));
    OK(rig.device->LightEnable(0, TRUE));
    OK(rig.device->SetMaterial(&material));
    OK(rig.device->GetLight(0, &read));
    OK(rig.device->GetLightEnable(0, &on));
    CHECK(on && read.Type == D3DLIGHT_DIRECTIONAL && read.Diffuse.g == 0.5f);
    OK(rig.device->SetVertexShader(Solid::FVF));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, facing, sizeof facing[0]));
    PIXEL(rig.read(), 32, 32, 0xff80ff, 1);
    OK(rig.device->LightEnable(0, FALSE));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, facing, sizeof facing[0]));
    PIXEL(rig.read(), 32, 32, BLUE, 1);
}

static void stages()
{
    static const DWORD half[] = {GREY};
    Rig rig;
    DWORD value = 0, passes = 0;
    IDirect3DTexture8 *grey = rig.texture(1, 1, half);
    OK(rig.device->SetTexture(0, grey));
    OK(rig.device->SetRenderState(D3DRS_TEXTUREFACTOR, 0xff400000));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE));
    OK(rig.device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_ADD));
    OK(rig.device->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT));
    OK(rig.device->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR));
    OK(rig.device->GetTextureStageState(1, D3DTSS_COLOROP, &value));
    CHECK(value == D3DTOP_ADD);
    OK(rig.device->ValidateDevice(&passes));
    CHECK(passes == 1);
    rig.quad(0, 0, 64, 64, WHITE);
    PIXEL(rig.read(), 32, 32, 0xc08080, 1);
    OK(rig.device->SetTexture(0, nullptr));
    grey->Release();
}

static void z_and_fog()
{
    Rig rig;
    DWORD bias = 0;
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BLACK, 1, 0));
    OK(rig.device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE));
    rig.quad(0, 0, 32, 64, RED, 0.25f);
    rig.quad(0, 0, 64, 32, GREEN, 0.5f);
    Shot shot = rig.read();
    PIXEL(shot, 8, 8, RED, 0);
    PIXEL(shot, 48, 8, GREEN, 0);
    PIXEL(shot, 48, 48, BLACK, 0);
    /* The same depth fails LESS until the later one is brought nearer, which Direct3D 8 does in 16 steps. */
    OK(rig.device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESS));
    rig.quad(0, 0, 32, 32, BLUE, 0.25f);
    PIXEL(rig.read(), 8, 8, RED, 0);
    OK(rig.device->SetRenderState(D3DRS_ZBIAS, 8));
    OK(rig.device->GetRenderState(D3DRS_ZBIAS, &bias));
    CHECK(bias == 8);
    rig.quad(0, 0, 32, 32, BLUE, 0.25f);
    PIXEL(rig.read(), 8, 8, BLUE, 0);

    const float start = 0, end = 1;
    OK(rig.device->SetRenderState(D3DRS_ZBIAS, 0));
    OK(rig.device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE));
    OK(rig.device->SetRenderState(D3DRS_FOGENABLE, TRUE));
    OK(rig.device->SetRenderState(D3DRS_FOGCOLOR, WHITE));
    OK(rig.device->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR));
    OK(rig.device->SetRenderState(D3DRS_FOGSTART, *reinterpret_cast<const DWORD *>(&start)));
    OK(rig.device->SetRenderState(D3DRS_FOGEND, *reinterpret_cast<const DWORD *>(&end)));
    /* By z, because the projection has no perspective. */
    static const struct { float x, y, z; DWORD colour; } corners[] = {{-1, 1, 0.5f, BLACK}, {1, 1, 0.5f, BLACK}, {-1, -1, 0.5f, BLACK}, {1, -1, 0.5f, BLACK}};
    OK(rig.device->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof corners[0]));
    PIXEL(rig.read(), 32, 32, GREY, 2);
}

const Case drawing_cases[] = {{"clear", clear}, {"texture", texture}, {"transform", transform}, {"light", light}, {"stages", stages},
                              {"z_and_fog", z_and_fog}, {nullptr, nullptr}};
