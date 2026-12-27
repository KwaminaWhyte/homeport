#include "check.h"

#include <stdlib.h>
#include <string.h>

extern "C" const char kit_program_name[] = "kit-d3d8-test";
extern "C" int draw_from_c(IDirect3DDevice8 *device);
int failures;

bool close_to(DWORD found, DWORD wanted, int steps, const char *what, const char *file, int line)
{
    bool good = true;
    for (int shift = 0; shift < 24; shift += 8) good &= abs(int(found >> shift & 255) - int(wanted >> shift & 255)) <= steps;
    if (!good) fprintf(stderr, "%s:%d: at %s found %06x, wanted %06x within %d\n", file, line, what, unsigned(found & 0xffffff), unsigned(wanted & 0xffffff), steps);
    return good;
}

Rig::Rig()
{
    WNDCLASSA c = {};
    c.lpfnWndProc = DefWindowProcA;
    c.lpszClassName = "test";
    RegisterClassA(&c);
    window = CreateWindowExA(0, "test", "test", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    d3d = Direct3DCreate8(D3D_SDK_VERSION);
    if (!window || !d3d) {
        fprintf(stderr, "no window or no Direct3D (%p, %p)\n", (void *)window, (void *)d3d);
        exit(1);
    }
    params.BackBufferWidth = params.BackBufferHeight = 64;
    params.BackBufferFormat = D3DFMT_X8R8G8B8, params.BackBufferCount = 1;
    params.SwapEffect = D3DSWAPEFFECT_DISCARD, params.hDeviceWindow = window, params.Windowed = TRUE;
    params.EnableAutoDepthStencil = TRUE, params.AutoDepthStencilFormat = D3DFMT_D24S8;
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

/* As games take screenshots: CopyRects to a surface in system memory. */
Shot Rig::read(IDirect3DSurface8 *target)
{
    Shot shot;
    IDirect3DSurface8 *back = target, *copy = nullptr;
    D3DSURFACE_DESC desc = {};
    D3DLOCKED_RECT locked = {};
    if (!target) OK(device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &back));
    OK(back->GetDesc(&desc));
    OK(device->CreateImageSurface(desc.Width, desc.Height, desc.Format, &copy));
    OK(device->CopyRects(back, nullptr, 0, copy, nullptr));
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

IDirect3DTexture8 *Rig::texture(UINT width, UINT height, const DWORD *bits)
{
    IDirect3DTexture8 *result = nullptr;
    D3DLOCKED_RECT locked = {};
    OK(device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &result));
    OK(result->LockRect(0, &locked, nullptr, 0));
    for (UINT y = 0; y < height; ++y) memcpy(static_cast<BYTE *>(locked.pBits) + int(y) * locked.Pitch, bits + y * width, width * 4);
    OK(result->UnlockRect(0));
    return result;
}

void Rig::quad(float left, float top, float right, float bottom, DWORD colour, float z)
{
    /* Direct3D 8 puts pixel centres on whole numbers. */
    const Screen corners[] = {{left - 0.5f, top - 0.5f, z, 1, colour, 0, 0}, {right - 0.5f, top - 0.5f, z, 1, colour, 1, 0},
                              {left - 0.5f, bottom - 0.5f, z, 1, colour, 0, 1}, {right - 0.5f, bottom - 0.5f, z, 1, colour, 1, 1}};
    OK(device->SetVertexShader(Screen::FVF));
    OK(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof corners[0]));
}

void Rig::plain()
{
    OK(device->SetRenderState(D3DRS_LIGHTING, FALSE));
    OK(device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE));
    OK(device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE));
}

D3DMATRIX identity()
{
    D3DMATRIX m = {};
    m._11 = m._22 = m._33 = m._44 = 1;
    return m;
}

static void from_c()
{
    Rig rig;
    CHECK(draw_from_c(rig.device) == 0);
    PIXEL(rig.read(), 32, 32, YELLOW, 0);
}
static const Case own_cases[] = {{"from_c", from_c}, {nullptr, nullptr}};

int main(int count, char **arguments)
{
    for (const Case *cases : {drawing_cases, shader_cases, resource_cases, own_cases})
        for (; cases->name; ++cases)
            if (count == 2 && !strcmp(cases->name, arguments[1])) {
                cases->run();
                return failures != 0;
            }
    fprintf(stderr, "no such case\n");
    return 1;
}
