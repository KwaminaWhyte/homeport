// The container of a compiled shader for Direct3D 10 and 11: "DXBC", a checksum, and parts with a name of four letters each.
#ifndef CONVERT_DXBC_H
#define CONVERT_DXBC_H

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <strings.h>
#include <vector>

inline uint32_t dxbc_word(const std::vector<uint8_t> &data, size_t at) { uint32_t value; std::memcpy(&value, data.data() + at, 4); return value; }
inline void dxbc_add(std::vector<uint8_t> &data, uint32_t value) { for (int i = 0; i < 4; ++i) data.push_back(static_cast<uint8_t>(value >> 8 * i)); }

// The checksum of a compiled shader: MD5 (RFC 1321) of all that follows it, with the length in two places of the last block.
inline std::array<uint32_t, 4> dxbc_checksum(const std::vector<uint8_t> &data)
{
    static const int SHIFTS[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    const uint32_t bits = static_cast<uint32_t>(data.size() * 8);
    const size_t whole = data.size() & ~size_t{63}, left = data.size() - whole;
    std::vector<uint8_t> all(data.begin(), data.begin() + static_cast<ptrdiff_t>(whole));
    if (left < 56) dxbc_add(all, bits);
    all.insert(all.end(), data.begin() + static_cast<ptrdiff_t>(whole), data.end());
    all.push_back(0x80);
    while (all.size() % 64) if (left < 56 && all.size() % 64 == 60) break; else all.push_back(0);
    if (left >= 56) { dxbc_add(all, bits); all.resize(all.size() + 56); }
    dxbc_add(all, bits >> 2 | 1);
    std::array<uint32_t, 4> state = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    for (size_t block = 0; block < all.size(); block += 64) {
        auto [a, b, x, d] = state;
        for (uint32_t i = 0; i < 64; ++i) {
            uint32_t mix = i < 16 ? (b & x) | (~b & d) : i < 32 ? (d & b) | (~d & x) : i < 48 ? b ^ x ^ d : x ^ (b | ~d);
            uint32_t at = i < 16 ? i : i < 32 ? (5 * i + 1) % 16 : i < 48 ? (3 * i + 5) % 16 : 7 * i % 16;
            mix += a + static_cast<uint32_t>(std::fabs(std::sin(i + 1.0)) * 4294967296.0) + dxbc_word(all, block + 4 * at);
            int shift = SHIFTS[i / 16][i % 4];
            a = d, d = x, x = b, b += mix << shift | mix >> (32 - shift);
        }
        state = {state[0] + a, state[1] + b, state[2] + x, state[3] + d};
    }
    return state;
}

// Each part with its name and length before it. None when it is no container.
inline std::vector<std::vector<uint8_t>> dxbc_chunks(const void *shader, size_t length)
{
    std::vector<std::vector<uint8_t>> out;
    if (!shader || length < 32 || std::memcmp(shader, "DXBC", 4)) return out;
    const auto bytes = static_cast<const uint8_t *>(shader);
    const std::vector<uint8_t> all(bytes, bytes + length);
    const uint32_t count = dxbc_word(all, 28);
    for (uint32_t i = 0; i < count && 36 + 4 * uint64_t{i} <= length; ++i) {
        const uint64_t at = dxbc_word(all, 32 + 4 * i);
        if (at + 8 > length || at + 8 + dxbc_word(all, at + 4) > length) continue;
        out.emplace_back(bytes + at, bytes + at + 8 + dxbc_word(all, at + 4));
    }
    return out;
}
// What a pixel shader puts out has the number 0 in the signature, and D3DReflect gives those of D3D_NAME for it.
inline uint32_t dxbc_system_value(const char *name, uint32_t value)
{
    static const struct { const char *name; uint32_t value; } outputs[] = {{"SV_Target", 64}, {"SV_Depth", 65}, {"SV_Coverage", 66}, {"SV_DepthGreaterEqual", 67}, {"SV_DepthLessEqual", 68}};
    for (const auto &output : outputs) if (!value && !strcasecmp(name, output.name)) return output.value;
    return value;
}
inline bool dxbc_is(const std::vector<uint8_t> &chunk, const char *name) { return !std::memcmp(chunk.data(), name, 4); }
inline std::vector<uint8_t> dxbc_container(const std::vector<std::vector<uint8_t>> &chunks)
{
    uint32_t at = 32 + 4 * static_cast<uint32_t>(chunks.size()), size = at;
    for (const auto &chunk : chunks) size += static_cast<uint32_t>(chunk.size());
    std::vector<uint8_t> rest, whole = {'D', 'X', 'B', 'C'};
    dxbc_add(rest, 1), dxbc_add(rest, size), dxbc_add(rest, static_cast<uint32_t>(chunks.size()));
    for (const auto &chunk : chunks) dxbc_add(rest, at), at += static_cast<uint32_t>(chunk.size());
    for (const auto &chunk : chunks) rest.insert(rest.end(), chunk.begin(), chunk.end());
    for (uint32_t part : dxbc_checksum(rest)) dxbc_add(whole, part);
    whole.insert(whole.end(), rest.begin(), rest.end());
    return whole;
}

#endif
