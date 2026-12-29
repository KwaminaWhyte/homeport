/* Direct3D 7: triangles, depth, blending, lights, fog, views and vertex buffers. */
#include "check.h"

#include <math.h>
#include <string.h>

static Shot read(IDirectDrawSurface7 *surface) { return read_surface<IDirectDrawSurface7, DDSURFACEDESC2>(surface); }

static void triangle_with(int bits, const GUID &kind)
{
    Rig rig(bits, true, kind);
    Screen corners[] = {{320, 100, 0.5f, 1, RED, 0, 0, 0}, {520, 380, 0.5f, 1, RED, 0, 0, 0}, {120, 380, 0.5f, 1, RED, 0, 0, 0}};
    rig.clear(BLUE);
    OK(rig.device->BeginScene());
    OK(rig.device->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, corners, 3, 0));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    CHECK(shot.width == WIDTH && shot.height == HEIGHT);
    PIXEL(shot, 320, 300, RED, 0);
    PIXEL(shot, 320, 98, BLUE, 0);
    PIXEL(shot, 100, 300, BLUE, 0);
    OK(rig.front->Flip(nullptr, DDFLIP_WAIT));
    Shot window = shown([&] { OK(rig.front->Flip(nullptr, DDFLIP_WAIT)); });
    CHECK(window.width == WIDTH && window.height == HEIGHT);
    PIXEL(window, 320, 300, RED, 0);
    PIXEL(window, 100, 300, BLUE, 0);
}
static void triangle() { triangle_with(32, IID_IDirect3DHALDevice); }
static void triangle_16() { triangle_with(16, IID_IDirect3DHALDevice); }
static void triangle_tnl() { triangle_with(32, IID_IDirect3DTnLHalDevice); }
static void triangle_rgb() { triangle_with(16, IID_IDirect3DRGBDevice); }

/* A pixel belongs to a rectangle when its whole-numbered place is inside, the right and lower edges not. */
static void edges()
{
    Rig rig;
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    rig.quad(Quad(100, 50, 200, 150, WHITE));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 100, 50, WHITE, 0);
    PIXEL(shot, 199, 149, WHITE, 0);
    PIXEL(shot, 99, 100, BLACK, 0);
    PIXEL(shot, 200, 100, BLACK, 0);
    PIXEL(shot, 150, 49, BLACK, 0);
    PIXEL(shot, 150, 150, BLACK, 0);
}

static void depth()
{
    Rig rig;
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ZENABLE, D3DZB_TRUE));
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 200, 200, RED, 0.3f));
    rig.quad(Quad(100, 0, 300, 200, GREEN, 0.6f)); /* behind */
    rig.quad(Quad(150, 0, 170, 200, BLUE, 0.1f));  /* in front */
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE));
    rig.quad(Quad(0, 100, 300, 200, WHITE, 0.2f));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ZFUNC, D3DCMP_GREATER));
    rig.quad(Quad(0, 0, 50, 50, YELLOW, 0.4f));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 25, 25, YELLOW, 0);
    PIXEL(shot, 120, 60, RED, 0);
    PIXEL(shot, 250, 60, GREEN, 0);
    PIXEL(shot, 160, 60, BLUE, 0);
    PIXEL(shot, 160, 150, BLUE, 0);
    PIXEL(shot, 250, 150, WHITE, 0);
    /* Depth filled by DirectDraw, as older games clear it. */
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx;
    fx.dwFillDepth = 0x4000; /* a quarter of 16 bits */
    OK(rig.depth->Blt(nullptr, nullptr, nullptr, DDBLT_DEPTHFILL | DDBLT_WAIT, &fx));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ZFUNC, D3DCMP_LESSEQUAL));
    OK(rig.device->BeginScene());
    rig.quad(Quad(400, 0, 450, 50, RED, 0.2f));
    rig.quad(Quad(450, 0, 500, 50, RED, 0.3f));
    OK(rig.device->EndScene());
    shot = read(rig.back);
    PIXEL(shot, 425, 25, RED, 0);
    PIXEL(shot, 475, 25, BLACK, 0);
}

static void clear_parts()
{
    Rig rig;
    rig.clear(BLUE);
    D3DRECT parts[] = {{{10}, {10}, {60}, {60}}, {{100}, {100}, {160}, {140}}};
    OK(rig.device->Clear(2, parts, D3DCLEAR_TARGET, RED, 1, 0));
    D3DVIEWPORT7 view = {320, 240, 100, 80, 0, 1}, got = {};
    OK(rig.device->SetViewport(&view));
    OK(rig.device->GetViewport(&got));
    CHECK(!memcmp(&view, &got, sizeof view));
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, GREEN, 1, 0)); /* only inside the view */
    OK(rig.device->BeginScene());
    auto all = square(1, 0.5f);
    D3DMATRIX one = identity();
    for (D3DTRANSFORMSTATETYPE which : {D3DTRANSFORMSTATE_WORLD, D3DTRANSFORMSTATE_VIEW, D3DTRANSFORMSTATE_PROJECTION}) OK(rig.device->SetTransform(which, &one));
    for (Solid &corner : all) corner.x *= 0.5f, corner.y *= 0.5f;
    OK(rig.device->SetRenderState(D3DRENDERSTATE_TEXTUREFACTOR, YELLOW));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR));
    OK(rig.device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_VERTEX, all.data(), 4, 0));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 30, 30, RED, 0);
    PIXEL(shot, 130, 120, RED, 0);
    PIXEL(shot, 80, 80, BLUE, 0);
    PIXEL(shot, 325, 245, GREEN, 0);
    PIXEL(shot, 370, 280, YELLOW, 0);
    PIXEL(shot, 415, 315, GREEN, 0);
    PIXEL(shot, 425, 280, BLUE, 0);
}

static void blend()
{
    Rig rig;
    rig.clear(BLUE);
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA));
    OK(rig.device->BeginScene());
    rig.quad(Quad(0, 0, 100, 100, 0x80ff0000));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE));
    rig.quad(Quad(100, 0, 200, 100, 0x00008000));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHAREF, 0x80));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATEREQUAL));
    rig.quad(Quad(200, 0, 300, 100, 0x7fffffff));
    rig.quad(Quad(300, 0, 400, 100, 0x80ffffff));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 50, 50, 0x80007f, 2);
    PIXEL(shot, 150, 50, 0x0080ff, 1);
    PIXEL(shot, 250, 50, BLUE, 0);
    PIXEL(shot, 350, 50, WHITE, 0);
}

static void look_ahead(Rig &rig)
{
    D3DMATRIX world = identity(), view = identity(), projection = identity();
    projection._11 = 480.0f / 640.0f, projection._33 = 100.0f / 99.0f, projection._34 = 1, projection._43 = -100.0f / 99.0f, projection._44 = 0;
    OK(rig.device->SetTransform(D3DTRANSFORMSTATE_WORLD, &world));
    OK(rig.device->SetTransform(D3DTRANSFORMSTATE_VIEW, &view));
    OK(rig.device->SetTransform(D3DTRANSFORMSTATE_PROJECTION, &projection));
}

static void light()
{
    Rig rig;
    look_ahead(rig);
    D3DMATERIAL7 material = {};
    material.diffuse.r = 1, material.diffuse.g = 0.5f, material.diffuse.a = 1;
    material.ambient.b = 1;
    D3DLIGHT7 lamp = {};
    lamp.dltType = D3DLIGHT_DIRECTIONAL;
    lamp.dcvDiffuse.r = lamp.dcvDiffuse.g = lamp.dcvDiffuse.b = 1;
    lamp.dvDirection.z = 1;
    OK(rig.device->SetMaterial(&material));
    OK(rig.device->SetLight(0, &lamp));
    OK(rig.device->LightEnable(0, TRUE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_AMBIENT, 0x00000040));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_LIGHTING, TRUE));
    rig.clear(BLACK);
    OK(rig.device->BeginScene());
    auto all = square(1, 2);
    OK(rig.device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_VERTEX, all.data(), 4, 0));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 320, 240, 0xff8040, 1);
    PIXEL(shot, 320 + 110, 240 + 110, 0xff8040, 1); /* a size of 1 at 2 away: 120 pixels each way */
    PIXEL(shot, 320 + 125, 240, BLACK, 0);
    lamp.dvDirection.z = 0.5f, lamp.dvDirection.x = sqrtf(0.75f); /* at 60 degrees */
    OK(rig.device->SetLight(0, &lamp));
    OK(rig.device->BeginScene());
    OK(rig.device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_VERTEX, all.data(), 4, 0));
    OK(rig.device->EndScene());
    PIXEL(read(rig.back), 320, 240, 0x804040, 1);
    D3DLIGHT7 got = {};
    OK(rig.device->GetLight(0, &got));
    CHECK(!memcmp(&got, &lamp, sizeof lamp));
}

static void fog()
{
    Rig rig;
    look_ahead(rig);
    float start = 2, end = 6;
    DWORD from, to;
    memcpy(&from, &start, 4), memcpy(&to, &end, 4);
    OK(rig.device->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_FOGCOLOR, BLUE));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_FOGVERTEXMODE, D3DFOG_LINEAR));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_FOGSTART, from));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_FOGEND, to));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_TEXTUREFACTOR, RED));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR));
    const float away[] = {2, 4, 6};
    const DWORD wanted[] = {RED, 0x80007f, BLUE};
    for (int i = 0; i < 3; ++i) {
        rig.clear(BLACK);
        OK(rig.device->BeginScene());
        auto all = square(1, away[i]);
        OK(rig.device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_VERTEX, all.data(), 4, 0));
        OK(rig.device->EndScene());
        PIXEL(read(rig.back), 320, 240, wanted[i], 2);
    }
    /* Ready-made vertices carry their own fog in the specular alpha: 255 is none. */
    OK(rig.device->SetRenderState(D3DRENDERSTATE_FOGVERTEXMODE, D3DFOG_NONE));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE));
    Quad half(0, 0, 100, 100, RED), none(100, 0, 200, 100, RED);
    for (Screen &corner : half.corners) corner.specular = 0x80000000;
    for (Screen &corner : none.corners) corner.specular = 0xff000000;
    OK(rig.device->BeginScene());
    rig.quad(half), rig.quad(none);
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 50, 50, 0x80007f, 2);
    PIXEL(shot, 150, 50, RED, 1);
}

static void vertex_buffers()
{
    Rig rig;
    D3DVERTEXBUFFERDESC desc = {};
    desc.dwSize = sizeof desc;
    desc.dwCaps = D3DVBCAPS_WRITEONLY, desc.dwFVF = D3DFVF_TLVERTEX, desc.dwNumVertices = 8;
    IDirect3DVertexBuffer7 *buffer = nullptr;
    OK(rig.d3d->CreateVertexBuffer(&desc, &buffer, 0));
    void *data = nullptr;
    DWORD size = 0;
    OK(buffer->Lock(DDLOCK_WAIT | DDLOCK_WRITEONLY, &data, &size));
    CHECK(size >= 8 * sizeof(Screen));
    memcpy(data, Quad(0, 0, 100, 100, RED).corners, 4 * sizeof(Screen));
    memcpy(static_cast<Screen *>(data) + 4, Quad(200, 0, 300, 100, GREEN).corners, 4 * sizeof(Screen));
    OK(buffer->Unlock());
    rig.clear(BLACK);
    WORD order[] = {0, 1, 2, 2, 1, 3};
    OK(rig.device->BeginScene());
    OK(rig.device->DrawPrimitiveVB(D3DPT_TRIANGLESTRIP, buffer, 0, 4, 0));
    OK(rig.device->DrawIndexedPrimitiveVB(D3DPT_TRIANGLELIST, buffer, 4, 4, order, 6, 0));
    Quad blue(400, 0, 500, 100, BLUE);
    OK(rig.device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, blue.corners, 4, order, 6, 0));
    Screen strided[4];
    memcpy(strided, Quad(500, 200, 600, 300, YELLOW).corners, sizeof strided);
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 90, 90, RED, 0);
    PIXEL(shot, 290, 90, GREEN, 0);
    PIXEL(shot, 490, 90, BLUE, 0);
    /* Vertices transformed on the processor into another buffer. */
    look_ahead(rig);
    IDirect3DVertexBuffer7 *from = nullptr;
    desc.dwCaps = D3DVBCAPS_SYSTEMMEMORY, desc.dwFVF = D3DFVF_VERTEX, desc.dwNumVertices = 4;
    OK(rig.d3d->CreateVertexBuffer(&desc, &from, 0));
    OK(from->Lock(DDLOCK_WAIT, &data, nullptr));
    memcpy(data, square(1, 2).data(), 4 * sizeof(Solid));
    OK(from->Unlock());
    OK(buffer->ProcessVertices(D3DVOP_TRANSFORM, 0, 4, from, 0, rig.device, 0));
    OK(buffer->Lock(DDLOCK_WAIT | DDLOCK_READONLY, &data, nullptr));
    const Screen *made = static_cast<Screen *>(data);
    CHECK(fabsf(made[0].x - 200) < 0.1f && fabsf(made[0].y - 120) < 0.1f && fabsf(made[0].w - 0.5f) < 0.001f);
    CHECK(fabsf(made[3].x - 440) < 0.1f && fabsf(made[3].y - 360) < 0.1f);
    OK(buffer->Unlock());
    CHECK(from->Release() == 0);
    CHECK(buffer->Release() == 0);
}

static void strided_and_lines()
{
    Rig rig;
    look_ahead(rig);
    rig.clear(BLACK);
    D3DVECTOR places[4];
    DWORD colours[4] = {GREEN, GREEN, GREEN, GREEN};
    auto all = square(1, 2);
    for (int i = 0; i < 4; ++i) places[i].x = all[size_t(i)].x, places[i].y = all[size_t(i)].y, places[i].z = all[size_t(i)].z;
    D3DDRAWPRIMITIVESTRIDEDDATA data = {};
    data.position.lpvData = places, data.position.dwStride = sizeof places[0];
    data.diffuse.lpvData = colours, data.diffuse.dwStride = sizeof colours[0];
    Screen fan[] = {{50, 50, 0, 1, RED, 0, 0, 0}, {90, 50, 0, 1, RED, 0, 0, 0}, {90, 90, 0, 1, RED, 0, 0, 0}, {50, 90, 0, 1, RED, 0, 0, 0}};
    Screen line[] = {{10, 400.0f, 0, 1, WHITE, 0, 0, 0}, {100, 400.0f, 0, 1, WHITE, 0, 0, 0}};
    OK(rig.device->BeginScene());
    OK(rig.device->DrawPrimitiveStrided(D3DPT_TRIANGLESTRIP, D3DFVF_XYZ | D3DFVF_DIFFUSE, &data, 4, 0));
    OK(rig.device->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, fan, 4, 0));
    OK(rig.device->DrawPrimitive(D3DPT_LINELIST, D3DFVF_TLVERTEX, line, 2, 0));
    OK(rig.device->EndScene());
    Shot shot = read(rig.back);
    PIXEL(shot, 320, 240, GREEN, 0);
    PIXEL(shot, 55, 85, RED, 0);
    PIXEL(shot, 85, 55, RED, 0);
    PIXEL(shot, 50, 400, WHITE, 0);
    PIXEL(shot, 50, 402, BLACK, 0);
}

static void state_blocks()
{
    Rig rig;
    DWORD block = 0, value = 0;
    OK(rig.device->BeginStateBlock());
    OK(rig.device->SetRenderState(D3DRENDERSTATE_FOGCOLOR, 0x123456));
    OK(rig.device->EndStateBlock(&block));
    OK(rig.device->SetRenderState(D3DRENDERSTATE_FOGCOLOR, 0x654321));
    OK(rig.device->ApplyStateBlock(block));
    OK(rig.device->GetRenderState(D3DRENDERSTATE_FOGCOLOR, &value));
    CHECK(value == 0x123456);
    OK(rig.device->DeleteStateBlock(block));
    D3DDEVICEDESC7 caps = {};
    OK(rig.device->GetCaps(&caps));
    CHECK(caps.dwMaxTextureWidth >= 2048 && caps.wMaxSimultaneousTextures >= 2 && caps.dwDeviceRenderBitDepth & DDBD_16);
    CHECK(caps.dpcTriCaps.dwTextureCaps & D3DPTEXTURECAPS_TRANSPARENCY);
}

const Case drawing_cases[] = {{"triangle", triangle}, {"triangle_16", triangle_16}, {"triangle_tnl", triangle_tnl}, {"triangle_rgb", triangle_rgb}, {"edges", edges},
    {"depth", depth}, {"clear_parts", clear_parts}, {"blend", blend}, {"light", light}, {"fog", fog}, {"vertex_buffers", vertex_buffers},
    {"strided_and_lines", strided_and_lines}, {"state_blocks", state_blocks}, {nullptr, nullptr}};
