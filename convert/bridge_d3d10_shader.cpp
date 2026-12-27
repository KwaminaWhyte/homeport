// What d3d10.dll has around shaders: blobs, signatures and profiles. There is no compiler for shader model 4 here, and
// D3D10CompileShader says so. Reflection is in bridge_d3d11_reflect.cpp.
#include "bridge_d3d11.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

void bridge_D3D10CreateBlob(Cpu *c)
{
    uint32_t out = argument(c, 1);
    if (out) M32(out) = bridge_blob(nullptr, argument(c, 0));
    finish(c, static_cast<uint32_t>(out ? S_OK : E_INVALIDARG), 2);
}

// (source, bytes, file, defines, include, entry, profile, flags, shader, errors)
void bridge_D3D10CompileShader(Cpu *c)
{
    std::string profile = argument(c, 6) ? pointer<const char>(argument(c, 6)) : "no profile";
    std::string text = "error: there is no HLSL compiler for " + profile + " here; only shaders that are already compiled can be used\n";
    if (argument(c, 8)) M32(argument(c, 8)) = 0;
    if (argument(c, 9)) M32(argument(c, 9)) = bridge_blob(text.c_str(), static_cast<uint32_t>(text.size() + 1));
    std::fprintf(stderr, "D3D10CompileShader: %s", text.c_str());
    finish(c, static_cast<uint32_t>(E_FAIL), 10);
}

// (shader, bytes, colour, comments, text)
void bridge_D3D10DisassembleShader(Cpu *c)
{
    if (argument(c, 4)) M32(argument(c, 4)) = 0;
    std::fprintf(stderr, "D3D10DisassembleShader: there is no disassembler here\n");
    finish(c, static_cast<uint32_t>(E_NOTIMPL), 5);
}

// The best profile of a device: 4.1 from feature level 10.1 on.
void profile_of(Cpu *c, const char *name_4_0, const char *name_4_1)
{
    void *device = native_object(argument(c, 0));
    uint32_t level = device ? vtable_slot<uint32_t (STDMETHODCALLTYPE *)(void *)>(device, 100)(device) : 0;
    static std::array<uint32_t, 6> texts; // one for each name, kept: the program does not free them
    const char *name = level >= 0xa100 ? name_4_1 : name_4_0;
    uint32_t &text = texts[(name[0] == 'v' ? 0 : name[0] == 'g' ? 2 : 4) + (level >= 0xa100)];
    if (!text && (text = guest_alloc(7))) memcpy(&M8(text), name, 7);
    finish(c, device ? text : 0, 1);
}
void bridge_D3D10GetVertexShaderProfile(Cpu *c) { profile_of(c, "vs_4_0", "vs_4_1"); }
void bridge_D3D10GetGeometryShaderProfile(Cpu *c) { profile_of(c, "gs_4_0", "gs_4_1"); }
void bridge_D3D10GetPixelShaderProfile(Cpu *c) { profile_of(c, "ps_4_0", "ps_4_1"); }

// -- Signatures ---------------------------------------------------------------

uint32_t word(const std::vector<uint8_t> &data, size_t at) { uint32_t value; memcpy(&value, data.data() + at, 4); return value; }
void add(std::vector<uint8_t> &data, uint32_t value) { for (int i = 0; i < 4; ++i) data.push_back(static_cast<uint8_t>(value >> 8 * i)); }

// The checksum of a compiled shader: MD5 (RFC 1321) of all that follows it, with the length in two places of the last block.
std::array<uint32_t, 4> checksum(const std::vector<uint8_t> &data)
{
    static const int SHIFTS[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    const uint32_t bits = static_cast<uint32_t>(data.size() * 8);
    const size_t whole = data.size() & ~size_t{63}, left = data.size() - whole;
    std::vector<uint8_t> all(data.begin(), data.begin() + static_cast<ptrdiff_t>(whole));
    if (left < 56) add(all, bits);
    all.insert(all.end(), data.begin() + static_cast<ptrdiff_t>(whole), data.end());
    all.push_back(0x80);
    while (all.size() % 64) if (left < 56 && all.size() % 64 == 60) break; else all.push_back(0);
    if (left >= 56) { add(all, bits); all.resize(all.size() + 56); }
    add(all, bits >> 2 | 1);
    std::array<uint32_t, 4> state = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    for (size_t block = 0; block < all.size(); block += 64) {
        auto [a, b, x, d] = state;
        for (uint32_t i = 0; i < 64; ++i) {
            uint32_t mix = i < 16 ? (b & x) | (~b & d) : i < 32 ? (d & b) | (~d & x) : i < 48 ? b ^ x ^ d : x ^ (b | ~d);
            uint32_t at = i < 16 ? i : i < 32 ? (5 * i + 1) % 16 : i < 48 ? (3 * i + 5) % 16 : 7 * i % 16;
            mix += a + static_cast<uint32_t>(std::fabs(std::sin(i + 1.0)) * 4294967296.0) + word(all, block + 4 * at);
            int shift = SHIFTS[i / 16][i % 4];
            a = d, d = x, x = b, b += mix << shift | mix >> (32 - shift);
        }
        state = {state[0] + a, state[1] + b, state[2] + x, state[3] + d};
    }
    return state;
}

// A container with only the signatures of a shader, which is all CreateInputLayout looks at.
void signature_blob(Cpu *c, bool input, bool output)
{
    uint32_t from = argument(c, 0), length = argument(c, 1), out = argument(c, 2);
    if (out) M32(out) = 0;
    std::vector<uint8_t> shader;
    if (from && length >= 32) shader.assign(&M8(from), &M8(from) + length);
    std::vector<std::vector<uint8_t>> kept;
    const uint32_t chunks = !shader.empty() && !memcmp(shader.data(), "DXBC", 4) ? word(shader, 28) : 0;
    for (uint32_t i = 0; i < chunks && 36 + 4 * uint64_t{i} <= shader.size(); ++i) {
        const uint64_t at = word(shader, 32 + 4 * i);
        if (at + 8 > shader.size() || at + 8 + word(shader, at + 4) > shader.size()) continue;
        const char *name = reinterpret_cast<const char *>(shader.data() + at);
        if ((input && !memcmp(name, "ISGN", 4)) || (output && (!memcmp(name, "OSGN", 4) || !memcmp(name, "OSG5", 4))))
            kept.emplace_back(shader.begin() + static_cast<ptrdiff_t>(at), shader.begin() + static_cast<ptrdiff_t>(at + 8 + word(shader, at + 4)));
    }
    if (kept.size() != size_t{input} + size_t{output} || !out) {
        finish(c, static_cast<uint32_t>(!out || !chunks ? E_INVALIDARG : E_FAIL), 3);
        return;
    }
    uint32_t at = 32 + 4 * static_cast<uint32_t>(kept.size()), size = at;
    for (const auto &chunk : kept) size += static_cast<uint32_t>(chunk.size());
    std::vector<uint8_t> rest, whole = {'D', 'X', 'B', 'C'};
    add(rest, 1), add(rest, size), add(rest, static_cast<uint32_t>(kept.size()));
    for (const auto &chunk : kept) add(rest, at), at += static_cast<uint32_t>(chunk.size());
    for (const auto &chunk : kept) rest.insert(rest.end(), chunk.begin(), chunk.end());
    for (uint32_t part : checksum(rest)) add(whole, part);
    whole.insert(whole.end(), rest.begin(), rest.end());
    M32(out) = bridge_blob(whole.data(), static_cast<uint32_t>(whole.size()));
    finish(c, 0, 3);
}
void bridge_D3D10GetInputSignatureBlob(Cpu *c) { signature_blob(c, true, false); }
void bridge_D3D10GetOutputSignatureBlob(Cpu *c) { signature_blob(c, false, true); }
void bridge_D3D10GetInputAndOutputSignatureBlob(Cpu *c) { signature_blob(c, true, true); }

} // anonymous namespace

BRIDGE_TABLE(guest_bridge_d3d10_shader) {
    {"D3D10CreateBlob", bridge_D3D10CreateBlob},
    {"D3D10CompileShader", bridge_D3D10CompileShader},
    {"D3D10DisassembleShader", bridge_D3D10DisassembleShader},
    {"D3D10GetVertexShaderProfile", bridge_D3D10GetVertexShaderProfile},
    {"D3D10GetGeometryShaderProfile", bridge_D3D10GetGeometryShaderProfile},
    {"D3D10GetPixelShaderProfile", bridge_D3D10GetPixelShaderProfile},
    {"D3D10GetInputSignatureBlob", bridge_D3D10GetInputSignatureBlob},
    {"D3D10GetOutputSignatureBlob", bridge_D3D10GetOutputSignatureBlob},
    {"D3D10GetInputAndOutputSignatureBlob", bridge_D3D10GetInputAndOutputSignatureBlob},
    {nullptr, nullptr}
};
