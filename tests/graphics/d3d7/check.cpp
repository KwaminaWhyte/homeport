#include "check.h"

#include "../../../kit/src/window/kit.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

extern "C" const char kit_program_name[] = "kit-d3d7-test";
int failures;

bool close_to(DWORD found, DWORD wanted, int steps, const char *what, const char *file, int line)
{
    bool good = true;
    for (int shift = 0; shift < 24; shift += 8) good &= abs(int(found >> shift & 255) - int(wanted >> shift & 255)) <= steps;
    if (!good) fprintf(stderr, "%s:%d: at %s found %06x, wanted %06x within %d\n", file, line, what, unsigned(found & 0xffffff), unsigned(wanted & 0xffffff), steps);
    return good;
}

Quad::Quad(float left, float top, float right, float bottom, DWORD colour, float z, float u, float v)
    : corners{{left, top, z, 1, colour, 0, 0, 0}, {right, top, z, 1, colour, 0, u, 0}, {left, bottom, z, 1, colour, 0, 0, v}, {right, bottom, z, 1, colour, 0, u, v}} {}

std::vector<Solid> square(float size, float z)
{
    Solid a = {-size, size, z, 0, 0, -1, 0, 0}, b = {size, size, z, 0, 0, -1, 1, 0}, c = {-size, -size, z, 0, 0, -1, 0, 1}, d = {size, -size, z, 0, 0, -1, 1, 1};
    return {a, b, c, d};
}

D3DMATRIX identity()
{
    D3DMATRIX m = {};
    m._11 = m._22 = m._33 = m._44 = 1;
    return m;
}

HWND make_window(int width, int height, DWORD style)
{
    WNDCLASSA c = {};
    c.lpfnWndProc = DefWindowProcA;
    c.lpszClassName = "test";
    RegisterClassA(&c);
    HWND window = CreateWindowExA(0, "test", "test", style | WS_VISIBLE, 0, 0, width, height, nullptr, nullptr, nullptr, nullptr);
    if (!window) fprintf(stderr, "no window\n"), exit(1);
    return window;
}

void pump()
{
    MSG message;
    while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}

Shot shown(const std::function<void()> &present)
{
    static int number;
    char file[1024], option[1100];
    snprintf(file, sizeof file, "%s/shown-%d-%d.png", getenv("HOME"), int(getpid()), number++);
    snprintf(option, sizeof option, "0:%s", file);
    CHECK(kit_test_option("--shot", option) == 2);
    pump();
    for (int i = 0; i < 3 && kit_picture_waiting; ++i) present(), pump();
    CHECK(!kit_picture_waiting);
    Shot shot;
    SDL_Surface *read = SDL_LoadPNG(file), *picture = read ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_XRGB8888) : nullptr;
    CHECK(picture);
    if (picture) {
        shot.width = UINT(picture->w), shot.height = UINT(picture->h);
        shot.pixels.resize(size_t(picture->w) * size_t(picture->h));
        for (int y = 0; y < picture->h; ++y) memcpy(&shot.pixels[size_t(y) * shot.width], static_cast<BYTE *>(picture->pixels) + y * picture->pitch, shot.width * 4);
    }
    SDL_DestroySurface(read), SDL_DestroySurface(picture);
    if (!getenv("KEEP")) remove(file);
    return shot;
}

static DWORD widen(DWORD value, DWORD mask)
{
    if (!mask) return 0;
    int low = __builtin_ctz(mask);
    return ((value & mask) >> low) * 255 / (mask >> low);
}
static DWORD narrow(DWORD value, DWORD mask)
{
    if (!mask) return 0;
    int low = __builtin_ctz(mask);
    return (value * (mask >> low) + 127) / 255 << low;
}

template <class S, class D> Shot read_surface(S *surface)
{
    Shot shot;
    D desc = {};
    desc.dwSize = sizeof desc;
    HRESULT hr = surface->Lock(nullptr, &desc, DDLOCK_WAIT | DDLOCK_READONLY, nullptr);
    OK(hr);
    if (FAILED(hr)) return shot;
    const DDPIXELFORMAT &format = desc.ddpfPixelFormat;
    shot.width = desc.dwWidth, shot.height = desc.dwHeight;
    for (DWORD y = 0; y < desc.dwHeight; ++y)
        for (DWORD x = 0; x < desc.dwWidth; ++x) {
            DWORD value = 0;
            memcpy(&value, static_cast<BYTE *>(desc.lpSurface) + int(y) * desc.lPitch + x * format.dwRGBBitCount / 8, format.dwRGBBitCount / 8);
            shot.pixels.push_back(widen(value, format.dwRBitMask) << 16 | widen(value, format.dwGBitMask) << 8 | widen(value, format.dwBBitMask));
        }
    surface->Unlock(nullptr);
    return shot;
}

template <class S, class D> void fill_surface(S *surface, const std::function<DWORD(int, int)> &colour)
{
    D desc = {};
    desc.dwSize = sizeof desc;
    HRESULT hr = surface->Lock(nullptr, &desc, DDLOCK_WAIT, nullptr);
    OK(hr);
    if (FAILED(hr)) return;
    const DDPIXELFORMAT &format = desc.ddpfPixelFormat;
    for (DWORD y = 0; y < desc.dwHeight; ++y)
        for (DWORD x = 0; x < desc.dwWidth; ++x) {
            DWORD c = colour(int(x), int(y)), value = c;
            if (!(format.dwFlags & DDPF_PALETTEINDEXED8))
                value = narrow(c >> 16 & 255, format.dwRBitMask) | narrow(c >> 8 & 255, format.dwGBitMask) | narrow(c & 255, format.dwBBitMask)
                    | (format.dwFlags & DDPF_ALPHAPIXELS ? narrow(c >> 24, format.dwRGBAlphaBitMask) : 0);
            memcpy(static_cast<BYTE *>(desc.lpSurface) + int(y) * desc.lPitch + x * format.dwRGBBitCount / 8, &value, format.dwRGBBitCount / 8);
        }
    surface->Unlock(nullptr);
}
template Shot read_surface<IDirectDrawSurface, DDSURFACEDESC>(IDirectDrawSurface *);
template Shot read_surface<IDirectDrawSurface4, DDSURFACEDESC2>(IDirectDrawSurface4 *);
template Shot read_surface<IDirectDrawSurface7, DDSURFACEDESC2>(IDirectDrawSurface7 *);
template void fill_surface<IDirectDrawSurface, DDSURFACEDESC>(IDirectDrawSurface *, const std::function<DWORD(int, int)> &);
template void fill_surface<IDirectDrawSurface4, DDSURFACEDESC2>(IDirectDrawSurface4 *, const std::function<DWORD(int, int)> &);
template void fill_surface<IDirectDrawSurface7, DDSURFACEDESC2>(IDirectDrawSurface7 *, const std::function<DWORD(int, int)> &);

DDPIXELFORMAT rgb_format(int bits, DWORD red, DWORD green, DWORD blue, DWORD alpha)
{
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format;
    format.dwFlags = DDPF_RGB | (alpha ? DDPF_ALPHAPIXELS : 0);
    format.dwRGBBitCount = DWORD(bits);
    format.dwRBitMask = red, format.dwGBitMask = green, format.dwBBitMask = blue, format.dwRGBAlphaBitMask = alpha;
    return format;
}

DDPIXELFORMAT palette_format()
{
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format;
    format.dwFlags = DDPF_RGB | DDPF_PALETTEINDEXED8;
    format.dwRGBBitCount = 8;
    return format;
}

IDirectDrawSurface7 *Rig::surface(DWORD caps, DWORD width, DWORD height, const DDPIXELFORMAT *format, DWORD caps2, DWORD levels)
{
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | (format ? DDSD_PIXELFORMAT : 0) | (levels ? DDSD_MIPMAPCOUNT : 0);
    desc.dwWidth = width, desc.dwHeight = height, desc.dwMipMapCount = levels;
    desc.ddsCaps.dwCaps = caps, desc.ddsCaps.dwCaps2 = caps2;
    if (format) desc.ddpfPixelFormat = *format;
    IDirectDrawSurface7 *made = nullptr;
    HRESULT hr = draw->CreateSurface(&desc, &made, nullptr);
    if (FAILED(hr)) fprintf(stderr, "CreateSurface(%x, %u, %u) = %08x\n", unsigned(caps), unsigned(width), unsigned(height), unsigned(hr)), exit(1);
    return made;
}

Rig::Rig(int bits, bool with_device, const GUID &kind) : bits(bits)
{
    window = make_window(WIDTH, HEIGHT);
    HRESULT hr = DirectDrawCreateEx(nullptr, reinterpret_cast<void **>(&draw), IID_IDirectDraw7, nullptr);
    if (FAILED(hr)) fprintf(stderr, "DirectDrawCreateEx = %08x\n", unsigned(hr)), exit(1);
    OK(draw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
    OK(draw->SetDisplayMode(WIDTH, HEIGHT, DWORD(bits), 0, 0));
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE;
    desc.dwBackBufferCount = 1;
    hr = draw->CreateSurface(&desc, &front, nullptr);
    if (FAILED(hr)) fprintf(stderr, "primary surface = %08x\n", unsigned(hr)), exit(1);
    DDSCAPS2 caps = {};
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    OK(front->GetAttachedSurface(&caps, &back));
    DDPIXELFORMAT format = {};
    format.dwSize = sizeof format;
    format.dwFlags = DDPF_ZBUFFER, format.dwZBufferBitDepth = 16, format.dwZBitMask = 0xffff;
    depth = surface(DDSCAPS_ZBUFFER | DDSCAPS_VIDEOMEMORY, WIDTH, HEIGHT, &format);
    OK(back->AddAttachedSurface(depth));
    if (with_device) make_device(kind);
}

void Rig::make_device(const GUID &kind)
{
    HRESULT hr = d3d ? D3D_OK : draw->QueryInterface(IID_IDirect3D7, reinterpret_cast<void **>(&d3d));
    if (SUCCEEDED(hr)) hr = d3d->CreateDevice(kind, back, &device);
    if (FAILED(hr)) fprintf(stderr, "no Direct3D 7 device: %08x\n", unsigned(hr)), exit(1);
    D3DVIEWPORT7 view = {0, 0, WIDTH, HEIGHT, 0, 1};
    OK(device->SetViewport(&view));
    plain();
}

Rig::~Rig()
{
    if (device) CHECK(device->Release() == 0);
    if (d3d) d3d->Release();
    depth->Release(), back->Release(), front->Release();
    CHECK(draw->Release() == 0);
    DestroyWindow(window);
}

void Rig::clear(DWORD colour, float z) { OK(device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, colour, z, 0)); }

void Rig::quad(const Quad &quad)
{
    Screen corners[4];
    memcpy(corners, quad.corners, sizeof corners);
    OK(device->DrawPrimitive(D3DPT_TRIANGLESTRIP, D3DFVF_TLVERTEX, corners, 4, 0));
}

void Rig::plain()
{
    OK(device->SetRenderState(D3DRENDERSTATE_LIGHTING, FALSE));
    OK(device->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE));
    OK(device->SetRenderState(D3DRENDERSTATE_ZENABLE, D3DZB_FALSE));
}

int main(int count, char **arguments)
{
    for (const Case *cases : {drawing_cases, texture_cases, screen_cases, older_cases, frame_cases})
        for (; cases->name; ++cases)
            if (count == 2 && !strcmp(cases->name, arguments[1])) {
                cases->run();
                return failures != 0;
            }
    fprintf(stderr, "no such case\n");
    return 1;
}
