/* D3DX 9: surfaces, volumes and textures are saved as image files. A .dds file has the levels, faces and slices as they are, in their
 * own format. The other files have one picture: of a texture the largest level, of a cube its first face, of a volume its first slice. */
#include "d3dx_extra.h"
#include "../d3dx/memory.h"
#include "d3dx_pictures.h"

#include <algorithm>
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

/* A part of a picture in memory. A part of a compressed one that is not cut between its blocks is made anew. */
void cut(const Memory &all, size_t slice, UINT left, UINT top, UINT front, Piece &out)
{
    const size_t pitch = row_size(all.format, out.width), rows = row_count(all.format, out.height);
    const bool straight = !is_compressed(all.format) || (left % 4 == 0 && top % 4 == 0);
    out.format = all.format, out.palette = all.palette;
    out.bytes.resize(pitch * rows * out.depth);
    for (UINT z = 0; z < out.depth; ++z) {
        Memory from = all;
        from.bits += (front + z) * slice;
        BYTE *to = out.bytes.data() + z * pitch * rows;
        if (straight) {
            const BYTE *start = from.bits + row_count(all.format, top) * all.pitch + (left ? row_size(all.format, left) : 0);
            for (size_t y = 0; y < rows; ++y) std::memcpy(to + y * pitch, start + y * all.pitch, pitch);
            continue;
        }
        const Picture whole = decode(from);
        Picture part(out.width, out.height);
        for (UINT y = 0; y < out.height; ++y) std::copy_n(&whole.pixels[size_t(top + y) * whole.width + left], out.width, &part.pixels[size_t(y) * out.width]);
        encode(part, all.format, to, pitch);
    }
}

HRESULT write_file(HANDLE file, const std::vector<BYTE> &bytes)
{
    if (!file || file == INVALID_HANDLE_VALUE) return D3DERR_INVALIDCALL;
    size_t done = 0;
    bool ok = true;
    while (done < bytes.size() && ok) {
        DWORD wrote = 0;
        const DWORD ask = DWORD(std::min<size_t>(bytes.size() - done, 0x100000));
        ok = WriteFile(file, bytes.data() + done, ask, &wrote, nullptr) && wrote > 0;
        done += wrote;
    }
    CloseHandle(file);
    return ok ? D3D_OK : D3DERR_INVALIDCALL;
}

/* Where a file goes: into a buffer, or to a path of either kind. */
struct Place {
    ID3DXBuffer **buffer = nullptr;
    LPCSTR narrow = nullptr;
    LPCWSTR wide = nullptr;
    bool good() const
    {
        if (buffer) *buffer = nullptr;
        return buffer || narrow || wide;
    }
    HRESULT put(const std::vector<BYTE> &bytes) const
    {
        if (buffer) return kit_d3dx_buffer(bytes.data(), bytes.size(), buffer);
        return write_file(narrow ? CreateFileA(narrow, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)
                                 : CreateFileW(wide, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr), bytes);
    }
};

HRESULT save(const Place &place, D3DXIMAGE_FILEFORMAT format, const std::vector<Piece> &levels, UINT faces, bool volume)
{
    std::vector<BYTE> bytes;
    if (format == D3DXIFF_TGA || format == D3DXIFF_PPM) std::fprintf(stderr, "D3DX9: .tga and .ppm files are read, not written, as with Microsoft's D3DX\n");
    if (!(format == D3DXIFF_DDS ? write_dds(levels, faces, volume, bytes) : write_picture(levels[0].slice(0), format, bytes))) return D3DERR_INVALIDCALL;
    return place.put(bytes);
}

HRESULT save_surface(const Place &place, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DSURFACE9 surface, const PALETTEENTRY *palette, const RECT *rect)
{
    if (!place.good() || !surface) return D3DERR_INVALIDCALL;
    std::vector<Piece> one(1);
    const HRESULT hr = take(surface, palette, rect, one[0]);
    return FAILED(hr) ? hr : save(place, format, one, 1, false);
}

HRESULT save_volume(const Place &place, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DVOLUME9 volume, const PALETTEENTRY *palette, const D3DBOX *box)
{
    if (!place.good() || !volume) return D3DERR_INVALIDCALL;
    std::vector<Piece> one(1);
    const HRESULT hr = take(volume, palette, box, one[0]);
    return FAILED(hr) ? hr : save(place, format, one, 1, true);
}

HRESULT save_texture(const Place &place, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DBASETEXTURE9 texture, const PALETTEENTRY *palette)
{
    if (!place.good() || !texture) return D3DERR_INVALIDCALL;
    const D3DRESOURCETYPE type = texture->GetType();
    const bool volume = type == D3DRTYPE_VOLUMETEXTURE;
    const UINT faces = type == D3DRTYPE_CUBETEXTURE ? 6 : 1, levels = texture->GetLevelCount();
    std::vector<Piece> all(format == D3DXIFF_DDS ? size_t(faces) * levels : 1);
    for (size_t i = 0; i < all.size(); ++i) {
        const UINT face = UINT(i / levels), level = UINT(i % levels);
        HRESULT hr;
        if (volume) {
            Held<IDirect3DVolume9> part;
            hr = static_cast<IDirect3DVolumeTexture9 *>(texture)->GetVolumeLevel(level, &part.object);
            if (SUCCEEDED(hr)) hr = take(part.object, palette, nullptr, all[i]);
        } else {
            Held<IDirect3DSurface9> part;
            hr = faces == 6 ? static_cast<IDirect3DCubeTexture9 *>(texture)->GetCubeMapSurface(D3DCUBEMAP_FACES(face), level, &part.object)
                            : static_cast<IDirect3DTexture9 *>(texture)->GetSurfaceLevel(level, &part.object);
            if (SUCCEEDED(hr)) hr = take(part.object, palette, nullptr, all[i]);
        }
        if (FAILED(hr)) return hr;
    }
    return save(place, format, all, faces, volume);
}

}

HRESULT d3dx::take(IDirect3DSurface9 *surface, const PALETTEENTRY *palette, const RECT *rect, Piece &out)
{
    D3DSURFACE_DESC desc;
    HRESULT hr = surface->GetDesc(&desc);
    if (FAILED(hr)) return hr;
    const RECT area = rect ? *rect : RECT{0, 0, LONG(desc.Width), LONG(desc.Height)};
    if (!format_size(desc.Format) || area.left < 0 || area.top < 0 || area.left >= area.right || area.top >= area.bottom || area.right > LONG(desc.Width)
        || area.bottom > LONG(desc.Height))
        return D3DERR_INVALIDCALL;
    D3DLOCKED_RECT locked = {};
    Held<IDirect3DDevice9> device;
    Held<IDirect3DSurface9> copy;
    IDirect3DSurface9 *read = surface;
    if (FAILED(surface->LockRect(&locked, nullptr, D3DLOCK_READONLY))) {
        if (FAILED(hr = surface->GetDevice(&device.object))) return hr;
        if (FAILED(hr = device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy.object, nullptr))) return hr;
        if (FAILED(hr = device->GetRenderTargetData(surface, copy.object)) || FAILED(hr = copy->LockRect(&locked, nullptr, D3DLOCK_READONLY))) return hr;
        read = copy.object;
    }
    out.width = UINT(area.right - area.left), out.height = UINT(area.bottom - area.top), out.depth = 1;
    cut({desc.Format, desc.Width, desc.Height, size_t(locked.Pitch), static_cast<const BYTE *>(locked.pBits), palette}, 0, UINT(area.left), UINT(area.top), 0, out);
    read->UnlockRect();
    return D3D_OK;
}

HRESULT d3dx::take(IDirect3DVolume9 *volume, const PALETTEENTRY *palette, const D3DBOX *box, Piece &out)
{
    D3DVOLUME_DESC desc;
    HRESULT hr = volume->GetDesc(&desc);
    if (FAILED(hr)) return hr;
    const D3DBOX area = box ? *box : D3DBOX{0, 0, desc.Width, desc.Height, 0, desc.Depth};
    if (!format_size(desc.Format) || area.Left >= area.Right || area.Top >= area.Bottom || area.Front >= area.Back || area.Right > desc.Width || area.Bottom > desc.Height
        || area.Back > desc.Depth)
        return D3DERR_INVALIDCALL;
    D3DLOCKED_BOX locked = {};
    if (FAILED(hr = volume->LockBox(&locked, nullptr, D3DLOCK_READONLY))) return hr; /* memory of the card's own, as Microsoft tells */
    out.width = area.Right - area.Left, out.height = area.Bottom - area.Top, out.depth = area.Back - area.Front;
    cut({desc.Format, desc.Width, desc.Height, size_t(locked.RowPitch), static_cast<const BYTE *>(locked.pBits), palette}, size_t(locked.SlicePitch), area.Left, area.Top,
        area.Front, out);
    volume->UnlockBox();
    return D3D_OK;
}

HRESULT WINAPI D3DXSaveSurfaceToFileA(LPCSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DSURFACE9 surface, const PALETTEENTRY *palette, const RECT *rect)
{
    return save_surface({nullptr, file, nullptr}, format, surface, palette, rect);
}

HRESULT WINAPI D3DXSaveSurfaceToFileW(LPCWSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DSURFACE9 surface, const PALETTEENTRY *palette, const RECT *rect)
{
    return save_surface({nullptr, nullptr, file}, format, surface, palette, rect);
}

HRESULT WINAPI D3DXSaveSurfaceToFileInMemory(ID3DXBuffer **buffer, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DSURFACE9 surface, const PALETTEENTRY *palette, const RECT *rect)
{
    return save_surface({buffer, nullptr, nullptr}, format, surface, palette, rect);
}

HRESULT WINAPI D3DXSaveVolumeToFileA(LPCSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DVOLUME9 volume, const PALETTEENTRY *palette, const D3DBOX *box)
{
    return save_volume({nullptr, file, nullptr}, format, volume, palette, box);
}

HRESULT WINAPI D3DXSaveVolumeToFileW(LPCWSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DVOLUME9 volume, const PALETTEENTRY *palette, const D3DBOX *box)
{
    return save_volume({nullptr, nullptr, file}, format, volume, palette, box);
}

HRESULT WINAPI D3DXSaveVolumeToFileInMemory(ID3DXBuffer **buffer, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DVOLUME9 volume, const PALETTEENTRY *palette, const D3DBOX *box)
{
    return save_volume({buffer, nullptr, nullptr}, format, volume, palette, box);
}

HRESULT WINAPI D3DXSaveTextureToFileA(LPCSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DBASETEXTURE9 texture, const PALETTEENTRY *palette)
{
    return save_texture({nullptr, file, nullptr}, format, texture, palette);
}

HRESULT WINAPI D3DXSaveTextureToFileW(LPCWSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DBASETEXTURE9 texture, const PALETTEENTRY *palette)
{
    return save_texture({nullptr, nullptr, file}, format, texture, palette);
}

HRESULT WINAPI D3DXSaveTextureToFileInMemory(ID3DXBuffer **buffer, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DBASETEXTURE9 texture, const PALETTEENTRY *palette)
{
    return save_texture({buffer, nullptr, nullptr}, format, texture, palette);
}
