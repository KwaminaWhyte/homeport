/* Direct3D 6, 5 and 3, on the DirectDraw versions of their time. */
#include "check.h"

#include <string.h>

/* The first DirectDraw in a full screen of 16 bits, with a back buffer and a depth buffer made as version 5 and before do. */
struct Old {
    HWND window;
    IDirectDraw *draw = nullptr;
    IDirectDrawSurface *front = nullptr, *back = nullptr, *depth = nullptr;

    explicit Old(DWORD bits = 16)
    {
        window = make_window(WIDTH, HEIGHT);
        OK(DirectDrawCreate(nullptr, &draw, nullptr));
        OK(draw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
        OK(draw->SetDisplayMode(WIDTH, HEIGHT, bits));
        DDSURFACEDESC desc = {};
        desc.dwSize = sizeof desc;
        desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT, desc.dwBackBufferCount = 1;
        desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE;
        OK(draw->CreateSurface(&desc, &front, nullptr));
        DDSCAPS caps = {DDSCAPS_BACKBUFFER};
        OK(front->GetAttachedSurface(&caps, &back));
        desc = {};
        desc.dwSize = sizeof desc;
        desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_ZBUFFERBITDEPTH;
        desc.dwWidth = WIDTH, desc.dwHeight = HEIGHT, desc.dwZBufferBitDepth = 16;
        desc.ddsCaps.dwCaps = DDSCAPS_ZBUFFER | DDSCAPS_VIDEOMEMORY;
        OK(draw->CreateSurface(&desc, &depth, nullptr));
        OK(back->AddAttachedSurface(depth));
    }
    ~Old()
    {
        depth->Release(), back->Release(), front->Release();
        CHECK(draw->Release() == 0);
        DestroyWindow(window);
    }
    IDirectDrawSurface *texture(const std::function<DWORD(int, int)> &colour, const DDPIXELFORMAT &format, DWORD caps = 0)
    {
        DDSURFACEDESC desc = {};
        desc.dwSize = sizeof desc;
        desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
        desc.dwWidth = desc.dwHeight = 8, desc.ddsCaps.dwCaps = DDSCAPS_TEXTURE | caps, desc.ddpfPixelFormat = format;
        IDirectDrawSurface *made = nullptr;
        OK(draw->CreateSurface(&desc, &made, nullptr));
        if (made) fill_surface<IDirectDrawSurface, DDSURFACEDESC>(made, colour);
        return made;
    }
    Shot read() { return read_surface<IDirectDrawSurface, DDSURFACEDESC>(back); }
    Shot flipped()
    {
        auto flip = [&] { OK(front->Flip(nullptr, DDFLIP_WAIT)); };
        flip();
        return shown(flip);
    }
};
static const DDPIXELFORMAT rgb565() { return rgb_format(16, 0xf800, 0x7e0, 0x1f); }
static DWORD halves(int x, int) { return x < 4 ? GREEN : BLUE; }

static D3DMATERIAL plain_material(float r, float g, float b)
{
    D3DMATERIAL material = {};
    material.dwSize = sizeof material;
    material.diffuse.r = material.ambient.r = r, material.diffuse.g = material.ambient.g = g, material.diffuse.b = material.ambient.b = b;
    material.diffuse.a = 1, material.dwRampSize = 1;
    return material;
}

static void version_5()
{
    Old old;
    IDirect3D2 *d3d = nullptr;
    IDirect3DDevice2 *device = nullptr;
    IDirect3DViewport2 *view = nullptr;
    IDirect3DMaterial2 *material = nullptr;
    OK(old.draw->QueryInterface(IID_IDirect3D2, reinterpret_cast<void **>(&d3d)));
    if (!d3d) return;
    OK(d3d->CreateDevice(IID_IDirect3DHALDevice, old.back, &device));
    if (!device) return;
    OK(d3d->CreateViewport(&view, nullptr));
    OK(device->AddViewport(view));
    D3DVIEWPORT2 all = {sizeof all, 0, 0, WIDTH, HEIGHT, -1, 1, 2, 2, 0, 1};
    OK(view->SetViewport2(&all));
    OK(device->SetCurrentViewport(view));
    OK(d3d->CreateMaterial(&material, nullptr));
    D3DMATERIAL grey = plain_material(1, 1, 0);
    OK(material->SetMaterial(&grey));
    D3DMATERIALHANDLE handle = 0;
    OK(material->GetHandle(device, &handle));
    OK(view->SetBackground(handle));
    D3DRECT screen = {{0}, {0}, {WIDTH}, {HEIGHT}};
    OK(view->Clear(1, &screen, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER));

    IDirectDrawSurface *surface = old.texture(halves, rgb565());
    IDirect3DTexture2 *texture = nullptr;
    OK(surface->QueryInterface(IID_IDirect3DTexture2, reinterpret_cast<void **>(&texture)));
    D3DTEXTUREHANDLE number = 0;
    OK(texture->GetHandle(device, &number));
    CHECK(number);

    OK(device->BeginScene());
    OK(device->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE));
    OK(device->SetRenderState(D3DRENDERSTATE_ZENABLE, TRUE));
    OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DVT_TLVERTEX, Quad(0, 0, 100, 100, RED, 0.2f).corners, 4, 0));
    OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DVT_TLVERTEX, Quad(50, 0, 150, 100, WHITE, 0.6f).corners, 4, 0));
    OK(device->SetRenderState(D3DRENDERSTATE_TEXTUREHANDLE, number));
    OK(device->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_DECAL));
    OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DVT_TLVERTEX, Quad(200, 0, 300, 100, WHITE).corners, 4, 0));
    OK(device->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE));
    OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DVT_TLVERTEX, Quad(300, 0, 400, 100, 0xff808080).corners, 4, 0));
    OK(device->SetRenderState(D3DRENDERSTATE_TEXTUREHANDLE, 0));
    /* Vertex by vertex. */
    OK(device->Begin(D3DPT_TRIANGLESTRIP, D3DVT_TLVERTEX, 0));
    Quad one(400, 0, 500, 100, BLUE);
    for (Screen &corner : one.corners) OK(device->Vertex(&corner));
    OK(device->End(0));
    Quad two(500, 0, 600, 100, GREEN);
    OK(device->BeginIndexed(D3DPT_TRIANGLELIST, D3DVT_TLVERTEX, two.corners, 4, 0));
    for (WORD index : {0, 1, 2, 2, 1, 3}) OK(device->Index(index));
    OK(device->End(0));
    /* Lit by nothing but the vertex colours, through the matrices. */
    D3DMATRIX same = identity();
    for (D3DTRANSFORMSTATETYPE which : {D3DTRANSFORMSTATE_WORLD, D3DTRANSFORMSTATE_VIEW, D3DTRANSFORMSTATE_PROJECTION}) OK(device->SetTransform(which, &same));
    D3DLVERTEX lit[4] = {};
    for (int i = 0; i < 4; ++i) lit[i].x = i & 1 ? 0.1f : -0.1f, lit[i].y = i & 2 ? -0.1f : 0.1f, lit[i].z = 0.5f, lit[i].color = GREEN;
    OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DVT_LVERTEX, lit, 4, 0));
    OK(device->EndScene());
    Shot shot = old.flipped();
    PIXEL(shot, 25, 50, RED, 0);
    PIXEL(shot, 75, 50, RED, 0);
    PIXEL(shot, 125, 50, WHITE, 0);
    PIXEL(shot, 225, 50, GREEN, 0);
    PIXEL(shot, 275, 50, BLUE, 0);
    PIXEL(shot, 325, 50, 0x008000, 8);
    PIXEL(shot, 450, 50, BLUE, 0);
    PIXEL(shot, 550, 50, GREEN, 0);
    PIXEL(shot, 320, 240, GREEN, 0);
    PIXEL(shot, 320, 300, YELLOW, 0);
    texture->Release();
    if (surface) surface->Release();
    OK(device->DeleteViewport(view));
    material->Release(), view->Release();
    CHECK(device->Release() == 0);
    d3d->Release();
}

static void version_6()
{
    HWND window = make_window(WIDTH, HEIGHT);
    IDirectDraw *first = nullptr;
    IDirectDraw4 *draw = nullptr;
    IDirectDrawSurface4 *front = nullptr, *back = nullptr;
    IDirect3D3 *d3d = nullptr;
    IDirect3DDevice3 *device = nullptr;
    IDirect3DViewport3 *view = nullptr;
    OK(DirectDrawCreate(nullptr, &first, nullptr));
    OK(first->QueryInterface(IID_IDirectDraw4, reinterpret_cast<void **>(&draw)));
    first->Release();
    OK(draw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
    OK(draw->SetDisplayMode(WIDTH, HEIGHT, 32, 0, 0));
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT, desc.dwBackBufferCount = 1;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE;
    OK(draw->CreateSurface(&desc, &front, nullptr));
    DDSCAPS2 caps = {};
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    OK(front->GetAttachedSurface(&caps, &back));
    OK(draw->QueryInterface(IID_IDirect3D3, reinterpret_cast<void **>(&d3d)));
    if (!d3d) return;
    OK(d3d->CreateDevice(IID_IDirect3DHALDevice, back, &device, nullptr));
    if (!device) return;
    OK(d3d->CreateViewport(&view, nullptr));
    OK(device->AddViewport(view));
    D3DVIEWPORT2 all = {sizeof all, 0, 0, WIDTH, HEIGHT, -1, 1, 2, 2, 0, 1};
    OK(view->SetViewport2(&all));
    OK(device->SetCurrentViewport(view));
    D3DRECT screen = {{0}, {0}, {WIDTH}, {HEIGHT}};
    OK(view->Clear2(1, &screen, D3DCLEAR_TARGET, GREY, 1, 0));

    IDirectDrawSurface4 *surfaces[2] = {};
    IDirect3DTexture2 *textures[2] = {};
    for (int i = 0; i < 2; ++i) {
        desc = {};
        desc.dwSize = sizeof desc;
        desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
        desc.dwWidth = desc.dwHeight = 8, desc.ddsCaps.dwCaps = DDSCAPS_TEXTURE, desc.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE;
        desc.ddpfPixelFormat = rgb_format(32, 0xff0000, 0xff00, 0xff);
        OK(draw->CreateSurface(&desc, &surfaces[i], nullptr));
        fill_surface<IDirectDrawSurface4, DDSURFACEDESC2>(surfaces[i], [i](int x, int y) { return i ? y < 4 ? 0xff808080 : WHITE : halves(x, y); });
        OK(surfaces[i]->QueryInterface(IID_IDirect3DTexture2, reinterpret_cast<void **>(&textures[i])));
        OK(device->SetTexture(DWORD(i), textures[i]));
        OK(device->SetTextureStageState(DWORD(i), D3DTSS_COLOROP, i ? D3DTOP_MODULATE : D3DTOP_SELECTARG1));
        OK(device->SetTextureStageState(DWORD(i), D3DTSS_COLORARG1, D3DTA_TEXTURE));
        OK(device->SetTextureStageState(DWORD(i), D3DTSS_COLORARG2, D3DTA_CURRENT));
        OK(device->SetTextureStageState(DWORD(i), D3DTSS_TEXCOORDINDEX, 0));
    }
    OK(device->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE));
    OK(device->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE));
    OK(device->BeginScene());
    OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_TLVERTEX, Quad(0, 0, 100, 100, WHITE).corners, 4, 0));
    OK(device->SetTexture(0, nullptr));
    OK(device->SetTexture(1, nullptr));
    OK(device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE));
    OK(device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE));
    Quad indexed(400, 0, 500, 100, YELLOW);
    OK(device->BeginIndexed(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, indexed.corners, 4, 0));
    for (WORD index : {0, 1, 2, 2, 1, 3}) OK(device->Index(index));
    OK(device->End(0));
    D3DVERTEXBUFFERDESC wanted = {sizeof wanted, D3DVBCAPS_WRITEONLY, D3DFVF_TLVERTEX, 4};
    IDirect3DVertexBuffer *buffer = nullptr;
    OK(d3d->CreateVertexBuffer(&wanted, &buffer, 0, nullptr));
    void *data = nullptr;
    OK(buffer->Lock(DDLOCK_WAIT | DDLOCK_WRITEONLY, &data, nullptr));
    memcpy(data, Quad(200, 0, 300, 100, RED).corners, 4 * sizeof(Screen));
    OK(buffer->Unlock());
    OK(device->DrawPrimitiveVB(D3DPT_TRIANGLESTRIP, buffer, 0, 4, 0));
    OK(device->EndScene());
    auto flip = [&] { OK(front->Flip(nullptr, DDFLIP_WAIT)); };
    flip();
    Shot shot = shown(flip);
    PIXEL(shot, 25, 25, 0x008000, 1);
    PIXEL(shot, 75, 25, 0x000080, 1);
    PIXEL(shot, 25, 75, GREEN, 0);
    PIXEL(shot, 75, 75, BLUE, 0);
    PIXEL(shot, 250, 50, RED, 0);
    PIXEL(shot, 450, 50, YELLOW, 0);
    PIXEL(shot, 400, 300, GREY, 0);
    CHECK(buffer->Release() == 0);
    for (int i = 0; i < 2; ++i) textures[i]->Release(), surfaces[i]->Release();
    OK(device->DeleteViewport(view));
    view->Release();
    CHECK(device->Release() == 0);
    d3d->Release(), back->Release(), front->Release();
    CHECK(draw->Release() == 0);
    DestroyWindow(window);
}

/* Alpha of compressed textures with the default blend mode: a texture's own takes the place of the vertices', whose alpha
 * counts where the texture has none, as in the opaque parts of DXT1. */
static IDirectDrawSurface *compressed(Old &old, DWORD code, const void *blocks, size_t size)
{
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format, format.dwFlags = DDPF_FOURCC, format.dwFourCC = code;
    DDSURFACEDESC desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    desc.dwWidth = 8, desc.dwHeight = 4, desc.ddsCaps.dwCaps = DDSCAPS_TEXTURE, desc.ddpfPixelFormat = format;
    IDirectDrawSurface *made = nullptr;
    OK(old.draw->CreateSurface(&desc, &made, nullptr));
    if (!made) return nullptr;
    desc = {};
    desc.dwSize = sizeof desc;
    OK(made->Lock(nullptr, &desc, DDLOCK_WAIT, nullptr));
    if (desc.lpSurface) memcpy(desc.lpSurface, blocks, size);
    OK(made->Unlock(nullptr));
    return made;
}

template <class Device, class Draw> static void compressed_alpha(Old &old, Device *device, const Draw &draw)
{
    /* Two blocks of red each. DXT1: opaque, then transparent. DXT3 and DXT5: about half, then opaque. */
    const WORD one[] = {0xf800, 0, 0, 0, 0, 0xffff, 0xffff, 0xffff};
    const WORD three[] = {0x8888, 0x8888, 0x8888, 0x8888, 0xf800, 0, 0, 0, 0xffff, 0xffff, 0xffff, 0xffff, 0xf800, 0, 0, 0};
    const WORD five[] = {0x0088, 0, 0, 0, 0xf800, 0, 0, 0, 0x00ff, 0, 0, 0, 0xf800, 0, 0, 0};
    IDirectDrawSurface *surfaces[] = {compressed(old, MAKEFOURCC('D', 'X', 'T', '1'), one, sizeof one),
        compressed(old, MAKEFOURCC('D', 'X', 'T', '3'), three, sizeof three), compressed(old, MAKEFOURCC('D', 'X', 'T', '5'), five, sizeof five)};
    OK(device->BeginScene());
    OK(device->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE));
    OK(device->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE));
    draw(nullptr, Quad(0, 0, 300, 100, BLUE));
    OK(device->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE));
    OK(device->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA));
    OK(device->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA));
    for (int i = 0; i < 3; ++i)
        if (surfaces[i]) draw(surfaces[i], Quad(float(i) * 100, 0, float(i) * 100 + 100, 100, 0x40ffffff));
    OK(device->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE));
    OK(device->EndScene());
    Shot shot = old.read();
    PIXEL(shot, 25, 50, 0x4000bf, 8);
    PIXEL(shot, 75, 50, BLUE, 0);
    PIXEL(shot, 125, 50, 0x880077, 8);
    PIXEL(shot, 175, 50, RED, 0);
    PIXEL(shot, 225, 50, 0x880077, 8);
    PIXEL(shot, 275, 50, RED, 0);
    for (IDirectDrawSurface *surface : surfaces) if (surface) surface->Release();
}

static void compressed_5()
{
    Old old;
    IDirect3D2 *d3d = nullptr;
    IDirect3DDevice2 *device = nullptr;
    IDirect3DViewport2 *view = nullptr;
    OK(old.draw->QueryInterface(IID_IDirect3D2, reinterpret_cast<void **>(&d3d)));
    OK(d3d->CreateDevice(IID_IDirect3DHALDevice, old.back, &device));
    if (!device) return;
    OK(d3d->CreateViewport(&view, nullptr));
    OK(device->AddViewport(view));
    D3DVIEWPORT2 all = {sizeof all, 0, 0, WIDTH, HEIGHT, -1, 1, 2, 2, 0, 1};
    OK(view->SetViewport2(&all));
    OK(device->SetCurrentViewport(view));
    compressed_alpha(old, device, [&](IDirectDrawSurface *surface, const Quad &quad) {
        D3DTEXTUREHANDLE number = 0;
        IDirect3DTexture2 *texture = nullptr;
        if (surface) {
            OK(surface->QueryInterface(IID_IDirect3DTexture2, reinterpret_cast<void **>(&texture)));
            OK(texture->GetHandle(device, &number));
        }
        OK(device->SetRenderState(D3DRENDERSTATE_TEXTUREHANDLE, number));
        Screen corners[4];
        memcpy(corners, quad.corners, sizeof corners);
        OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DVT_TLVERTEX, corners, 4, 0));
        if (texture) texture->Release();
    });
    OK(device->SetRenderState(D3DRENDERSTATE_TEXTUREHANDLE, 0));
    OK(device->DeleteViewport(view));
    view->Release();
    CHECK(device->Release() == 0);
    d3d->Release();
}

static void compressed_6()
{
    Old old;
    IDirect3D3 *d3d = nullptr;
    IDirect3DDevice3 *device = nullptr;
    IDirect3DViewport3 *view = nullptr;
    IDirectDrawSurface4 *target = nullptr;
    OK(old.draw->QueryInterface(IID_IDirect3D3, reinterpret_cast<void **>(&d3d)));
    OK(old.back->QueryInterface(IID_IDirectDrawSurface4, reinterpret_cast<void **>(&target)));
    OK(d3d->CreateDevice(IID_IDirect3DHALDevice, target, &device, nullptr));
    if (!device) return;
    OK(d3d->CreateViewport(&view, nullptr));
    OK(device->AddViewport(view));
    D3DVIEWPORT2 all = {sizeof all, 0, 0, WIDTH, HEIGHT, -1, 1, 2, 2, 0, 1};
    OK(view->SetViewport2(&all));
    OK(device->SetCurrentViewport(view));
    compressed_alpha(old, device, [&](IDirectDrawSurface *surface, const Quad &quad) {
        IDirect3DTexture2 *texture = nullptr;
        if (surface) OK(surface->QueryInterface(IID_IDirect3DTexture2, reinterpret_cast<void **>(&texture)));
        OK(device->SetTexture(0, texture));
        Screen corners[4];
        memcpy(corners, quad.corners, sizeof corners);
        OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_TLVERTEX, corners, 4, 0));
        if (texture) texture->Release();
    });
    OK(device->SetTexture(0, nullptr));
    OK(device->DeleteViewport(view));
    view->Release();
    CHECK(device->Release() == 0);
    target->Release(), d3d->Release();
}

/* Writes the instructions of an execute buffer one after the other. */
struct Writer {
    BYTE *at;
    template <class T> void put(const T &value) { memcpy(at, &value, sizeof value), at += sizeof value; }
    void instruction(BYTE code, size_t size, WORD count) { put(D3DINSTRUCTION{code, BYTE(size), count}); }
    void state(BYTE code, DWORD which, DWORD value) { instruction(code, sizeof(D3DSTATE), 1), put(which), put(value); }
};

static void version_3()
{
    Old old;
    IDirect3D *d3d = nullptr;
    IDirect3DDevice *device = nullptr;
    IDirect3DViewport *view = nullptr;
    OK(old.draw->QueryInterface(IID_IDirect3D, reinterpret_cast<void **>(&d3d)));
    if (!d3d) return;
    D3DFINDDEVICESEARCH search = {};
    search.dwSize = sizeof search, search.dwFlags = D3DFDS_COLORMODEL, search.dcmColorModel = D3DCOLOR_RGB;
    D3DFINDDEVICERESULT found = {};
    found.dwSize = sizeof found;
    OK(d3d->FindDevice(&search, &found));
    OK(old.back->QueryInterface(IID_IDirect3DHALDevice, reinterpret_cast<void **>(&device)));
    if (!device) return;
    OK(d3d->CreateViewport(&view, nullptr));
    OK(device->AddViewport(view));
    D3DVIEWPORT all = {sizeof all, 0, 0, WIDTH, HEIGHT, WIDTH / 2, HEIGHT / 2, 1, 1, 0, 1};
    OK(view->SetViewport(&all));
    D3DRECT screen = {{0}, {0}, {WIDTH}, {HEIGHT}};
    OK(view->Clear(1, &screen, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER));

    IDirectDrawSurface *from = old.texture(halves, rgb565(), DDSCAPS_SYSTEMMEMORY), *surface = old.texture([](int, int) { return DWORD(RED); }, rgb565());
    IDirect3DTexture *source = nullptr, *texture = nullptr;
    OK(from->QueryInterface(IID_IDirect3DTexture, reinterpret_cast<void **>(&source)));
    OK(surface->QueryInterface(IID_IDirect3DTexture, reinterpret_cast<void **>(&texture)));
    OK(texture->Load(source));
    D3DTEXTUREHANDLE number = 0;
    OK(texture->GetHandle(device, &number));

    D3DMATRIXHANDLE matrix = 0;
    D3DMATRIX same = identity();
    OK(device->CreateMatrix(&matrix));
    OK(device->SetMatrix(matrix, &same));

    IDirect3DExecuteBuffer *buffer = nullptr;
    D3DEXECUTEBUFFERDESC desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = D3DDEB_BUFSIZE, desc.dwBufferSize = 4096;
    OK(device->CreateExecuteBuffer(&desc, &buffer, nullptr));
    OK(buffer->Lock(&desc));
    CHECK(desc.lpData && desc.dwBufferSize == 4096);
    memcpy(desc.lpData, Quad(0, 0, 100, 100, RED).corners, 4 * sizeof(Screen));
    memcpy(static_cast<Screen *>(desc.lpData) + 4, Quad(200, 0, 300, 100, WHITE).corners, 4 * sizeof(Screen));
    const DWORD start = 8 * sizeof(Screen);
    Writer out = {static_cast<BYTE *>(desc.lpData) + start};
    out.state(D3DOP_STATERENDER, D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
    out.state(D3DOP_STATERENDER, D3DRENDERSTATE_ZENABLE, FALSE);
    out.state(D3DOP_STATERENDER, D3DRENDERSTATE_TEXTUREHANDLE, 0);
    out.state(D3DOP_STATETRANSFORM, D3DTRANSFORMSTATE_WORLD, matrix);
    out.state(D3DOP_STATETRANSFORM, D3DTRANSFORMSTATE_VIEW, matrix);
    out.state(D3DOP_STATETRANSFORM, D3DTRANSFORMSTATE_PROJECTION, matrix);
    out.instruction(D3DOP_PROCESSVERTICES, sizeof(D3DPROCESSVERTICES), 1);
    out.put(D3DPROCESSVERTICES{D3DPROCESSVERTICES_COPY, 0, 0, 8, 0});
    out.instruction(D3DOP_TRIANGLE, sizeof(D3DTRIANGLE), 2);
    out.put(D3DTRIANGLE{{0}, {1}, {2}, D3DTRIFLAG_EDGEENABLETRIANGLE}), out.put(D3DTRIANGLE{{2}, {1}, {3}, D3DTRIFLAG_EDGEENABLETRIANGLE});
    out.state(D3DOP_STATERENDER, D3DRENDERSTATE_TEXTUREHANDLE, number);
    out.instruction(D3DOP_TRIANGLE, sizeof(D3DTRIANGLE), 2);
    out.put(D3DTRIANGLE{{4}, {5}, {6}, D3DTRIFLAG_EDGEENABLETRIANGLE}), out.put(D3DTRIANGLE{{6}, {5}, {7}, D3DTRIFLAG_EDGEENABLETRIANGLE});
    out.instruction(D3DOP_EXIT, 0, 0);
    DWORD length = DWORD(out.at - static_cast<BYTE *>(desc.lpData)) - start;
    OK(buffer->Unlock());
    D3DEXECUTEDATA data = {};
    data.dwSize = sizeof data;
    data.dwVertexCount = 8, data.dwInstructionOffset = start, data.dwInstructionLength = length;
    OK(buffer->SetExecuteData(&data));
    OK(device->BeginScene());
    OK(device->Execute(buffer, view, D3DEXECUTE_UNCLIPPED));
    OK(device->EndScene());
    Shot shot = old.flipped();
    PIXEL(shot, 50, 50, RED, 0);
    PIXEL(shot, 225, 50, GREEN, 0);
    PIXEL(shot, 275, 50, BLUE, 0);
    PIXEL(shot, 400, 300, BLACK, 0);

    /* The same buffer again with vertices to transform and light. */
    IDirect3DMaterial *material = nullptr;
    IDirect3DLight *light = nullptr;
    OK(d3d->CreateMaterial(&material, nullptr));
    D3DMATERIAL yellow = plain_material(1, 1, 0);
    OK(material->SetMaterial(&yellow));
    D3DMATERIALHANDLE handle = 0;
    OK(material->GetHandle(device, &handle));
    OK(d3d->CreateLight(&light, nullptr));
    D3DLIGHT lamp = {};
    lamp.dwSize = sizeof lamp, lamp.dltType = D3DLIGHT_DIRECTIONAL;
    lamp.dcvColor.r = lamp.dcvColor.g = lamp.dcvColor.b = 1, lamp.dvDirection.z = 1;
    OK(light->SetLight(&lamp));
    OK(view->AddLight(light));
    OK(buffer->Lock(&desc));
    auto corners = square(0.2f, 0.5f);
    memcpy(desc.lpData, corners.data(), 4 * sizeof(D3DVERTEX));
    out.at = static_cast<BYTE *>(desc.lpData) + start;
    out.state(D3DOP_STATERENDER, D3DRENDERSTATE_TEXTUREHANDLE, 0);
    out.state(D3DOP_STATELIGHT, D3DLIGHTSTATE_MATERIAL, handle);
    out.instruction(D3DOP_PROCESSVERTICES, sizeof(D3DPROCESSVERTICES), 1);
    out.put(D3DPROCESSVERTICES{D3DPROCESSVERTICES_TRANSFORMLIGHT, 0, 0, 4, 0});
    out.instruction(D3DOP_TRIANGLE, sizeof(D3DTRIANGLE), 2);
    out.put(D3DTRIANGLE{{0}, {1}, {2}, D3DTRIFLAG_EDGEENABLETRIANGLE}), out.put(D3DTRIANGLE{{2}, {1}, {3}, D3DTRIFLAG_EDGEENABLETRIANGLE});
    out.instruction(D3DOP_EXIT, 0, 0);
    data.dwVertexCount = 4, data.dwInstructionLength = DWORD(out.at - static_cast<BYTE *>(desc.lpData)) - start;
    OK(buffer->Unlock());
    OK(buffer->SetExecuteData(&data));
    OK(device->BeginScene());
    OK(device->Execute(buffer, view, D3DEXECUTE_CLIPPED));
    OK(device->EndScene());
    shot = old.read();
    PIXEL(shot, 320, 240, YELLOW, 0);
    PIXEL(shot, 320 + 60, 240, YELLOW, 0);
    PIXEL(shot, 320 + 70, 240, BLACK, 0);

    OK(view->DeleteLight(light));
    light->Release(), material->Release();
    CHECK(buffer->Release() == 0);
    OK(device->DeleteMatrix(matrix));
    texture->Release(), source->Release(), surface->Release(), from->Release();
    OK(device->DeleteViewport(view));
    view->Release();
    device->Release();
    d3d->Release();
}

/* A clipper of its own, and a plain 2D program that asks for no 3D: all as without Direct3D. */
static void only_2d()
{
    Old old;
    DDBLTFX fx = {};
    fx.dwSize = sizeof fx, fx.dwFillColor = 0x07e0;
    OK(old.back->Blt(nullptr, nullptr, nullptr, DDBLT_COLORFILL | DDBLT_WAIT, &fx));
    OK(old.front->Flip(nullptr, DDFLIP_WAIT));
    PIXEL(shown([] {}), 320, 240, GREEN, 0);
}

const Case older_cases[] = {{"version_6", version_6}, {"version_5", version_5}, {"version_3", version_3}, {"compressed_5", compressed_5}, {"compressed_6", compressed_6}, {"only_2d", only_2d}, {nullptr, nullptr}};
