/* D3DX 9 saving surfaces and textures (BMP, PNG and DDS) and building normal maps. */
#include "d3dx_extra.h"
#include "d3dx_pictures.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace d3dx;

namespace {

template <class T> struct Held {
    T *object = nullptr;
    ~Held() { if (object) object->Release(); }
    T *operator->() const { return object; }
};

class KitBuffer final : public ID3DXBuffer {
public:
    explicit KitBuffer(std::vector<BYTE> bytes) : bytes_(std::move(bytes)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **out) override
    {
        if (out) *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = --refs_;
        if (!left) delete this;
        return left;
    }
    LPVOID STDMETHODCALLTYPE GetBufferPointer() override { return bytes_.empty() ? nullptr : bytes_.data(); }
    UINT STDMETHODCALLTYPE GetBufferSize() override { return UINT(bytes_.size()); }
private:
    std::vector<BYTE> bytes_;
    ULONG refs_ = 1;
};

ID3DXBuffer *make_buffer(std::vector<BYTE> bytes) { return new KitBuffer(std::move(bytes)); }

BYTE to_byte(float value) { return BYTE(std::lround(std::clamp(value, 0.f, 1.f) * 255)); }

void put_u16(std::vector<BYTE> &out, UINT value)
{
    out.push_back(BYTE(value));
    out.push_back(BYTE(value >> 8));
}

void put_u32(std::vector<BYTE> &out, UINT value)
{
    for (int i = 0; i < 4; ++i) out.push_back(BYTE(value >> (8 * i)));
}

void put_u32_at(std::vector<BYTE> &out, size_t at, UINT value)
{
    for (int i = 0; i < 4; ++i) out[at + size_t(i)] = BYTE(value >> (8 * i));
}

HRESULT surface_picture(IDirect3DSurface9 *surface, const PALETTEENTRY *palette, const RECT *rect, Picture &out)
{
    if (!surface) return D3DERR_INVALIDCALL;
    D3DSURFACE_DESC desc;
    HRESULT hr = surface->GetDesc(&desc);
    if (FAILED(hr)) return hr;
    if (!format_size(desc.Format) || !desc.Width || !desc.Height) return D3DERR_INVALIDCALL;
    RECT whole = {0, 0, LONG(desc.Width), LONG(desc.Height)};
    RECT area = rect ? *rect : whole;
    if (area.left < 0 || area.top < 0 || area.left >= area.right || area.top >= area.bottom ||
        area.right > whole.right || area.bottom > whole.bottom)
        return D3DERR_INVALIDCALL;
    D3DLOCKED_RECT locked = {};
    Held<IDirect3DDevice9> device;
    Held<IDirect3DSurface9> copy;
    IDirect3DSurface9 *read = surface;
    if (FAILED(surface->LockRect(&locked, nullptr, D3DLOCK_READONLY))) {
        if (FAILED(hr = surface->GetDevice(&device.object))) return hr;
        if (FAILED(hr = device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy.object, nullptr)))
            return hr;
        if (FAILED(hr = device->GetRenderTargetData(surface, copy.object))) return hr;
        if (FAILED(hr = copy.object->LockRect(&locked, nullptr, D3DLOCK_READONLY))) return hr;
        read = copy.object;
    }
    Memory memory = {desc.Format, desc.Width, desc.Height, size_t(locked.Pitch), static_cast<const BYTE *>(locked.pBits), palette};
    Picture full = decode(memory);
    read->UnlockRect();
    UINT width = UINT(area.right - area.left), height = UINT(area.bottom - area.top);
    if (area.left == 0 && area.top == 0 && width == desc.Width && height == desc.Height) {
        out = std::move(full);
        return D3D_OK;
    }
    out = Picture(width, height);
    for (UINT y = 0; y < height; ++y)
        for (UINT x = 0; x < width; ++x)
            out.pixels[size_t(y) * width + x] = full.pixels[size_t(UINT(area.top) + y) * desc.Width + UINT(area.left) + x];
    return D3D_OK;
}

void write_bmp(const Picture &picture, std::vector<BYTE> &out)
{
    const UINT width = picture.width, height = picture.height;
    out.push_back('B'), out.push_back('M');
    put_u32(out, 14 + 108 + width * height * 4);
    put_u32(out, 0);
    put_u32(out, 14 + 108);
    put_u32(out, 108), put_u32(out, width), put_u32(out, height);
    put_u16(out, 1), put_u16(out, 32);
    put_u32(out, 3), put_u32(out, width * height * 4);
    put_u32(out, 0), put_u32(out, 0), put_u32(out, 0), put_u32(out, 0);
    put_u32(out, 0x00ff0000), put_u32(out, 0x0000ff00), put_u32(out, 0x000000ff), put_u32(out, 0xff000000);
    put_u32(out, 0x73524742); /* sRGB */
    for (int i = 0; i < 3; ++i) put_u32(out, 0), put_u32(out, 0), put_u32(out, 0);
    put_u32(out, 0), put_u32(out, 0), put_u32(out, 0);
    for (UINT row = 0; row < height; ++row) {
        const Pixel *line = &picture.pixels[size_t(height - 1 - row) * width];
        for (UINT x = 0; x < width; ++x) {
            out.push_back(to_byte(line[x].b));
            out.push_back(to_byte(line[x].g));
            out.push_back(to_byte(line[x].r));
            out.push_back(to_byte(line[x].a));
        }
    }
}

void write_dds(const Picture &picture, std::vector<BYTE> &out)
{
    const UINT width = picture.width, height = picture.height;
    out.resize(128);
    std::memcpy(out.data(), "DDS ", 4);
    put_u32_at(out, 4, 124);
    put_u32_at(out, 8, 0x100f); /* caps | height | width | pitch | pixelformat */
    put_u32_at(out, 12, height);
    put_u32_at(out, 16, width);
    put_u32_at(out, 20, width * 4);
    put_u32_at(out, 24, 0);
    put_u32_at(out, 28, 1);
    put_u32_at(out, 76, 32);
    put_u32_at(out, 80, 0x41);
    put_u32_at(out, 84, 0);
    put_u32_at(out, 88, 32);
    put_u32_at(out, 92, 0x00ff0000);
    put_u32_at(out, 96, 0x0000ff00);
    put_u32_at(out, 100, 0x000000ff);
    put_u32_at(out, 104, 0xff000000);
    put_u32_at(out, 108, 0x1000);
    for (const Pixel &p : picture.pixels) {
        out.push_back(to_byte(p.b));
        out.push_back(to_byte(p.g));
        out.push_back(to_byte(p.r));
        out.push_back(to_byte(p.a));
    }
}

bool write_png(const Picture &picture, std::vector<BYTE> &out)
{
    SDL_Surface *surface = SDL_CreateSurface(int(picture.width), int(picture.height), SDL_PIXELFORMAT_RGBA32);
    if (!surface) return false;
    for (UINT y = 0; y < picture.height; ++y)
        for (UINT x = 0; x < picture.width; ++x) {
            const Pixel &p = picture.pixels[size_t(y) * picture.width + x];
            SDL_WriteSurfacePixel(surface, int(x), int(y), to_byte(p.r), to_byte(p.g), to_byte(p.b), to_byte(p.a));
        }
    SDL_IOStream *stream = SDL_IOFromDynamicMem();
    bool ok = stream && SDL_SavePNG_IO(surface, stream, false);
    if (ok) {
        size_t size = size_t(SDL_GetIOSize(stream));
        out.resize(size);
        ok = SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(stream, out.data(), out.size()) == out.size();
    }
    if (stream) SDL_CloseIO(stream);
    SDL_DestroySurface(surface);
    return ok;
}

void say_once(UINT which, const char *what)
{
    static bool said[8] = {};
    if (which < 8 && !said[which]) {
        said[which] = true;
        std::fprintf(stderr, "D3DX9: %s is not implemented by the porting kit\n", what);
    }
}

HRESULT save_picture(const Picture &picture, D3DXIMAGE_FILEFORMAT format, std::vector<BYTE> &out)
{
    if (!picture.width || !picture.height) return D3DERR_INVALIDCALL;
    out.clear();
    switch (format) {
    case D3DXIFF_BMP: write_bmp(picture, out); return D3D_OK;
    case D3DXIFF_PNG: return write_png(picture, out) ? D3D_OK : D3DERR_INVALIDCALL;
    case D3DXIFF_DDS: write_dds(picture, out); return D3D_OK;
    default:
        say_once(0, "saving in this image format (BMP, PNG and DDS are written)");
        return E_NOTIMPL;
    }
}

HRESULT finish_write(HANDLE file, const std::vector<BYTE> &bytes)
{
    if (!file || file == INVALID_HANDLE_VALUE) return D3DERR_INVALIDCALL;
    size_t done = 0;
    bool ok = true;
    while (done < bytes.size() && ok) {
        DWORD wrote = 0;
        DWORD ask = DWORD(std::min<size_t>(bytes.size() - done, 0x100000));
        ok = WriteFile(file, bytes.data() + done, ask, &wrote, nullptr) && wrote > 0;
        done += wrote;
    }
    CloseHandle(file);
    return ok ? D3D_OK : D3DERR_INVALIDCALL;
}

HRESULT write_file(LPCSTR path, const std::vector<BYTE> &bytes)
{
    if (!path) return D3DERR_INVALIDCALL;
    return finish_write(CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr), bytes);
}

HRESULT write_file(LPCWSTR path, const std::vector<BYTE> &bytes)
{
    if (!path) return D3DERR_INVALIDCALL;
    return finish_write(CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr), bytes);
}

HRESULT save_surface(ID3DXBuffer **buffer, LPCVOID path, bool wide, D3DXIMAGE_FILEFORMAT format,
                     LPDIRECT3DSURFACE9 surface, const PALETTEENTRY *palette, const RECT *rect)
{
    if (!surface) return D3DERR_INVALIDCALL;
    if (!buffer && !path) return D3DERR_INVALIDCALL;
    if (buffer) *buffer = nullptr;
    Picture picture;
    HRESULT hr = surface_picture(surface, palette, rect, picture);
    if (FAILED(hr)) return hr;
    std::vector<BYTE> bytes;
    hr = save_picture(picture, format, bytes);
    if (FAILED(hr)) return hr;
    if (buffer) {
        *buffer = make_buffer(std::move(bytes));
        return D3D_OK;
    }
    return wide ? write_file(static_cast<LPCWSTR>(path), bytes) : write_file(static_cast<LPCSTR>(path), bytes);
}

HRESULT save_texture(ID3DXBuffer **buffer, LPCVOID path, bool wide, D3DXIMAGE_FILEFORMAT format,
                     LPDIRECT3DBASETEXTURE9 texture, const PALETTEENTRY *palette)
{
    if (!texture) return D3DERR_INVALIDCALL;
    if (texture->GetType() != D3DRTYPE_TEXTURE) {
        if (buffer) *buffer = nullptr;
        say_once(1, "D3DXSaveTextureToFile for cube or volume textures");
        return E_NOTIMPL;
    }
    Held<IDirect3DSurface9> surface;
    HRESULT hr = static_cast<IDirect3DTexture9 *>(texture)->GetSurfaceLevel(0, &surface.object);
    if (FAILED(hr)) return hr;
    return save_surface(buffer, path, wide, format, surface.object, palette, nullptr);
}

float height_at(const Picture &picture, int x, int y, DWORD channel, bool mirror_u, bool mirror_v)
{
    int w = int(picture.width), h = int(picture.height);
    if (mirror_u) {
        x = ((x % (2 * w)) + 2 * w) % (2 * w);
        if (x >= w) x = 2 * w - 1 - x;
    } else {
        x = ((x % w) + w) % w;
    }
    if (mirror_v) {
        y = ((y % (2 * h)) + 2 * h) % (2 * h);
        if (y >= h) y = 2 * h - 1 - y;
    } else {
        y = ((y % h) + h) % h;
    }
    const Pixel &p = picture.pixels[size_t(y) * picture.width + x];
    switch (channel) {
    case D3DX_CHANNEL_RED: return p.r;
    case D3DX_CHANNEL_GREEN: return p.g;
    case D3DX_CHANNEL_BLUE: return p.b;
    case D3DX_CHANNEL_ALPHA: return p.a;
    case D3DX_CHANNEL_LUMINANCE: return p.r * 0.2125f + p.g * 0.7154f + p.b * 0.0721f;
    default: return 0;
    }
}

}

HRESULT WINAPI D3DXSaveSurfaceToFileA(LPCSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DSURFACE9 surface,
                                      const PALETTEENTRY *palette, const RECT *rect)
{
    return save_surface(nullptr, file, false, format, surface, palette, rect);
}

HRESULT WINAPI D3DXSaveSurfaceToFileW(LPCWSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DSURFACE9 surface,
                                      const PALETTEENTRY *palette, const RECT *rect)
{
    return save_surface(nullptr, file, true, format, surface, palette, rect);
}

HRESULT WINAPI D3DXSaveSurfaceToFileInMemory(ID3DXBuffer **buffer, D3DXIMAGE_FILEFORMAT format,
                                             LPDIRECT3DSURFACE9 surface, const PALETTEENTRY *palette, const RECT *rect)
{
    return save_surface(buffer, nullptr, false, format, surface, palette, rect);
}

HRESULT WINAPI D3DXSaveTextureToFileA(LPCSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DBASETEXTURE9 texture,
                                      const PALETTEENTRY *palette)
{
    return save_texture(nullptr, file, false, format, texture, palette);
}

HRESULT WINAPI D3DXSaveTextureToFileW(LPCWSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DBASETEXTURE9 texture,
                                      const PALETTEENTRY *palette)
{
    return save_texture(nullptr, file, true, format, texture, palette);
}

HRESULT WINAPI D3DXSaveTextureToFileInMemory(ID3DXBuffer **buffer, D3DXIMAGE_FILEFORMAT format,
                                             LPDIRECT3DBASETEXTURE9 texture, const PALETTEENTRY *palette)
{
    return save_texture(buffer, nullptr, false, format, texture, palette);
}

HRESULT WINAPI D3DXComputeNormalMap(LPDIRECT3DTEXTURE9 texture, LPDIRECT3DTEXTURE9 source,
                                    const PALETTEENTRY *palette, DWORD flags, DWORD channel, FLOAT amplitude)
{
    if (!texture || !source || texture->GetType() != D3DRTYPE_TEXTURE || source->GetType() != D3DRTYPE_TEXTURE)
        return D3DERR_INVALIDCALL;
    DWORD known = D3DX_NORMALMAP_MIRROR | D3DX_NORMALMAP_INVERTSIGN | D3DX_NORMALMAP_COMPUTE_OCCLUSION;
    if (flags & ~known) {
        say_once(2, "D3DXComputeNormalMap with unknown flags");
        return D3DERR_INVALIDCALL;
    }
    if (flags & D3DX_NORMALMAP_COMPUTE_OCCLUSION) {
        say_once(3, "D3DXComputeNormalMap with D3DX_NORMALMAP_COMPUTE_OCCLUSION");
        return E_NOTIMPL;
    }
    if (channel > D3DX_CHANNEL_LUMINANCE) return D3DERR_INVALIDCALL;
    D3DSURFACE_DESC dest_desc, source_desc;
    HRESULT hr = source->GetLevelDesc(0, &source_desc);
    if (FAILED(hr)) return hr;
    hr = texture->GetLevelDesc(0, &dest_desc);
    if (FAILED(hr)) return hr;
    if (dest_desc.Width != source_desc.Width || dest_desc.Height != source_desc.Height) return D3DERR_INVALIDCALL;
    Held<IDirect3DSurface9> source_surface, dest_surface;
    if (FAILED(hr = source->GetSurfaceLevel(0, &source_surface.object))) return hr;
    if (FAILED(hr = texture->GetSurfaceLevel(0, &dest_surface.object))) return hr;
    Picture heights;
    if (FAILED(hr = surface_picture(source_surface.object, palette, nullptr, heights))) return hr;
    Picture normals(heights.width, heights.height);
    bool mirror_u = (flags & D3DX_NORMALMAP_MIRROR_U) != 0, mirror_v = (flags & D3DX_NORMALMAP_MIRROR_V) != 0;
    bool invert = (flags & D3DX_NORMALMAP_INVERTSIGN) != 0;
    for (UINT y = 0; y < heights.height; ++y) {
        for (UINT x = 0; x < heights.width; ++x) {
            float left = height_at(heights, int(x) - 1, int(y), channel, mirror_u, mirror_v);
            float right = height_at(heights, int(x) + 1, int(y), channel, mirror_u, mirror_v);
            float up = height_at(heights, int(x), int(y) - 1, channel, mirror_u, mirror_v);
            float down = height_at(heights, int(x), int(y) + 1, channel, mirror_u, mirror_v);
            float dx = (right - left) * 0.5f * amplitude, dy = (down - up) * 0.5f * amplitude;
            float nx = -dx, ny = -dy, nz = 1.0f;
            if (invert) nx = -nx, ny = -ny, nz = -nz;
            float len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len > 0) nx /= len, ny /= len, nz /= len;
            normals.pixels[size_t(y) * heights.width + x] = {nx * 0.5f + 0.5f, ny * 0.5f + 0.5f, nz * 0.5f + 0.5f, 1.0f};
        }
    }
    std::vector<BYTE> bytes(size_t(normals.width) * normals.height * 4);
    encode(normals, D3DFMT_A8R8G8B8, bytes.data(), size_t(normals.width) * 4);
    Memory memory = {D3DFMT_A8R8G8B8, normals.width, normals.height, size_t(normals.width) * 4, bytes.data(), nullptr};
    return load_surface(dest_surface.object, nullptr, memory, nullptr, D3DX_FILTER_NONE, 0, nullptr);
}
