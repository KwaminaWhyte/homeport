/* A spinning cube with a texture, a light and fog, written the way a game of the time would be.
 * Escape ends it, F goes to full screen at 640 by 480 and back. */
#include <windows.h>
#include <d3dx9.h>

#include <math.h>
#include <string.h>

struct Vertex {
    float x, y, z, nx, ny, nz, u, v;
    enum { FVF = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1 };
};

enum : DWORD { SKY = 0xff405878 };

static HWND window;
static IDirect3D9 *d3d;
static IDirect3DDevice9 *device;
static IDirect3DVertexBuffer9 *vertices;
static IDirect3DIndexBuffer9 *indices;
static IDirect3DTexture9 *texture;
static D3DPRESENT_PARAMETERS params;
static bool done, toggle;

static DWORD bits(float value)
{
    DWORD out;
    memcpy(&out, &value, sizeof out);
    return out;
}

static D3DMATRIX times(const D3DMATRIX &a, const D3DMATRIX &b)
{
    D3DMATRIX m = {};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) m.m[i][j] += a.m[i][k] * b.m[k][j];
    return m;
}

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_KEYDOWN && wparam == VK_ESCAPE) DestroyWindow(hwnd);
    else if (message == WM_KEYDOWN && wparam == 'F') toggle = true;
    else if (message == WM_CLOSE || message == WM_DESTROY) done = true;
    else return DefWindowProcA(hwnd, message, wparam, lparam);
    return 0;
}

/* States are lost at every Reset, so they are set after each. */
static void set_states()
{
    D3DMATRIX view = {}, projection = {};
    view._11 = view._22 = view._33 = view._44 = 1, view._43 = 5;
    projection._11 = 1.5f * float(params.BackBufferHeight) / float(params.BackBufferWidth), projection._22 = 1.5f;
    projection._33 = 100 / 99.f, projection._34 = 1, projection._43 = -100 / 99.f;
    device->SetTransform(D3DTS_VIEW, &view);
    device->SetTransform(D3DTS_PROJECTION, &projection);

    D3DLIGHT9 light = {};
    light.Type = D3DLIGHT_DIRECTIONAL;
    light.Diffuse = {1, 0.95f, 0.85f, 1};
    light.Direction = {0.5f, -0.7f, 1};
    D3DMATERIAL9 material = {};
    material.Diffuse = material.Ambient = {1, 1, 1, 1};
    device->SetLight(0, &light);
    device->LightEnable(0, TRUE);
    device->SetMaterial(&material);
    device->SetRenderState(D3DRS_LIGHTING, TRUE);
    device->SetRenderState(D3DRS_AMBIENT, 0xff303038);
    device->SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);

    device->SetRenderState(D3DRS_FOGENABLE, TRUE);
    device->SetRenderState(D3DRS_FOGCOLOR, SKY);
    device->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
    device->SetRenderState(D3DRS_FOGSTART, bits(3.5f));
    device->SetRenderState(D3DRS_FOGEND, bits(8));

    device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
}

static bool make_things()
{
    static const float faces[6][3][3] = { /* normal, right, down */
        {{0, 0, -1}, {1, 0, 0}, {0, -1, 0}}, {{0, 0, 1}, {-1, 0, 0}, {0, -1, 0}}, {{1, 0, 0}, {0, 0, 1}, {0, -1, 0}},
        {{-1, 0, 0}, {0, 0, -1}, {0, -1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
    Vertex *v;
    WORD *i;
    D3DLOCKED_RECT locked;
    if (FAILED(device->CreateVertexBuffer(24 * sizeof(Vertex), D3DUSAGE_WRITEONLY, Vertex::FVF, D3DPOOL_MANAGED, &vertices, nullptr))
        || FAILED(device->CreateIndexBuffer(36 * sizeof(WORD), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &indices, nullptr))
        || FAILED(device->CreateTexture(64, 64, 0, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr))
        || FAILED(vertices->Lock(0, 0, reinterpret_cast<void **>(&v), 0)) || FAILED(indices->Lock(0, 0, reinterpret_cast<void **>(&i), 0)))
        return false;
    for (WORD face = 0; face < 6; ++face) {
        const float (&f)[3][3] = faces[face];
        for (int corner = 0; corner < 4; ++corner) {
            float across = corner & 1 ? 1.f : -1.f, down = corner & 2 ? 1.f : -1.f, p[3];
            for (int k = 0; k < 3; ++k) p[k] = f[0][k] + across * f[1][k] + down * f[2][k];
            *v++ = {p[0], p[1], p[2], f[0][0], f[0][1], f[0][2], (across + 1) / 2, (down + 1) / 2};
        }
        static const WORD order[] = {0, 1, 2, 2, 1, 3};
        for (WORD corner : order) *i++ = WORD(face * 4 + corner);
    }
    vertices->Unlock();
    indices->Unlock();
    /* Bricks, with an arrow pointing up so that a mirrored or turned picture shows. */
    if (FAILED(texture->LockRect(0, &locked, nullptr, 0))) return false;
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            bool mortar = y % 16 < 2 || (x + (y / 16 % 2) * 16) % 32 < 2;
            bool arrow = (y >= 12 && y < 30 && abs(x - 32) <= y - 12) || (y >= 30 && y < 52 && abs(x - 32) < 6);
            reinterpret_cast<DWORD *>(static_cast<BYTE *>(locked.pBits) + y * locked.Pitch)[x] = arrow ? 0xfff0d040 : mortar ? 0xffc8c0b0 : 0xffa04830;
        }
    }
    texture->UnlockRect(0);
    return SUCCEEDED(D3DXFilterTexture(texture, nullptr, 0, D3DX_DEFAULT));
}

static void draw(float seconds)
{
    float a = seconds * 1.1f, b = 0.5f + 0.3f * sinf(seconds * 0.7f);
    D3DMATRIX turn = {}, tilt = {};
    turn._11 = turn._33 = cosf(a), turn._13 = -sinf(a), turn._31 = sinf(a), turn._22 = turn._44 = 1;
    tilt._22 = tilt._33 = cosf(b), tilt._23 = -sinf(b), tilt._32 = sinf(b), tilt._11 = tilt._44 = 1;
    D3DMATRIX world = times(turn, tilt);
    device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, SKY, 1, 0);
    if (FAILED(device->BeginScene())) return;
    device->SetTransform(D3DTS_WORLD, &world);
    device->SetTexture(0, texture);
    device->SetFVF(Vertex::FVF);
    device->SetStreamSource(0, vertices, 0, sizeof(Vertex));
    device->SetIndices(indices);
    device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, 24, 0, 12);
    device->EndScene();
}

extern "C" int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    WNDCLASSA c = {};
    c.lpfnWndProc = procedure, c.hInstance = instance, c.lpszClassName = "cube";
    RegisterClassA(&c);
    window = CreateWindowExA(0, "cube", "Direct3D 9 cube", WS_OVERLAPPEDWINDOW, 60, 60, 480, 360, nullptr, nullptr, instance, nullptr);
    d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!window || !d3d) return 1;
    ShowWindow(window, show);

    RECT client;
    GetClientRect(window, &client);
    params.BackBufferWidth = UINT(client.right), params.BackBufferHeight = UINT(client.bottom), params.BackBufferFormat = D3DFMT_X8R8G8B8;
    params.SwapEffect = D3DSWAPEFFECT_DISCARD, params.hDeviceWindow = window, params.Windowed = TRUE;
    params.EnableAutoDepthStencil = TRUE, params.AutoDepthStencilFormat = D3DFMT_D24X8;
    params.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    const D3DPRESENT_PARAMETERS windowed = params;
    if (FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, window, D3DCREATE_HARDWARE_VERTEXPROCESSING, &params, &device)) || !make_things()) return 1;
    set_states();

    DWORD start = GetTickCount();
    int result = 0;
    while (!done) {
        MSG message;
        while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (done) break;
        if (toggle) {
            bool full = params.Windowed;
            toggle = false;
            params = windowed;
            if (full) params.Windowed = FALSE, params.BackBufferWidth = 640, params.BackBufferHeight = 480;
            if (FAILED(device->Reset(&params))) {
                result = 1;
                break;
            }
            set_states();
        }
        draw(float(GetTickCount() - start) / 1000);
        device->Present(nullptr, nullptr, nullptr, nullptr);
    }
    texture->Release(), indices->Release(), vertices->Release();
    if (device->Release() || d3d->Release()) result = 1;
    return result;
}
