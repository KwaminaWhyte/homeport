/* D3DX 9: normal maps out of pictures of heights, by the central difference that Microsoft's reference tells of. */
#include "d3dx_extra.h"
#include "d3dx_pictures.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace d3dx;

namespace {

int place(int at, int size, bool mirror)
{
    if (!mirror) return ((at % size) + size) % size;
    at = ((at % (2 * size)) + 2 * size) % (2 * size);
    return at < size ? at : 2 * size - 1 - at;
}

float height_of(const Pixel &p, DWORD channel)
{
    switch (channel) {
    case D3DX_CHANNEL_RED: return p.r;
    case D3DX_CHANNEL_GREEN: return p.g;
    case D3DX_CHANNEL_BLUE: return p.b;
    case D3DX_CHANNEL_ALPHA: return p.a;
    default: return p.r * 0.2125f + p.g * 0.7154f + p.b * 0.0721f;
    }
}

/* How open the sky is above a dot: 1 with nothing higher around it. In eight directions, the steepest way up within sixteen
 * dots takes its part of the half circle. Microsoft tells only what 1 and 0 mean. */
template <class Height> float open_sky(const Height &height, int x, int y, float amplitude)
{
    static const int ways[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
    const float here = height(x, y);
    float open = 0;
    for (const auto &way : ways) {
        const float step = std::sqrt(float(way[0] * way[0] + way[1] * way[1]));
        float steepest = 0;
        for (int i = 1; i <= 16; ++i) steepest = std::max(steepest, (height(x + way[0] * i, y + way[1] * i) - here) * std::fabs(amplitude) / (step * float(i)));
        open += 1 - steepest / std::sqrt(1 + steepest * steepest);
    }
    return open / 8;
}

Picture normals_of(const Picture &heights, DWORD flags, DWORD channel, float amplitude)
{
    const bool mirror_u = flags & D3DX_NORMALMAP_MIRROR_U, mirror_v = flags & D3DX_NORMALMAP_MIRROR_V;
    const float sign = flags & D3DX_NORMALMAP_INVERTSIGN ? -1.f : 1.f;
    const auto height = [&](int x, int y) {
        return height_of(heights.pixels[size_t(place(y, int(heights.height), mirror_v)) * heights.width + size_t(place(x, int(heights.width), mirror_u))], channel);
    };
    Picture out(heights.width, heights.height);
    for (int y = 0; y < int(heights.height); ++y)
        for (int x = 0; x < int(heights.width); ++x) {
            const float nx = (height(x - 1, y) - height(x + 1, y)) * 0.5f * amplitude, ny = (height(x, y - 1) - height(x, y + 1)) * 0.5f * amplitude;
            const float part = sign * 0.5f / std::sqrt(nx * nx + ny * ny + 1);
            out.pixels[size_t(y) * heights.width + size_t(x)] = {nx * part + 0.5f, ny * part + 0.5f, part + 0.5f,
                                                                flags & D3DX_NORMALMAP_COMPUTE_OCCLUSION ? open_sky(height, x, y, amplitude) : 1.f};
        }
    return out;
}

template <class T> struct Held {
    T *object = nullptr;
    ~Held() { if (object) object->Release(); }
};

}

/* Every level gets its own normals, from the source's level of the same size, or from the heights made smaller where the source has none. */
HRESULT WINAPI D3DXComputeNormalMap(LPDIRECT3DTEXTURE9 texture, LPDIRECT3DTEXTURE9 source, const PALETTEENTRY *palette, DWORD flags, DWORD channel, FLOAT amplitude)
{
    const DWORD known = D3DX_NORMALMAP_MIRROR | D3DX_NORMALMAP_INVERTSIGN | D3DX_NORMALMAP_COMPUTE_OCCLUSION;
    if (!texture || !source || texture->GetType() != D3DRTYPE_TEXTURE || source->GetType() != D3DRTYPE_TEXTURE || (flags & ~known) || channel > D3DX_CHANNEL_LUMINANCE)
        return D3DERR_INVALIDCALL;
    D3DSURFACE_DESC to, from;
    if (FAILED(source->GetLevelDesc(0, &from)) || FAILED(texture->GetLevelDesc(0, &to)) || to.Width != from.Width || to.Height != from.Height) return D3DERR_INVALIDCALL;
    Picture heights;
    for (UINT level = 0; level < texture->GetLevelCount(); ++level) {
        Held<IDirect3DSurface9> read, written;
        HRESULT hr = texture->GetSurfaceLevel(level, &written.object);
        if (FAILED(hr)) return hr;
        if (level < source->GetLevelCount()) {
            Piece piece;
            if (FAILED(hr = source->GetSurfaceLevel(level, &read.object)) || FAILED(hr = take(read.object, palette, nullptr, piece))) return hr;
            heights = piece.slice(0);
        } else {
            heights = resize(heights, std::max(heights.width / 2, 1u), std::max(heights.height / 2, 1u), D3DX_FILTER_BOX);
        }
        const Picture normals = normals_of(heights, flags, channel, amplitude);
        const size_t pitch = size_t(normals.width) * sizeof(Pixel);
        const Memory memory = {D3DFMT_A32B32G32R32F, normals.width, normals.height, pitch, reinterpret_cast<const BYTE *>(normals.pixels.data()), nullptr};
        if (FAILED(hr = load_surface(written.object, nullptr, memory, nullptr, D3DX_FILTER_NONE, 0, nullptr))) return hr;
    }
    return D3D_OK;
}
