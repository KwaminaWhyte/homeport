/* Drawing with GDI on a Direct3D 9 surface. The surface stays locked while the program has the DC, as on Windows; it draws on
 * a copy in a DIB of 32 bits, which goes back into the surface when the DC is released. */
#include "surface_dc.h"

#include <cstring>
#include <mutex>
#include <unordered_map>

namespace {

struct Drawn { HDC dc; HBITMAP bitmap; HGDIOBJ before; BYTE *pixels; D3DLOCKED_RECT locked; D3DSURFACE_DESC desc; };
std::mutex &mutex = *new std::mutex;
std::unordered_map<IDirect3DSurface9 *, Drawn> &drawn = *new std::unordered_map<IDirect3DSurface9 *, Drawn>;

BYTE widened(unsigned value, unsigned bits) { return BYTE(value << (8 - bits) | value >> (2 * bits - 8)); }

/* One line, between the surface and 32 bits of blue, green, red. */
void read_line(D3DFORMAT format, const BYTE *from, BYTE *to, UINT width)
{
    if (format == D3DFMT_X8R8G8B8) return void(memcpy(to, from, size_t(width) * 4));
    for (UINT x = 0; x < width; ++x, to += 4) {
        to[3] = 0;
        if (format == D3DFMT_R8G8B8) {
            memcpy(to, from + size_t(x) * 3, 3);
            continue;
        }
        WORD pixel;
        memcpy(&pixel, from + size_t(x) * 2, 2);
        const unsigned green = format == D3DFMT_R5G6B5 ? 6 : 5;
        to[0] = widened(pixel & 31, 5), to[1] = widened(pixel >> 5 & ((1u << green) - 1), green), to[2] = widened(pixel >> (5 + green) & 31, 5);
    }
}
void write_line(D3DFORMAT format, const BYTE *from, BYTE *to, UINT width)
{
    if (format == D3DFMT_X8R8G8B8) return void(memcpy(to, from, size_t(width) * 4));
    for (UINT x = 0; x < width; ++x, from += 4) {
        if (format == D3DFMT_R8G8B8) {
            memcpy(to + size_t(x) * 3, from, 3);
            continue;
        }
        const unsigned green = format == D3DFMT_R5G6B5 ? 6 : 5;
        const WORD pixel = WORD(from[0] >> 3 | from[1] >> (8 - green) << 5 | from[2] >> 3 << (5 + green));
        memcpy(to + size_t(x) * 2, &pixel, 2);
    }
}
bool can_draw(D3DFORMAT format) { return format == D3DFMT_X8R8G8B8 || format == D3DFMT_R8G8B8 || format == D3DFMT_R5G6B5 || format == D3DFMT_X1R5G5B5; }

} // namespace

HRESULT WINAPI kit_surface_get_dc(IDirect3DSurface9 *surface, HDC *dc)
{
    if (!dc) return D3DERR_INVALIDCALL;
    *dc = nullptr;
    std::lock_guard<std::mutex> hold(mutex);
    Drawn d = {};
    if (drawn.count(surface) || FAILED(surface->GetDesc(&d.desc)) || !can_draw(d.desc.Format)) return D3DERR_INVALIDCALL;
    const HRESULT result = surface->LockRect(&d.locked, nullptr, 0);
    if (FAILED(result)) return result;
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = LONG(d.desc.Width), info.bmiHeader.biHeight = -LONG(d.desc.Height);
    info.bmiHeader.biPlanes = 1, info.bmiHeader.biBitCount = 32;
    void *pixels = nullptr;
    d.dc = CreateCompatibleDC(nullptr);
    d.bitmap = d.dc ? CreateDIBSection(d.dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0) : nullptr;
    if (!d.bitmap || !pixels) {
        if (d.bitmap) DeleteObject(d.bitmap);
        if (d.dc) DeleteDC(d.dc);
        surface->UnlockRect();
        return E_OUTOFMEMORY;
    }
    d.pixels = static_cast<BYTE *>(pixels);
    for (UINT y = 0; y < d.desc.Height; ++y) read_line(d.desc.Format, static_cast<const BYTE *>(d.locked.pBits) + ptrdiff_t(y) * d.locked.Pitch, d.pixels + size_t(y) * d.desc.Width * 4, d.desc.Width);
    d.before = SelectObject(d.dc, d.bitmap);
    drawn[surface] = d;
    *dc = d.dc;
    return D3D_OK;
}

HRESULT WINAPI kit_surface_release_dc(IDirect3DSurface9 *surface, HDC dc)
{
    std::lock_guard<std::mutex> hold(mutex);
    auto found = drawn.find(surface);
    if (found == drawn.end() || found->second.dc != dc) return D3DERR_INVALIDCALL;
    const Drawn d = found->second;
    drawn.erase(found);
    GdiFlush();
    for (UINT y = 0; y < d.desc.Height; ++y) write_line(d.desc.Format, d.pixels + size_t(y) * d.desc.Width * 4, static_cast<BYTE *>(d.locked.pBits) + ptrdiff_t(y) * d.locked.Pitch, d.desc.Width);
    SelectObject(d.dc, d.before);
    DeleteObject(d.bitmap);
    DeleteDC(d.dc);
    return surface->UnlockRect();
}
