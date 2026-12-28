/* Reading and writing pixels in Direct3D's formats, for the D3DX functions. */
#include "d3dx_pictures.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace d3dx {

namespace {

struct Channel {
    int bits, shift;
};

enum Kind { COLOUR, LUMINANCE, ALPHA_ONLY, PALETTE, BLOCKS, FLOAT32, FLOAT32_LUM };

struct Layout {
    D3DFORMAT format;
    int size; /* bytes per pixel or block */
    Kind kind;
    Channel r, g, b, a;
};

const Layout layouts[] = {
    {D3DFMT_R8G8B8, 3, COLOUR, {8, 16}, {8, 8}, {8, 0}, {0, 0}},
    {D3DFMT_A8R8G8B8, 4, COLOUR, {8, 16}, {8, 8}, {8, 0}, {8, 24}},
    {D3DFMT_X8R8G8B8, 4, COLOUR, {8, 16}, {8, 8}, {8, 0}, {0, 24}},
    {D3DFMT_A8B8G8R8, 4, COLOUR, {8, 0}, {8, 8}, {8, 16}, {8, 24}},
    {D3DFMT_X8B8G8R8, 4, COLOUR, {8, 0}, {8, 8}, {8, 16}, {0, 24}},
    {D3DFMT_R5G6B5, 2, COLOUR, {5, 11}, {6, 5}, {5, 0}, {0, 0}},
    {D3DFMT_X1R5G5B5, 2, COLOUR, {5, 10}, {5, 5}, {5, 0}, {0, 15}},
    {D3DFMT_A1R5G5B5, 2, COLOUR, {5, 10}, {5, 5}, {5, 0}, {1, 15}},
    {D3DFMT_A4R4G4B4, 2, COLOUR, {4, 8}, {4, 4}, {4, 0}, {4, 12}},
    {D3DFMT_X4R4G4B4, 2, COLOUR, {4, 8}, {4, 4}, {4, 0}, {0, 12}},
    {D3DFMT_R3G3B2, 1, COLOUR, {3, 5}, {3, 2}, {2, 0}, {0, 0}},
    {D3DFMT_A8R3G3B2, 2, COLOUR, {3, 5}, {3, 2}, {2, 0}, {8, 8}},
    {D3DFMT_A2R10G10B10, 4, COLOUR, {10, 20}, {10, 10}, {10, 0}, {2, 30}},
    {D3DFMT_A2B10G10R10, 4, COLOUR, {10, 0}, {10, 10}, {10, 20}, {2, 30}},
    {D3DFMT_A16B16G16R16, 8, COLOUR, {16, 0}, {16, 16}, {16, 32}, {16, 48}},
    {D3DFMT_L8, 1, LUMINANCE, {8, 0}, {8, 0}, {8, 0}, {0, 0}},
    {D3DFMT_L16, 2, LUMINANCE, {16, 0}, {16, 0}, {16, 0}, {0, 0}},
    {D3DFMT_A8L8, 2, LUMINANCE, {8, 0}, {8, 0}, {8, 0}, {8, 8}},
    {D3DFMT_A4L4, 1, LUMINANCE, {4, 0}, {4, 0}, {4, 0}, {4, 4}},
    {D3DFMT_A8, 1, ALPHA_ONLY, {0, 0}, {0, 0}, {0, 0}, {8, 0}},
    {D3DFMT_P8, 1, PALETTE, {0, 0}, {0, 0}, {0, 0}, {0, 0}},
    {D3DFMT_DXT1, 8, BLOCKS, {0, 0}, {0, 0}, {0, 0}, {1, 0}},
    {D3DFMT_DXT2, 16, BLOCKS, {0, 0}, {0, 0}, {0, 0}, {4, 0}},
    {D3DFMT_DXT3, 16, BLOCKS, {0, 0}, {0, 0}, {0, 0}, {4, 0}},
    {D3DFMT_DXT4, 16, BLOCKS, {0, 0}, {0, 0}, {0, 0}, {8, 0}},
    {D3DFMT_DXT5, 16, BLOCKS, {0, 0}, {0, 0}, {0, 0}, {8, 0}},
    {D3DFMT_R32F, 4, FLOAT32_LUM, {32, 0}, {32, 0}, {32, 0}, {0, 0}},
    {D3DFMT_A32B32G32R32F, 16, FLOAT32, {32, 0}, {32, 32}, {32, 64}, {32, 96}},
};

const Layout *layout(D3DFORMAT format)
{
    for (const Layout &l : layouts)
        if (l.format == format) return &l;
    return nullptr;
}

uint64_t load(const BYTE *bytes, int size)
{
    uint64_t value = 0;
    for (int i = 0; i < size; ++i) value |= uint64_t(bytes[i]) << (8 * i);
    return value;
}

void store(BYTE *bytes, int size, uint64_t value)
{
    for (int i = 0; i < size; ++i) bytes[i] = BYTE(value >> (8 * i));
}

float get(uint64_t value, Channel c, float missing)
{
    if (!c.bits) return missing;
    uint64_t most = (1ull << c.bits) - 1;
    return float((value >> c.shift) & most) / float(most);
}

uint64_t put(float value, Channel c)
{
    uint64_t most = (1ull << c.bits) - 1;
    return uint64_t(std::lround(double(std::clamp(value, 0.f, 1.f)) * double(most))) << c.shift;
}

Pixel from565(uint64_t c) { return {get(c, {5, 11}, 0), get(c, {6, 5}, 0), get(c, {5, 0}, 0), 1}; }
uint64_t to565(const Pixel &p) { return put(p.r, {5, 11}) | put(p.g, {6, 5}) | put(p.b, {5, 0}); }

Pixel mix(const Pixel &p, const Pixel &q, float share)
{
    return {p.r + (q.r - p.r) * share, p.g + (q.g - p.g) * share, p.b + (q.b - p.b) * share, 1};
}

/* The four colours of a block. Only DXT1 has the three colour kind with a transparent fourth. */
void block_colours(uint64_t c0, uint64_t c1, bool dxt1, Pixel out[4])
{
    out[0] = from565(c0), out[1] = from565(c1);
    if (c0 > c1 || !dxt1) {
        out[2] = mix(out[0], out[1], 1 / 3.f), out[3] = mix(out[0], out[1], 2 / 3.f);
    } else {
        out[2] = mix(out[0], out[1], 0.5f), out[3] = {0, 0, 0, 0};
    }
}

void block_alphas(uint64_t a0, uint64_t a1, float out[8])
{
    out[0] = float(a0) / 255, out[1] = float(a1) / 255;
    int steps = a0 > a1 ? 7 : 5;
    for (int i = 1; i < steps; ++i) out[i + 1] = (out[0] * float(steps - i) + out[1] * float(i)) / float(steps);
    if (steps == 5) out[6] = 0, out[7] = 1;
}

void decode_block(const BYTE *bytes, D3DFORMAT format, Pixel out[16])
{
    bool dxt1 = format == D3DFMT_DXT1;
    const BYTE *colour = dxt1 ? bytes : bytes + 8;
    Pixel colours[4];
    block_colours(load(colour, 2), load(colour + 2, 2), dxt1, colours);
    uint64_t indices = load(colour + 4, 4), alpha = load(bytes, 8);
    float alphas[8];
    block_alphas(bytes[0], bytes[1], alphas);
    for (int i = 0; i < 16; ++i) {
        out[i] = colours[(indices >> (2 * i)) & 3];
        if (format == D3DFMT_DXT2 || format == D3DFMT_DXT3) out[i].a = float((alpha >> (4 * i)) & 15) / 15;
        else if (!dxt1) out[i].a = alphas[(alpha >> (16 + 3 * i)) & 7];
    }
}

float distance(const Pixel &p, const Pixel &q)
{
    float r = p.r - q.r, g = p.g - q.g, b = p.b - q.b;
    return r * r + g * g + b * b;
}

/* The two ends of the line through the colours, along the direction in which they vary most. */
void block_ends(const Pixel *in, const bool *skip, Pixel &low, Pixel &high)
{
    float mean[3] = {}, spread[3][3] = {}, axis[3] = {1, 1, 1};
    int count = 0;
    for (int i = 0; i < 16; ++i)
        if (!skip[i]) mean[0] += in[i].r, mean[1] += in[i].g, mean[2] += in[i].b, ++count;
    for (float &m : mean) m /= float(std::max(count, 1));
    for (int i = 0; i < 16; ++i) {
        if (skip[i]) continue;
        float d[3] = {in[i].r - mean[0], in[i].g - mean[1], in[i].b - mean[2]};
        for (int j = 0; j < 9; ++j) spread[j / 3][j % 3] += d[j / 3] * d[j % 3];
    }
    int widest = 0;
    for (int j = 1; j < 3; ++j)
        if (spread[j][j] > spread[widest][widest]) widest = j;
    std::memcpy(axis, spread[widest], sizeof axis);
    for (int round = 0; round < 8; ++round) {
        float next[3], length = 0;
        for (int j = 0; j < 3; ++j) next[j] = spread[j][0] * axis[0] + spread[j][1] * axis[1] + spread[j][2] * axis[2];
        for (float n : next) length = std::max(length, std::fabs(n));
        if (length < 1e-9f) break;
        for (int j = 0; j < 3; ++j) axis[j] = next[j] / length;
    }
    float size = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2], first = 0, last = 0;
    for (int i = 0; i < 16 && size > 1e-12f; ++i) {
        if (skip[i]) continue;
        float t = ((in[i].r - mean[0]) * axis[0] + (in[i].g - mean[1]) * axis[1] + (in[i].b - mean[2]) * axis[2]) / size;
        first = std::min(first, t), last = std::max(last, t);
    }
    low = {mean[0] + first * axis[0], mean[1] + first * axis[1], mean[2] + first * axis[2], 1};
    high = {mean[0] + last * axis[0], mean[1] + last * axis[1], mean[2] + last * axis[2], 1};
}

void encode_block(const Pixel in[16], D3DFORMAT format, BYTE *bytes)
{
    bool dxt1 = format == D3DFMT_DXT1, skip[16], holes = false;
    for (int i = 0; i < 16; ++i) skip[i] = dxt1 && in[i].a < 0.5f, holes |= skip[i];
    Pixel low, high, colours[4];
    block_ends(in, skip, low, high);
    uint64_t c0 = to565(high), c1 = to565(low), indices = 0;
    if ((c0 < c1) != holes) std::swap(c0, c1); /* the order says whether the fourth colour is a hole */
    block_colours(c0, c1, dxt1, colours);
    int choices = dxt1 && c0 <= c1 ? 3 : 4;
    for (int i = 0; i < 16; ++i) {
        uint64_t best = 0;
        for (int j = 1; j < choices; ++j)
            if (distance(in[i], colours[j]) < distance(in[i], colours[best])) best = uint64_t(j);
        indices |= (skip[i] ? 3 : best) << (2 * i);
    }
    BYTE *colour = dxt1 ? bytes : bytes + 8;
    store(colour, 2, c0), store(colour + 2, 2, c1), store(colour + 4, 4, indices);
    if (dxt1) return;

    uint64_t alpha = 0;
    if (format == D3DFMT_DXT2 || format == D3DFMT_DXT3) {
        for (int i = 0; i < 16; ++i) alpha |= put(in[i].a, {4, 4 * i});
    } else {
        float most = 0, least = 1, alphas[8];
        for (int i = 0; i < 16; ++i) most = std::max(most, in[i].a), least = std::min(least, in[i].a);
        alpha = put(most, {8, 0}) | put(least, {8, 8});
        block_alphas(alpha & 255, alpha >> 8, alphas);
        for (int i = 0; i < 16; ++i) {
            uint64_t best = 0;
            for (int j = 1; j < 8; ++j)
                if (std::fabs(in[i].a - alphas[j]) < std::fabs(in[i].a - alphas[best])) best = uint64_t(j);
            alpha |= best << (16 + 3 * i);
        }
    }
    store(bytes, 8, alpha);
}

}

size_t format_size(D3DFORMAT format)
{
    const Layout *l = layout(format);
    return l ? size_t(l->size) : 0;
}

bool is_compressed(D3DFORMAT format)
{
    const Layout *l = layout(format);
    return l && l->kind == BLOCKS;
}

bool has_alpha(D3DFORMAT format)
{
    const Layout *l = layout(format);
    return l && l->a.bits;
}

size_t row_size(D3DFORMAT format, UINT width)
{
    return format_size(format) * (is_compressed(format) ? (size_t(width) + 3) / 4 : width);
}

UINT row_count(D3DFORMAT format, UINT height) { return is_compressed(format) ? (height + 3) / 4 : height; }

Picture decode(const Memory &memory)
{
    Picture picture(memory.width, memory.height);
    const Layout *l = layout(memory.format);
    if (!l) return picture;
    if (l->kind == BLOCKS) {
        for (UINT y = 0; y < memory.height; y += 4) {
            for (UINT x = 0; x < memory.width; x += 4) {
                Pixel block[16];
                decode_block(memory.bits + y / 4 * memory.pitch + x / 4 * size_t(l->size), memory.format, block);
                for (UINT i = 0; i < 16; ++i)
                    if (x + i % 4 < memory.width && y + i / 4 < memory.height)
                        picture.pixels[size_t(y + i / 4) * memory.width + x + i % 4] = block[i];
            }
        }
        return picture;
    }
    Pixel *out = picture.pixels.data();
    if (l->kind == FLOAT32 || l->kind == FLOAT32_LUM) {
        auto read_float = [](const BYTE *at, Channel c, float missing) {
            if (!c.bits) return missing;
            float v = 0;
            std::memcpy(&v, at + c.shift / 8, 4);
            return v;
        };
        for (UINT y = 0; y < memory.height; ++y) {
            const BYTE *in = memory.bits + y * memory.pitch;
            for (UINT x = 0; x < memory.width; ++x, in += l->size, ++out) {
                if (l->kind == FLOAT32_LUM) {
                    float v = read_float(in, l->r, 0);
                    *out = {v, v, v, 1};
                } else {
                    *out = {read_float(in, l->r, 0), read_float(in, l->g, 0), read_float(in, l->b, 0),
                            read_float(in, l->a, 1)};
                }
            }
        }
        return picture;
    }
    for (UINT y = 0; y < memory.height; ++y) {
        const BYTE *in = memory.bits + y * memory.pitch;
        for (UINT x = 0; x < memory.width; ++x, in += l->size, ++out) {
            if (l->kind == PALETTE) {
                PALETTEENTRY e = memory.palette ? memory.palette[*in] : PALETTEENTRY{*in, *in, *in, 255};
                *out = {float(e.peRed) / 255, float(e.peGreen) / 255, float(e.peBlue) / 255, float(e.peFlags) / 255};
            } else {
                uint64_t value = load(in, l->size);
                *out = {get(value, l->r, 0), get(value, l->g, 0), get(value, l->b, 0), get(value, l->a, 1)};
            }
        }
    }
    return picture;
}

void encode(const Picture &picture, D3DFORMAT format, BYTE *bits, size_t pitch)
{
    const Layout *l = layout(format);
    if (!l || l->kind == PALETTE) return;
    if (l->kind == BLOCKS) {
        for (UINT y = 0; y < picture.height; y += 4) {
            for (UINT x = 0; x < picture.width; x += 4) {
                Pixel block[16];
                for (UINT i = 0; i < 16; ++i)
                    block[i] = picture.pixels[size_t(std::min(y + i / 4, picture.height - 1)) * picture.width
                                              + std::min(x + i % 4, picture.width - 1)];
                encode_block(block, format, bits + y / 4 * pitch + x / 4 * size_t(l->size));
            }
        }
        return;
    }
    const Pixel *in = picture.pixels.data();
    if (l->kind == FLOAT32 || l->kind == FLOAT32_LUM) {
        for (UINT y = 0; y < picture.height; ++y) {
            BYTE *out = bits + y * pitch;
            for (UINT x = 0; x < picture.width; ++x, ++in, out += l->size) {
                if (l->kind == FLOAT32_LUM) {
                    float v = in->r;
                    std::memcpy(out, &v, 4);
                } else {
                    auto put_float = [&](Channel c, float v) {
                        if (c.bits) std::memcpy(out + c.shift / 8, &v, 4);
                    };
                    put_float(l->r, in->r), put_float(l->g, in->g), put_float(l->b, in->b), put_float(l->a, in->a);
                }
            }
        }
        return;
    }
    /* Unused bits are written as ones, so that an X format read as an A one is opaque. */
    uint64_t unused = format == D3DFMT_X8R8G8B8 || format == D3DFMT_X8B8G8R8 ? 0xff000000u
        : format == D3DFMT_X1R5G5B5 ? 0x8000u : format == D3DFMT_X4R4G4B4 ? 0xf000u : 0;
    for (UINT y = 0; y < picture.height; ++y) {
        BYTE *out = bits + y * pitch;
        for (UINT x = 0; x < picture.width; ++x, ++in, out += l->size) {
            uint64_t value = unused | (l->a.bits ? put(in->a, l->a) : 0);
            if (l->kind == LUMINANCE) value |= put(in->r * 0.2125f + in->g * 0.7154f + in->b * 0.0721f, l->r);
            else if (l->kind == COLOUR) value |= put(in->r, l->r) | put(in->g, l->g) | put(in->b, l->b);
            store(out, l->size, value);
        }
    }
}

void encode_palette(const Picture &picture, const PALETTEENTRY *palette, BYTE *bits, size_t pitch)
{
    if (!palette) {
        for (UINT y = 0; y < picture.height; ++y) {
            BYTE *out = bits + y * pitch;
            for (UINT x = 0; x < picture.width; ++x)
                out[x] = BYTE(std::lround(std::clamp(picture.pixels[size_t(y) * picture.width + x].r, 0.f, 1.f) * 255));
        }
        return;
    }
    for (UINT y = 0; y < picture.height; ++y) {
        BYTE *out = bits + y * pitch;
        for (UINT x = 0; x < picture.width; ++x) {
            const Pixel &p = picture.pixels[size_t(y) * picture.width + x];
            double r = std::clamp(double(p.r), 0.0, 1.0) * 255, g = std::clamp(double(p.g), 0.0, 1.0) * 255,
                   b = std::clamp(double(p.b), 0.0, 1.0) * 255;
            UINT best = 0;
            double best_distance = 1e30;
            for (UINT i = 0; i < 256; ++i) {
                double dr = palette[i].peRed - r, dg = palette[i].peGreen - g, db = palette[i].peBlue - b;
                double distance = dr * dr + dg * dg + db * db;
                if (distance < best_distance) {
                    best_distance = distance, best = i;
                    if (distance == 0) break;
                }
            }
            out[x] = BYTE(best);
        }
    }
}

}
