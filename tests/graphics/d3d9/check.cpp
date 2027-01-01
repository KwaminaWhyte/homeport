#include "check.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

extern "C" const char kit_program_name[] = "kit-d3d9-test";
int failures;
const char *case_name;

UINT Shot::count(DWORD colour) const
{
    UINT n = 0;
    for (DWORD p : pixels) n += (p & 0xffffff) == (colour & 0xffffff);
    return n;
}

void Shot::save(const char *suffix) const
{
    char path[1024];
    const char *folder = getenv("PICTURES");
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%s%s.png", folder, case_name, suffix);
    SDL_Surface *surface = SDL_CreateSurfaceFrom(int(width), int(height), SDL_PIXELFORMAT_XRGB8888, const_cast<DWORD *>(pixels.data()), int(width) * 4);
    CHECK(surface && SDL_SavePNG(surface, path));
    SDL_DestroySurface(surface);
}

bool close_to(DWORD found, DWORD wanted, int steps, const char *what, int line)
{
    bool good = true;
    for (int shift = 0; shift < 24; shift += 8) good &= abs(int(found >> shift & 255) - int(wanted >> shift & 255)) <= steps;
    if (!good) fprintf(stderr, "%s line %d: at %s found %06x, wanted %06x within %d\n", case_name, line, what, unsigned(found & 0xffffff), unsigned(wanted & 0xffffff), steps);
    return good;
}

Rig::Rig(UINT width, UINT height)
{
    WNDCLASSA c = {};
    c.lpfnWndProc = DefWindowProcA;
    c.lpszClassName = "test";
    RegisterClassA(&c);
    window = CreateWindowExA(0, "test", "test", WS_POPUP, 0, 0, int(width), int(height), nullptr, nullptr, nullptr, nullptr);
    d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!window || !d3d) {
        fprintf(stderr, "no window or no Direct3D (%p, %p)\n", (void *)window, (void *)d3d);
        exit(1);
    }
    params.BackBufferWidth = width, params.BackBufferHeight = height;
    params.BackBufferFormat = D3DFMT_X8R8G8B8, params.BackBufferCount = 1;
    params.SwapEffect = D3DSWAPEFFECT_DISCARD, params.hDeviceWindow = window, params.Windowed = TRUE;
    params.EnableAutoDepthStencil = TRUE, params.AutoDepthStencilFormat = D3DFMT_D24S8;
    params.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    HRESULT hr = d3d->CreateDevice(0, D3DDEVTYPE_HAL, window, D3DCREATE_HARDWARE_VERTEXPROCESSING, &params, &device);
    if (FAILED(hr)) {
        fprintf(stderr, "CreateDevice = %08x\n", unsigned(hr));
        exit(1);
    }
    plain();
}

Rig::~Rig()
{
    CHECK(device->Release() == 0);
    CHECK(d3d->Release() == 0);
    DestroyWindow(window);
}

Shot Rig::read(IDirect3DSurface9 *target)
{
    Shot shot;
    IDirect3DSurface9 *back = target, *copy = nullptr;
    D3DSURFACE_DESC desc;
    D3DLOCKED_RECT locked;
    if (!target) OK(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back));
    OK(back->GetDesc(&desc));
    OK(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy, nullptr));
    OK(device->GetRenderTargetData(back, copy));
    if (copy && SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY))) {
        shot.width = desc.Width, shot.height = desc.Height;
        shot.pixels.resize(size_t(desc.Width) * desc.Height);
        for (UINT y = 0; y < desc.Height; ++y)
            memcpy(&shot.pixels[y * desc.Width], static_cast<BYTE *>(locked.pBits) + int(y) * locked.Pitch, desc.Width * 4);
        copy->UnlockRect();
    } else {
        CHECK(!"read back");
    }
    if (copy) copy->Release();
    if (!target && back) back->Release();
    return shot;
}

IDirect3DTexture9 *Rig::texture(UINT width, UINT height, D3DFORMAT format, const void *bits, UINT row_bytes)
{
    IDirect3DTexture9 *result = nullptr;
    D3DLOCKED_RECT locked;
    OK(device->CreateTexture(width, height, 1, 0, format, D3DPOOL_MANAGED, &result, nullptr));
    OK(result->LockRect(0, &locked, nullptr, 0));
    UINT rows = format == D3DFMT_DXT1 || format == D3DFMT_DXT3 || format == D3DFMT_DXT5 ? (height + 3) / 4 : height;
    for (UINT y = 0; y < rows; ++y)
        memcpy(static_cast<BYTE *>(locked.pBits) + int(y) * locked.Pitch, static_cast<const BYTE *>(bits) + y * row_bytes, row_bytes);
    OK(result->UnlockRect(0));
    return result;
}

void Rig::quad(float left, float top, float right, float bottom, DWORD colour, float z, float u0, float v0, float u1, float v1)
{
    /* Direct3D 9 puts pixel centres on whole numbers. */
    const Screen corners[] = {{left - 0.5f, top - 0.5f, z, 1, colour, u0, v0}, {right - 0.5f, top - 0.5f, z, 1, colour, u1, v0},
                              {left - 0.5f, bottom - 0.5f, z, 1, colour, u0, v1}, {right - 0.5f, bottom - 0.5f, z, 1, colour, u1, v1}};
    OK(device->SetFVF(Screen::FVF));
    OK(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof corners[0]));
}

void Rig::plain()
{
    OK(device->SetRenderState(D3DRS_LIGHTING, FALSE));
    OK(device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE));
    OK(device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE));
    OK(device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE));
}

D3DMATRIX identity()
{
    D3DMATRIX m = {};
    m._11 = m._22 = m._33 = m._44 = 1;
    return m;
}

D3DMATRIX times(const D3DMATRIX &a, const D3DMATRIX &b)
{
    D3DMATRIX m = {};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) m.m[i][j] += a.m[i][k] * b.m[k][j];
    return m;
}

D3DMATRIX perspective(float width, float height, float nearest, float furthest)
{
    D3DMATRIX m = {};
    m._11 = 2 * nearest / width, m._22 = 2 * nearest / height;
    m._33 = furthest / (furthest - nearest), m._34 = 1, m._43 = -nearest * m._33;
    return m;
}

int main(int count, char **arguments)
{
    int ran = 0;
    for (const Case *list : {drawing_cases, fixed_function_cases, resource_cases, image_cases, image_more_cases, d3dx_object_cases, pipeline_cases}) {
        for (; list->name; ++list) {
            if (count > 1 && strcmp(arguments[1], list->name)) continue;
            case_name = list->name;
            list->run();
            ++ran;
        }
    }
    if (!ran) fprintf(stderr, "no such test\n");
    return failures || !ran;
}
