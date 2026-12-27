/* Resizing and colour keys for the D3DX functions. */
#include "d3dx_pictures.h"

#include <algorithm>
#include <cmath>

namespace d3dx {

namespace {

struct Weight {
    UINT source;
    float share;
};

/* Pixels past an edge wrap round unless a mirror flag is given, as documented for D3DX_FILTER_MIRROR. */
UINT inside(int position, UINT size, bool mirror)
{
    int n = int(size);
    if (!mirror) return UINT(((position % n) + n) % n);
    position = ((position % (2 * n)) + 2 * n) % (2 * n);
    return UINT(position < n ? position : 2 * n - 1 - position);
}

/* For each target pixel along one axis, the source pixels it is made of. */
std::vector<std::vector<Weight>> weights(UINT from, UINT to, DWORD filter, bool mirror)
{
    std::vector<std::vector<Weight>> all(to);
    double scale = double(from) / to;
    for (UINT i = 0; i < to; ++i) {
        std::vector<Weight> &list = all[i];
        double centre = (i + 0.5) * scale;
        switch (filter & 7) {
        case D3DX_FILTER_NONE:
            if (i < from) list.push_back({i, 1});
            continue;
        case D3DX_FILTER_POINT:
            list.push_back({std::min(UINT(centre), from - 1), 1});
            continue;
        case D3DX_FILTER_BOX: { /* the average of the area covered */
            double start = i * scale, end = start + scale;
            if (scale < 1) start = std::floor(centre), end = start + 1;
            for (UINT s = UINT(start); s < from && s < end - 1e-9; ++s)
                list.push_back({s, float(std::min(end, s + 1.0) - std::max(start, double(s)))});
            break;
        }
        default: { /* linear, and triangle: a tent as wide as the reduction, so that every pixel counts */
            double reach = (filter & 7) == D3DX_FILTER_LINEAR ? 1 : std::max(1.0, scale);
            for (int s = int(std::floor(centre - reach - 0.5)); s <= int(std::ceil(centre + reach)); ++s) {
                double share = 1 - std::fabs(s + 0.5 - centre) / reach;
                if (share > 1e-6) list.push_back({inside(s, from, mirror), float(share)});
            }
        }
        }
        float sum = 0;
        for (const Weight &w : list) sum += w.share;
        for (Weight &w : list) w.share /= sum;
    }
    return all;
}

void add(Pixel &to, const Pixel &from, float share)
{
    to.r += from.r * share, to.g += from.g * share, to.b += from.b * share, to.a += from.a * share;
}

}

Picture resize(const Picture &source, UINT width, UINT height, DWORD filter)
{
    if (source.width == width && source.height == height) return source;
    std::vector<std::vector<Weight>> across = weights(source.width, width, filter, filter & D3DX_FILTER_MIRROR_U);
    std::vector<std::vector<Weight>> down = weights(source.height, height, filter, filter & D3DX_FILTER_MIRROR_V);
    Picture half(width, source.height), result(width, height);
    for (UINT y = 0; y < source.height; ++y)
        for (UINT x = 0; x < width; ++x)
            for (const Weight &w : across[x])
                add(half.pixels[size_t(y) * width + x], source.pixels[size_t(y) * source.width + w.source], w.share);
    for (UINT y = 0; y < height; ++y)
        for (const Weight &w : down[y])
            for (UINT x = 0; x < width; ++x)
                add(result.pixels[size_t(y) * width + x], half.pixels[size_t(w.source) * width + x], w.share);
    return result;
}

void apply_color_key(Picture &picture, D3DCOLOR key)
{
    if (!key) return;
    auto byte = [](float value) { return DWORD(std::lround(std::clamp(value, 0.f, 1.f) * 255)); };
    for (Pixel &p : picture.pixels)
        if (D3DCOLOR_ARGB(byte(p.a), byte(p.r), byte(p.g), byte(p.b)) == key) p = {0, 0, 0, 0};
}

}
