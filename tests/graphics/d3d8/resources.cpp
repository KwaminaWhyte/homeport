/* Surfaces, textures and buffers, and what a device does with its state and its window. */
#include "check.h"

#include <string.h>

static void state_blocks()
{
    Rig rig;
    DWORD recorded = 0, all = 0, value = 0;
    OK(rig.device->SetRenderState(D3DRS_TEXTUREFACTOR, RED));
    OK(rig.device->CreateStateBlock(D3DSBT_ALL, &all));
    OK(rig.device->BeginStateBlock());
    OK(rig.device->SetRenderState(D3DRS_TEXTUREFACTOR, GREEN));
    OK(rig.device->EndStateBlock(&recorded));
    CHECK(all && recorded && all != recorded);
    OK(rig.device->GetRenderState(D3DRS_TEXTUREFACTOR, &value));
    CHECK(value == RED);
    OK(rig.device->ApplyStateBlock(recorded));
    OK(rig.device->GetRenderState(D3DRS_TEXTUREFACTOR, &value));
    CHECK(value == GREEN);
    OK(rig.device->ApplyStateBlock(all));
    OK(rig.device->GetRenderState(D3DRS_TEXTUREFACTOR, &value));
    CHECK(value == RED);
    OK(rig.device->SetRenderState(D3DRS_TEXTUREFACTOR, BLUE));
    OK(rig.device->CaptureStateBlock(recorded));
    OK(rig.device->SetRenderState(D3DRS_TEXTUREFACTOR, RED));
    OK(rig.device->ApplyStateBlock(recorded));
    OK(rig.device->GetRenderState(D3DRS_TEXTUREFACTOR, &value));
    CHECK(value == BLUE);
    OK(rig.device->DeleteStateBlock(all));
    OK(rig.device->DeleteStateBlock(recorded));
}

static void copy_rects()
{
    Rig rig;
    IDirect3DSurface8 *image = nullptr, *back = nullptr;
    D3DLOCKED_RECT locked = {};
    D3DSURFACE_DESC desc = {};
    const RECT parts[] = {{0, 0, 4, 4}, {4, 4, 8, 8}}, small = {4, 4, 8, 8};
    const POINT places[] = {{10, 10}, {40, 40}};
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLACK, 1, 0));
    OK(rig.device->CreateImageSurface(8, 8, D3DFMT_X8R8G8B8, &image));
    OK(image->GetDesc(&desc));
    CHECK(desc.Width == 8 && desc.Pool == D3DPOOL_SYSTEMMEM && desc.Size == 8 * 8 * 4 && desc.Type == D3DRTYPE_SURFACE);
    OK(image->LockRect(&locked, nullptr, 0));
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) reinterpret_cast<DWORD *>(static_cast<BYTE *>(locked.pBits) + y * locked.Pitch)[x] = RED;
    OK(image->UnlockRect());
    OK(image->LockRect(&locked, &small, 0));
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) reinterpret_cast<DWORD *>(static_cast<BYTE *>(locked.pBits) + y * locked.Pitch)[x] = GREEN;
    OK(image->UnlockRect());
    OK(rig.device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &back));
    OK(rig.device->CopyRects(image, parts, 2, back, places));
    Shot shot = rig.read();
    PIXEL(shot, 11, 11, RED, 0);
    PIXEL(shot, 42, 42, GREEN, 0);
    PIXEL(shot, 14, 14, BLACK, 0);
    PIXEL(shot, 39, 39, BLACK, 0);
    back->Release();
    CHECK(image->Release() == 0);
}

static void render_target()
{
    Rig rig;
    IDirect3DTexture8 *texture = nullptr;
    IDirect3DSurface8 *surface = nullptr, *back = nullptr, *depth = nullptr, *now = nullptr;
    IDirect3DBaseTexture8 *container = nullptr;
    OK(rig.device->CreateTexture(16, 16, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &texture));
    OK(texture->GetSurfaceLevel(0, &surface));
    OK(surface->GetContainer(IID_IDirect3DBaseTexture8, reinterpret_cast<void **>(&container)));
    CHECK(container == texture);
    if (container) container->Release();
    OK(rig.device->GetRenderTarget(&back));
    OK(rig.device->GetDepthStencilSurface(&depth));
    CHECK(depth != nullptr);
    OK(rig.device->SetRenderTarget(surface, nullptr));
    CHECK(rig.device->GetDepthStencilSurface(&now) == D3DERR_NOTFOUND && !now);
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, BLUE, 1, 0));
    rig.quad(0, 0, 8, 16, YELLOW);
    PIXEL(rig.read(surface), 4, 8, YELLOW, 0);
    OK(rig.device->SetRenderTarget(back, depth));
    OK(rig.device->SetTexture(0, texture));
    rig.quad(0, 0, 64, 64, WHITE);
    Shot shot = rig.read();
    PIXEL(shot, 16, 32, YELLOW, 0);
    PIXEL(shot, 48, 32, BLUE, 0);
    OK(rig.device->SetTexture(0, nullptr));
    depth->Release(), back->Release(), surface->Release();
    CHECK(texture->Release() == 0);
}

static void mipmaps()
{
    static const DWORD colours[] = {RED, GREEN, BLUE};
    Rig rig;
    IDirect3DTexture8 *system = nullptr, *video = nullptr;
    D3DSURFACE_DESC desc = {};
    OK(rig.device->CreateTexture(4, 4, 0, 0, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &system));
    OK(rig.device->CreateTexture(4, 4, 0, 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &video));
    CHECK(system->GetLevelCount() == 3);
    for (UINT level = 0; level < 3; ++level) {
        D3DLOCKED_RECT locked = {};
        OK(system->GetLevelDesc(level, &desc));
        CHECK(desc.Width == 4u >> level);
        OK(system->LockRect(level, &locked, nullptr, 0));
        for (UINT y = 0; y < desc.Height; ++y)
            for (UINT x = 0; x < desc.Width; ++x) reinterpret_cast<DWORD *>(static_cast<BYTE *>(locked.pBits) + int(y) * locked.Pitch)[x] = colours[level];
        OK(system->UnlockRect(level));
    }
    OK(rig.device->UpdateTexture(system, video));
    OK(rig.device->SetTexture(0, video));
    OK(rig.device->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_POINT));
    OK(rig.device->SetTextureStageState(0, D3DTSS_MAXMIPLEVEL, 1));
    rig.quad(0, 0, 64, 64, WHITE);
    PIXEL(rig.read(), 32, 32, GREEN, 0);
    OK(rig.device->SetTexture(0, nullptr));
    system->Release(), video->Release();
}

static void cube()
{
    static const struct { float x, y, z, w, u, v, r; } corners[] = {{-0.5f, -0.5f, 0, 1, 0, -1, 0}, {63.5f, -0.5f, 0, 1, 0, -1, 0},
                                                                   {-0.5f, 63.5f, 0, 1, 0, -1, 0}, {63.5f, 63.5f, 0, 1, 0, -1, 0}};
    Rig rig;
    IDirect3DCubeTexture8 *cube = nullptr;
    OK(rig.device->CreateCubeTexture(4, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &cube));
    for (int face = 0; face < 6; ++face) {
        D3DLOCKED_RECT locked = {};
        OK(cube->LockRect(D3DCUBEMAP_FACES(face), 0, &locked, nullptr, 0));
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) reinterpret_cast<DWORD *>(static_cast<BYTE *>(locked.pBits) + y * locked.Pitch)[x] = face == D3DCUBEMAP_FACE_NEGATIVE_Y ? GREEN : RED;
        OK(cube->UnlockRect(D3DCUBEMAP_FACES(face), 0));
    }
    OK(rig.device->SetTexture(0, cube));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    OK(rig.device->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0)));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof corners[0]));
    PIXEL(rig.read(), 32, 32, GREEN, 0);
    OK(rig.device->SetTexture(0, nullptr));
    CHECK(cube->Release() == 0);
}

static void volume()
{
    static const struct { float x, y, z, w, u, v, r; } corners[] = {{-0.5f, -0.5f, 0, 1, 0, 0, 0.75f}, {63.5f, -0.5f, 0, 1, 1, 0, 0.75f},
                                                                   {-0.5f, 63.5f, 0, 1, 0, 1, 0.75f}, {63.5f, 63.5f, 0, 1, 1, 1, 0.75f}};
    Rig rig;
    IDirect3DVolumeTexture8 *texture = nullptr;
    D3DLOCKED_BOX locked = {};
    OK(rig.device->CreateVolumeTexture(4, 4, 2, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &texture));
    OK(texture->LockBox(0, &locked, nullptr, 0));
    for (int z = 0; z < 2; ++z)
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                reinterpret_cast<DWORD *>(static_cast<BYTE *>(locked.pBits) + z * locked.SlicePitch + y * locked.RowPitch)[x] = z ? BLUE : RED;
    OK(texture->UnlockBox(0));
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1));
    OK(rig.device->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0)));
    OK(rig.device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof corners[0]));
    PIXEL(rig.read(), 32, 32, BLUE, 0);
    OK(rig.device->SetTexture(0, nullptr));
    CHECK(texture->Release() == 0);
}

static void buffers()
{
    static const struct { float x, y, z; DWORD colour; } corners[] = {{0, 0, 0, RED}, {-1, 1, 0, GREEN}, {1, 1, 0, GREEN}, {-1, -1, 0, GREEN}, {1, -1, 0, GREEN}};
    static const WORD order[] = {0, 1, 2, 2, 1, 3};
    Rig rig;
    IDirect3DVertexBuffer8 *vertices = nullptr, *found = nullptr;
    IDirect3DIndexBuffer8 *indices = nullptr;
    BYTE *memory = nullptr;
    UINT stride = 0;
    D3DVERTEXBUFFER_DESC desc = {};
    OK(rig.device->CreateVertexBuffer(sizeof corners, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, D3DFVF_XYZ | D3DFVF_DIFFUSE, D3DPOOL_DEFAULT, &vertices));
    OK(rig.device->CreateIndexBuffer(sizeof order, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &indices));
    OK(vertices->GetDesc(&desc));
    CHECK(desc.Size == sizeof corners && desc.FVF == (D3DFVF_XYZ | D3DFVF_DIFFUSE));
    OK(vertices->Lock(0, 0, &memory, D3DLOCK_DISCARD));
    memcpy(memory, corners, sizeof corners);
    OK(vertices->Unlock());
    OK(indices->Lock(0, 0, &memory, 0));
    memcpy(memory, order, sizeof order);
    OK(indices->Unlock());
    OK(rig.device->SetStreamSource(0, vertices, sizeof corners[0]));
    OK(rig.device->GetStreamSource(0, &found, &stride));
    CHECK(found == vertices && stride == sizeof corners[0]);
    if (found) found->Release();
    OK(rig.device->SetIndices(indices, 1)); /* the first vertex is given with the indices */
    OK(rig.device->SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE));
    OK(rig.device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 4, 0, 2));
    Shot shot = rig.read();
    PIXEL(shot, 2, 2, GREEN, 0);
    PIXEL(shot, 61, 61, GREEN, 0);
    OK(rig.device->SetStreamSource(0, nullptr, 0));
    OK(rig.device->SetIndices(nullptr, 0));
    vertices->Release(), indices->Release();
}

static void reset()
{
    Rig rig;
    D3DDISPLAYMODE mode = {};
    rig.params.BackBufferWidth = 32, rig.params.BackBufferHeight = 16;
    OK(rig.device->TestCooperativeLevel());
    OK(rig.device->Reset(&rig.params));
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, RED, 1, 0));
    Shot shot = rig.read();
    CHECK(shot.width == 32 && shot.height == 16);
    PIXEL(shot, 31, 15, RED, 0);
    OK(rig.device->Present(nullptr, nullptr, nullptr, nullptr));
    OK(rig.device->GetDisplayMode(&mode));
    CHECK(mode.Width >= 640);
}

static void modes()
{
    Rig rig;
    D3DADAPTER_IDENTIFIER8 name = {};
    D3DCAPS8 caps = {};
    D3DDISPLAYMODE mode = {};
    D3DDEVICE_CREATION_PARAMETERS made = {};
    CHECK(rig.d3d->GetAdapterCount() == 1);
    OK(rig.d3d->GetAdapterIdentifier(0, D3DENUM_NO_WHQL_LEVEL, &name));
    CHECK(name.Description[0]);
    bool small = false;
    for (UINT i = 0; i < rig.d3d->GetAdapterModeCount(0); ++i) {
        OK(rig.d3d->EnumAdapterModes(0, i, &mode));
        small |= mode.Width == 640 && mode.Height == 480;
    }
    CHECK(small);
    OK(rig.d3d->GetDeviceCaps(0, D3DDEVTYPE_HAL, &caps));
    CHECK(caps.PixelShaderVersion == D3DPS_VERSION(1, 4) && caps.VertexShaderVersion == D3DVS_VERSION(1, 1) && caps.MaxStreams >= 1 && caps.MaxTextureWidth >= 2048);
    OK(rig.d3d->CheckDeviceFormat(0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, 0, D3DRTYPE_TEXTURE, D3DFMT_DXT1));
    OK(rig.d3d->CheckDepthStencilMatch(0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, D3DFMT_X8R8G8B8, D3DFMT_D24S8));
    CHECK(FAILED(rig.d3d->CheckDeviceFormat(0, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, 0, D3DRTYPE_TEXTURE, D3DFORMAT(114)))); /* R32F came with version 9 */
    OK(rig.device->GetCreationParameters(&made));
    CHECK(made.hFocusWindow == rig.window && made.BehaviorFlags & D3DCREATE_HARDWARE_VERTEXPROCESSING);
}

static void swap_chain()
{
    Rig rig;
    IDirect3DSwapChain8 *chain = nullptr;
    IDirect3DSurface8 *back = nullptr, *main = nullptr, *depth = nullptr;
    D3DPRESENT_PARAMETERS params = rig.params;
    params.BackBufferWidth = 24, params.BackBufferHeight = 24, params.EnableAutoDepthStencil = FALSE;
    OK(rig.device->CreateAdditionalSwapChain(&params, &chain));
    OK(chain->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &back));
    OK(rig.device->GetRenderTarget(&main));
    OK(rig.device->GetDepthStencilSurface(&depth));
    OK(rig.device->SetRenderTarget(back, nullptr));
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, GREEN, 1, 0));
    Shot shot = rig.read(back);
    CHECK(shot.width == 24);
    PIXEL(shot, 20, 20, GREEN, 0);
    OK(rig.device->SetRenderTarget(main, depth));
    OK(chain->Present(nullptr, nullptr, nullptr, nullptr));
    main->Release(), depth->Release(), back->Release(), chain->Release();
}

const Case resource_cases[] = {{"state_blocks", state_blocks}, {"copy_rects", copy_rects}, {"render_target", render_target}, {"mipmaps", mipmaps}, {"cube", cube},
                               {"volume", volume}, {"buffers", buffers}, {"reset", reset}, {"modes", modes}, {"swap_chain", swap_chain}, {nullptr, nullptr}};
