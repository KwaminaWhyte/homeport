/* D3DX 9 volume texture loading, filtering and volume surface loads for the kit. */
#include "d3dx_extra.h"
#include "d3dx_pictures.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

using namespace d3dx;

namespace {

template <class T> struct Held {
    T *object = nullptr;
    ~Held() { if (object) object->Release(); }
    T *operator->() const { return object; }
};

bool good_filter(DWORD filter)
{
    DWORD kind = filter & 7;
    return kind >= D3DX_FILTER_NONE && kind <= D3DX_FILTER_BOX;
}

struct VolumeMemory {
    D3DFORMAT format;
    UINT width, height, depth;
    size_t row_pitch, slice_pitch;
    const BYTE *bits;
    const PALETTEENTRY *palette;
};

bool box_ok(const D3DBOX &b, UINT width, UINT height, UINT depth)
{
    return b.Left < b.Right && b.Right <= width && b.Top < b.Bottom && b.Bottom <= height &&
        b.Front < b.Back && b.Back <= depth;
}

bool blocks_ok(const D3DBOX &b, UINT width, UINT height, D3DFORMAT format)
{
    if (!is_compressed(format)) return true;
    return !(b.Left % 4) && !(b.Top % 4) && (!(b.Right % 4) || b.Right == width) &&
        (!(b.Bottom % 4) || b.Bottom == height);
}

Picture cropped(Picture all, UINT left, UINT top, UINT width, UINT height)
{
    if (!width || !height) return Picture();
    if (left == 0 && top == 0 && width == all.width && height == all.height) return all;
    Picture out(width, height);
    for (UINT y = 0; y < height; ++y)
        for (UINT x = 0; x < width; ++x)
            if (top + y < all.height && left + x < all.width)
                out.pixels[size_t(y) * width + x] = all.pixels[size_t(top + y) * all.width + left + x];
    return out;
}

UINT wrapped(int position, UINT size, bool mirror)
{
    int n = int(size);
    if (!mirror) return UINT(((position % n) + n) % n);
    position = ((position % (2 * n)) + 2 * n) % (2 * n);
    return UINT(position < n ? position : 2 * n - 1 - position);
}

std::vector<std::pair<UINT, float>> depth_weights(UINT from, UINT to, UINT z, DWORD filter, bool mirror)
{
    std::vector<std::pair<UINT, float>> list;
    double scale = double(from) / to, centre = (z + 0.5) * scale;
    switch (filter & 7) {
    case D3DX_FILTER_NONE:
        if (z < from) list.push_back({z, 1});
        break;
    case D3DX_FILTER_POINT:
        list.push_back({std::min(UINT(centre), from - 1), 1});
        break;
    case D3DX_FILTER_BOX: {
        double start = z * scale, end = start + scale;
        if (scale < 1) start = std::floor(centre), end = start + 1;
        for (UINT s = UINT(start); s < from && s < end - 1e-9; ++s)
            list.push_back({s, float(std::min(end, s + 1.0) - std::max(start, double(s)))});
        break;
    }
    default: {
        double reach = (filter & 7) == D3DX_FILTER_LINEAR ? 1 : std::max(1.0, scale);
        for (int s = int(std::floor(centre - reach - 0.5)); s <= int(std::ceil(centre + reach)); ++s) {
            double share = 1 - std::fabs(s + 0.5 - centre) / reach;
            if (share > 1e-6) list.push_back({wrapped(s, from, mirror), float(share)});
        }
    }
    }
    float sum = 0;
    for (auto &w : list) sum += w.second;
    for (auto &w : list) w.second /= sum;
    return list;
}

void add_pixels(Picture &to, const Picture &from, float share)
{
    for (size_t i = 0; i < to.pixels.size() && i < from.pixels.size(); ++i) {
        to.pixels[i].r += from.pixels[i].r * share;
        to.pixels[i].g += from.pixels[i].g * share;
        to.pixels[i].b += from.pixels[i].b * share;
        to.pixels[i].a += from.pixels[i].a * share;
    }
}

HRESULT write_volume(IDirect3DVolume9 *target, const PALETTEENTRY *target_palette, const D3DBOX *target_box,
                     std::vector<Picture> slices, DWORD filter, D3DCOLOR key)
{
    if (!target || slices.empty()) return D3DERR_INVALIDCALL;
    D3DVOLUME_DESC desc;
    HRESULT hr = target->GetDesc(&desc);
    if (FAILED(hr)) return hr;
    D3DBOX to = target_box ? *target_box : D3DBOX{0, 0, desc.Width, desc.Height, 0, desc.Depth};
    if (!box_ok(to, desc.Width, desc.Height, desc.Depth) || !format_size(desc.Format) || !blocks_ok(to, desc.Width, desc.Height, desc.Format)
        || (desc.Format == D3DFMT_P8 && !target_palette))
        return D3DERR_INVALIDCALL;
    if (filter == D3DX_DEFAULT) filter = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;
    if (!good_filter(filter)) return D3DERR_INVALIDCALL;
    UINT tw = to.Right - to.Left, th = to.Bottom - to.Top, td = to.Back - to.Front;

    for (Picture &slice : slices) {
        apply_color_key(slice, key);
        if (slice.width != tw || slice.height != th) slice = resize(slice, tw, th, filter);
    }
    std::vector<Picture> out;
    if (slices.size() == td) {
        out = std::move(slices);
    } else {
        out.resize(td);
        bool mirror = (filter & D3DX_FILTER_MIRROR_W) != 0;
        for (UINT z = 0; z < td; ++z) {
            out[z] = Picture(tw, th);
            for (const auto &w : depth_weights(UINT(slices.size()), td, z, filter, mirror)) add_pixels(out[z], slices[w.first], w.second);
        }
    }
    D3DLOCKED_BOX locked = {};
    if (FAILED(hr = target->LockBox(&locked, target_box, 0))) return hr;
    for (UINT z = 0; z < td; ++z) {
        BYTE *base = static_cast<BYTE *>(locked.pBits) + ptrdiff_t(z) * locked.SlicePitch;
        if (desc.Format == D3DFMT_P8)
            encode_palette(out[z], target_palette, base, size_t(locked.RowPitch));
        else
            encode(out[z], desc.Format, base, size_t(locked.RowPitch));
    }
    target->UnlockBox();
    return D3D_OK;
}

HRESULT load_volume_box(IDirect3DVolume9 *target, const PALETTEENTRY *target_palette, const D3DBOX *target_box,
                        const VolumeMemory &source, const D3DBOX *source_box, DWORD filter, D3DCOLOR key)
{
    if (!target || !source.bits || !format_size(source.format) || !source.width || !source.height || !source.depth)
        return D3DERR_INVALIDCALL;
    D3DBOX from = source_box ? *source_box : D3DBOX{0, 0, source.width, source.height, 0, source.depth};
    if (!box_ok(from, source.width, source.height, source.depth) || !blocks_ok(from, source.width, source.height, source.format))
        return D3DERR_INVALIDCALL;
    UINT sw = from.Right - from.Left, sh = from.Bottom - from.Top;
    std::vector<Picture> slices;
    slices.reserve(from.Back - from.Front);
    for (UINT z = from.Front; z < from.Back; ++z) {
        Memory memory = {source.format, source.width, source.height, source.row_pitch,
                         source.bits + size_t(z) * source.slice_pitch, source.palette};
        slices.push_back(cropped(decode(memory), from.Left, from.Top, sw, sh));
    }
    return write_volume(target, target_palette, target_box, std::move(slices), filter, key);
}

UINT volume_mip_levels(UINT size, UINT asked, UINT from_file)
{
    UINT most = 1;
    while (std::max(size, 1u) >> most) ++most;
    if (asked == D3DX_FROM_FILE) return std::min(std::max(from_file, 1u), most);
    if (!asked || asked == D3DX_DEFAULT || asked > most) return most;
    return asked;
}

}

HRESULT WINAPI D3DXLoadVolumeFromMemory(LPDIRECT3DVOLUME9 target, const PALETTEENTRY *target_palette,
                                        const D3DBOX *target_box, LPCVOID memory, D3DFORMAT format, UINT row_pitch,
                                        UINT slice_pitch, const PALETTEENTRY *palette, const D3DBOX *source_box,
                                        DWORD filter, D3DCOLOR color_key)
{
    if (!target || !memory || !source_box || !format_size(format) || !source_box->Right || !source_box->Bottom ||
        !source_box->Back || source_box->Left >= source_box->Right || source_box->Top >= source_box->Bottom ||
        source_box->Front >= source_box->Back)
        return D3DERR_INVALIDCALL;
    if (row_pitch < row_size(format, source_box->Right)) return D3DERR_INVALIDCALL;
    size_t slice = slice_pitch;
    if (source_box->Back - source_box->Front > 1) {
        size_t needed = size_t(row_pitch) * row_count(format, source_box->Bottom);
        if (slice < needed) return D3DERR_INVALIDCALL;
    } else if (!slice) {
        slice = size_t(row_pitch) * row_count(format, source_box->Bottom);
    }
    VolumeMemory source = {format, source_box->Right, source_box->Bottom, source_box->Back, row_pitch, slice,
                           static_cast<const BYTE *>(memory), palette};
    return load_volume_box(target, target_palette, target_box, source, source_box, filter, color_key);
}

HRESULT WINAPI D3DXLoadVolumeFromFileInMemory(LPDIRECT3DVOLUME9 target, const PALETTEENTRY *target_palette,
                                              const D3DBOX *target_box, LPCVOID data, UINT size,
                                              const D3DBOX *source_box, DWORD filter, D3DCOLOR color_key,
                                              D3DXIMAGE_INFO *info)
{
    if (!target || !data || !size) return D3DERR_INVALIDCALL;
    File file;
    if (!read_file(data, size, file, true) || file.cube) return D3DXERR_INVALIDDATA;
    if (info) *info = file.info;
    const Memory &level = file.levels[0];
    UINT depth = level.depth ? level.depth : 1;
    VolumeMemory source = {level.format, level.width, level.height, depth, level.pitch,
                           level.pitch * row_count(level.format, level.height), level.bits, file.palette};
    return load_volume_box(target, target_palette, target_box, source, source_box, filter, color_key);
}

HRESULT WINAPI D3DXLoadVolumeFromVolume(LPDIRECT3DVOLUME9 target, const PALETTEENTRY *target_palette,
                                        const D3DBOX *target_box, LPDIRECT3DVOLUME9 source,
                                        const PALETTEENTRY *source_palette, const D3DBOX *source_box, DWORD filter,
                                        D3DCOLOR color_key)
{
    if (!target || !source) return D3DERR_INVALIDCALL;
    D3DVOLUME_DESC desc;
    HRESULT hr = source->GetDesc(&desc);
    if (FAILED(hr)) return hr;
    D3DBOX from = source_box ? *source_box : D3DBOX{0, 0, desc.Width, desc.Height, 0, desc.Depth};
    if (!box_ok(from, desc.Width, desc.Height, desc.Depth) || !blocks_ok(from, desc.Width, desc.Height, desc.Format))
        return D3DERR_INVALIDCALL;
    D3DLOCKED_BOX locked = {};
    if (FAILED(hr = source->LockBox(&locked, source_box, D3DLOCK_READONLY))) return hr;
    UINT sw = from.Right - from.Left, sh = from.Bottom - from.Top, sd = from.Back - from.Front;
    std::vector<Picture> slices;
    slices.reserve(sd);
    for (UINT z = 0; z < sd; ++z) {
        Memory memory = {desc.Format, sw, sh, size_t(locked.RowPitch),
                         static_cast<const BYTE *>(locked.pBits) + ptrdiff_t(z) * locked.SlicePitch, source_palette};
        slices.push_back(decode(memory));
    }
    source->UnlockBox();
    return write_volume(target, target_palette, target_box, std::move(slices), filter, color_key);
}

HRESULT WINAPI D3DXFilterVolumeTexture(LPDIRECT3DVOLUMETEXTURE9 volume, const PALETTEENTRY *palette, UINT source_level,
                                       DWORD filter)
{
    if (!volume || volume->GetType() != D3DRTYPE_VOLUMETEXTURE) return D3DERR_INVALIDCALL;
    if (source_level == D3DX_DEFAULT) source_level = 0;
    UINT levels = volume->GetLevelCount();
    if (source_level >= levels) return D3DERR_INVALIDCALL;
    if (filter == D3DX_DEFAULT) filter = D3DX_FILTER_BOX;
    HRESULT hr = D3D_OK;
    for (UINT i = source_level + 1; i < levels && SUCCEEDED(hr); ++i) {
        Held<IDirect3DVolume9> larger, smaller;
        hr = volume->GetVolumeLevel(i - 1, &larger.object);
        if (SUCCEEDED(hr)) hr = volume->GetVolumeLevel(i, &smaller.object);
        if (SUCCEEDED(hr)) hr = D3DXLoadVolumeFromVolume(smaller.object, palette, nullptr, larger.object, palette, nullptr, filter, 0);
    }
    return hr;
}

HRESULT WINAPI D3DXCreateVolumeTextureFromFileInMemoryEx(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size,
                                                         UINT width_arg, UINT height_arg, UINT depth_arg,
                                                         UINT levels_arg, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                                                         DWORD filter, DWORD mip_filter, D3DCOLOR color_key,
                                                         D3DXIMAGE_INFO *info, PALETTEENTRY *palette,
                                                         LPDIRECT3DVOLUMETEXTURE9 *texture)
{
    if (!device || !data || !size || !texture) return D3DERR_INVALIDCALL;
    *texture = nullptr;
    File file;
    if (!read_file(data, size, file, true) || file.cube) return D3DXERR_INVALIDDATA;
    UINT skip = mip_filter == D3DX_DEFAULT ? 0 : mip_filter >> D3DX_SKIP_DDS_MIP_LEVELS_SHIFT & D3DX_SKIP_DDS_MIP_LEVELS_MASK;
    UINT source_mips = file.info.MipLevels;
    skip = std::min(skip, source_mips - 1);
    if (filter == D3DX_DEFAULT) filter = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;
    if (mip_filter == D3DX_DEFAULT) mip_filter = D3DX_FILTER_BOX;
    if ((filter & 7) < D3DX_FILTER_NONE || (filter & 7) > D3DX_FILTER_BOX) return D3DERR_INVALIDCALL;

    const Memory &base = file.levels[skip];
    UINT width = side(width_arg, base.width), height = side(height_arg, base.height);
    UINT depth = side(depth_arg, base.depth ? base.depth : 1);
    if (!width || !height || !depth) return D3DERR_INVALIDCALL;
    UINT want_levels = volume_mip_levels(std::max(width, std::max(height, depth)), levels_arg, source_mips - skip);
    if (format == D3DFMT_UNKNOWN || format == D3DFMT_FROM_FILE) format = texture_format(file, color_key);
    if (format == D3DFMT_P8) format = file.palette_has_alpha ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
    if ((is_compressed(format) && (width % 4 || height % 4 || depth % 4)) ||
        !device_has(device, format, usage, D3DRTYPE_VOLUMETEXTURE))
        format = has_alpha(format) ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;

    bool own_levels = (usage & D3DUSAGE_AUTOGENMIPMAP) != 0, staged = pool == D3DPOOL_DEFAULT && !(usage & D3DUSAGE_DYNAMIC);
    Held<IDirect3DVolumeTexture9> result, filled;
    HRESULT hr = device->CreateVolumeTexture(width, height, depth, own_levels ? 0 : want_levels, usage, format, pool,
                                             &result.object, nullptr);
    if (FAILED(hr)) return hr;
    if (staged && FAILED(hr = device->CreateVolumeTexture(width, height, depth, own_levels ? 1 : want_levels, 0, format,
                                                           D3DPOOL_SYSTEMMEM, &filled.object, nullptr)))
        return hr;
    IDirect3DVolumeTexture9 *target = staged ? filled.object : result.object;

    UINT loaded = 0;
    for (; loaded < target->GetLevelCount() && loaded < want_levels && loaded < source_mips - skip; ++loaded) {
        const Memory &source = file.levels[skip + loaded];
        UINT source_depth = source.depth ? source.depth : 1;
        VolumeMemory volume = {source.format, source.width, source.height, source_depth, source.pitch,
                               source.pitch * row_count(source.format, source.height), source.bits, file.palette};
        Held<IDirect3DVolume9> level;
        if (FAILED(hr = target->GetVolumeLevel(loaded, &level.object))) return hr;
        if (FAILED(hr = load_volume_box(level.object, nullptr, nullptr, volume, nullptr, filter, color_key))) return hr;
    }
    if (loaded == 0) return D3DERR_INVALIDCALL;
    if ((mip_filter & 7) != D3DX_FILTER_NONE && loaded < target->GetLevelCount() &&
        FAILED(hr = D3DXFilterVolumeTexture(target, nullptr, loaded - 1, mip_filter & 0x3ffffff)))
        return hr;
    if (staged && FAILED(hr = device->UpdateTexture(target, result.object))) return hr;

    if (info) *info = file.info;
    if (palette) std::memcpy(palette, file.palette, sizeof file.palette);
    *texture = result.object;
    result.object = nullptr;
    return D3D_OK;
}

HRESULT WINAPI D3DXCreateVolumeTextureFromFileInMemory(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size,
                                                       LPDIRECT3DVOLUMETEXTURE9 *texture)
{
    return D3DXCreateVolumeTextureFromFileInMemoryEx(device, data, size, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT,
                                                     D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT,
                                                     D3DX_DEFAULT, 0, nullptr, nullptr, texture);
}
