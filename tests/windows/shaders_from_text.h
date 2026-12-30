// Shaders of models 4 and 5 that D3DCompile makes from their text, drawn and computed with: the same checks for a 32-bit and a 64-bit
// program. Whoever includes this has a device, a context, call and the structures of Direct3D 11, and declares D3DCompile.
#pragma once
namespace from_text {

using Size = decltype(sizeof 0);
static void *buffer(BufferDesc desc, const void *data)
{
    const Initial initial = {data, 0, 0};
    void *made = nullptr;
    call<3>(device, &desc, data ? &initial : nullptr, &made);
    return made;
}
template <Size N> static void *compiled(const char (&text)[N], const char *target, u32 flags = 0)
{
    void *code = nullptr, *errors = nullptr;
    const bool good = D3DCompile(text, (Size)(N - 1), nullptr, nullptr, nullptr, "main", target, flags, 0, &code, &errors) == 0 && code && !errors;
    say(target, good);
    return good ? code : nullptr;
}
static void *bytes(void *blob) { return call<3, void *>(blob); }
static Size length(void *blob) { return call<4, Size>(blob); }
static bool near_to(float a, float b) { const float d = a - b; return d < 0.001f && d > -0.001f; }

// Values that go from corners to pixels, a texture, conditions and whole numbers: each pixel is worked out here as well.
static const char vertex_text[] = "cbuffer Place : register(b1) { float2 move; float4x4 turn; }\n"
    "struct V { float4 at : SV_Position; float2 uv : TEXCOORD0; nointerpolation uint id : ID; float fade : TEXCOORD1; float3 tint : COLOR0; };\n"
    "V main(float4 p : POSITION, uint i : SV_VertexID) { V v; v.at = mul(turn, p); v.at.xy += move; v.uv = float2(p.x, -p.y) * 0.5 + 0.5; v.id = 7 + 0 * i; v.fade = v.uv.y; v.tint = float3(v.uv, 1); return v; }";
static const char pixel_text[] = "struct V { float4 at : SV_Position; float2 uv : TEXCOORD0; nointerpolation uint id : ID; float fade : TEXCOORD1; float3 tint : COLOR0; };\n"
    "Texture2D pictures[2] : register(t2); SamplerState s : register(s1);\n"
    "float shade(uint2 at) { switch (at.y % 4) { case 0: return 1; case 1: case 2: if (at.x & 1) return 0.5; break; default: return 0; } return 0.25; }\n"
    "float4 main(V v) : SV_Target { const uint2 at = (uint2)v.at.xy; float4 c; if (at.x < 16) { c = pictures[1].Sample(s, v.uv); c.b = v.id == 7; } else c = float4(v.tint.xy, v.fade, 0); c.a = shade(at); return c; }";
static void drawn()
{
    void *vertex_code = compiled(vertex_text, "vs_4_0"), *pixel_code = compiled(pixel_text, "ps_5_0");
    if (!vertex_code || !pixel_code) return;
    void *vertex = nullptr, *shader = nullptr, *layout = nullptr, *picture = nullptr, *view = nullptr, *reading = nullptr, *texture = nullptr, *seen = nullptr, *sampler = nullptr;
    const Element element = {"POSITION", 0, 2, 0, 0, 0, 0};
    say("from text: shaders", call<11>(device, &element, 1u, bytes(vertex_code), length(vertex_code), &layout) == 0 && call<12>(device, bytes(vertex_code), length(vertex_code), (void *)nullptr, &vertex) == 0
        && call<15>(device, bytes(pixel_code), length(pixel_code), (void *)nullptr, &shader) == 0);
    TextureDesc desc = {32, 32, 1, 1, 28, 1, 0, 0, 0x20, 0, 0};
    call<5>(device, &desc, (void *)nullptr, &picture), call<9>(device, picture, (void *)nullptr, &view);
    desc.usage = 3, desc.bind = 0, desc.cpu = 0x20000;
    call<5>(device, &desc, (void *)nullptr, &reading);
    static const u32 texels[4] = {0xff000040, 0xff000080, 0xff0000c0, 0xff0080ff}; // red 0.25, 0.5 above 0.75 and an orange
    const Initial initial = {texels, 8, 0};
    desc = {2, 2, 1, 1, 28, 1, 0, 0, 8, 0, 0};
    call<5>(device, &desc, &initial, &texture), call<7>(device, texture, (void *)nullptr, &seen);
    struct { u32 filter, u, v, w; float more; u32 most, compares; float border[4], low, high; } near_one = {0, 3, 3, 3, 0, 1, 1, {}, 0, 100};
    call<23>(device, &near_one, &sampler);
    // Half as large, turned back by the shader; the matrix lies column after column.
    static const float corners[3][4] = {{-1, -1, 0, 1}, {-1, 3, 0, 1}, {3, -1, 0, 1}}, place[20] = {0.5f, -0.25f, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -0.5f, 0.25f, 0.5f, 1};
    void *vertices = buffer({sizeof corners, 0, 1, 0, 0, 0}, corners), *constants = buffer({sizeof place, 0, 4, 0, 0, 0}, place);
    const Viewport all = {0, 0, 32, 32, 0, 1};
    const u32 stride = 16, offset = 0;
    static const float black[4] = {0, 0, 0, 1};
    call<44, void>(context, 1u, &all), call<33, void>(context, 1u, &view, (void *)nullptr), call<50, void>(context, view, black);
    call<17, void>(context, layout), call<18, void>(context, 0u, 1u, &vertices, &stride, &offset), call<24, void>(context, 4u);
    call<11, void>(context, vertex, (void *)nullptr, 0u), call<9, void>(context, shader, (void *)nullptr, 0u);
    call<7, void>(context, 1u, 1u, &constants), call<8, void>(context, 3u, 1u, &seen), call<10, void>(context, 1u, 1u, &sampler);
    call<13, void>(context, 3u, 0u);
    call<47, void>(context, reading, picture);
    Mapped m = {};
    call<14>(context, reading, 0u, 1u, 0u, &m);
    u32 wrong = 0;
    for (u32 y = 0; m.data && y < 32; ++y) for (u32 x = 0; x < 32; ++x) {
        const float u = (x + 0.5f) / 32, v = (y + 0.5f) / 32;
        const u32 texel = texels[(y >= 16) * 2 + (x >= 16)]; // the left half alone
        const float dark = y % 4 == 0 ? 1 : y % 4 == 3 ? 0 : x & 1 ? 0.5f : 0.25f;
        const float right[4] = {x < 16 ? (texel & 255) / 255.f : u, x < 16 ? (texel >> 8 & 255) / 255.f : v, x < 16 ? 1 : v, dark};
        for (u32 i = 0; i < 4; ++i) { const float d = m.data[y * m.row + 4 * x + i] / 255.f - right[i]; wrong += d > 0.005f || d < -0.005f; }
    }
    say("from text: every pixel is right", m.data && !wrong);
    if (wrong) say_number("wrong numbers: ", wrong);
    call<15, void>(context, reading, 0u);
    void *none = nullptr;
    call<8, void>(context, 3u, 1u, &none);
    void *const objects[] = {vertex_code, pixel_code, vertex, shader, layout, picture, view, reading, texture, seen, sampler, vertices, constants};
    for (void *object : objects) if (object) release(object);
}

static const char compute_text[] = "cbuffer Numbers { float3 x; float y; row_major float2x3 m; int n; float k[3]; };\n"
    "struct Item { float3 at; int n; int doubled() { return n * 2; } }; StructuredBuffer<Item> items; RWStructuredBuffer<float> o; groupshared uint total; groupshared float mine[4];\n"
    "float fold(float v, int way) { switch (way) { case 0: return v + 1; case 1: case 2: v *= 2; break; default: return -1; } return v; }\n"
    "[numthreads(4, 1, 1)] void main(uint3 id : SV_DispatchThreadID, uint i : SV_GroupIndex)\n{\n"
    "if (i == 0) total = 0; mine[i] = items[i].at.y * y; GroupMemoryBarrierWithGroupSync(); InterlockedAdd(total, items[i].n); GroupMemoryBarrierWithGroupSync();\n"
    "o[i] = mine[3 - i]; o[4 + i] = fold(id.x + 0.5, i); o[8 + i] = total + items[i].doubled();\n"
    "int a = items[i].n - 5; o[12 + i] = a / 3 * 10 + a % 3;\n"
    "float s = 0; for (uint j = 0; j < 8; ++j) { if (j == i) continue; if (j > 4) break; s += j; } o[16 + i] = s;\n"
    "float v[4]; for (j = 0; j < 4; ++j) v[j] = j * j; o[20 + i] = v[(i + 1) % 4];\n"
    "o[24 + i] = k[i % 3] + x[i % 3]; o[28 + i] = mul(m, float3(1, 2, 3))[i % 2] + asfloat(asuint(1.0f) + (i << 23));\n"
    "o[32 + i] = countbits(i) * 10 + firstbithigh(i + 8); o[36 + i] = length(float2(3, 4) * i) + atan2(-1, i) + pow(i, 2) + fmod(-5.5, 3) + saturate(i * 0.4);\n}";
static void computed()
{
    void *code = compiled(compute_text, "cs_5_0"), *shader = nullptr, *seen = nullptr, *view = nullptr, *none = nullptr;
    if (!code) return;
    say("from text: a compute shader", call<18>(device, bytes(code), length(code), (void *)nullptr, &shader) == 0 && shader);
    static const struct { float at[3]; int n; } items[4] = {{{0, 1, 2}, 1}, {{1, 2, 3}, 9}, {{2, 3, 4}, 12}, {{3, 4, 5}, -3}};
    static const float numbers[24] = {10, 20, 30, 2, 1, 2, 3, 0, 4, 5, 6, 0, 0.5f, 0, 0, 0, 1.5f, 0, 0, 0, 2.5f};
    void *constants = buffer({sizeof numbers, 0, 4, 0, 0, 0}, numbers), *from = buffer({sizeof items, 0, 8, 0, 0x40, 16}, items);
    void *out = buffer({160, 0, 0x80, 0, 0x40, 4}, nullptr), *reading = buffer({160, 3, 0, 0x20000, 0, 0}, nullptr);
    call<7>(device, from, (void *)nullptr, &seen), call<8>(device, out, (void *)nullptr, &view);
    call<69, void>(context, shader, (void *)nullptr, 0u), call<67, void>(context, 0u, 1u, &seen), call<68, void>(context, 0u, 1u, &view, (u32 *)nullptr), call<71, void>(context, 0u, 1u, &constants);
    call<41, void>(context, 1u, 1u, 1u);
    call<68, void>(context, 0u, 1u, &none, (u32 *)nullptr), call<67, void>(context, 0u, 1u, &none);
    call<47, void>(context, reading, out);
    static const float right[40] = {8, 6, 4, 2, 1.5f, 3, 5, -1, 21, 37, 43, 13, -11, 11, 21, -22, 10, 9, 8, 7, 1, 4, 9, 0, 10.5f, 21.5f, 32.5f, 10.5f, 15, 34, 18, 40, 3, 13, 13, 23,
        -1.5707963f - 2.5f, 5 - 0.7853982f + 1 - 2.5f + 0.4f, 10 - 0.4636476f + 4 - 2.5f + 0.8f, 15 - 0.3217506f + 9 - 2.5f + 1};
    Mapped m = {};
    call<14>(context, reading, 0u, 1u, 0u, &m);
    for (u32 i = 0; i < 40; ++i) {
        if (m.data && near_to(((const float *)m.data)[i], right[i])) continue;
        say_number("this one is wrong: ", i), say("from text: numbers computed", false);
    }
    say("from text: forty numbers computed", m.data != nullptr);
    call<15, void>(context, reading, 0u);
    void *const objects[] = {code, shader, seen, view, constants, from, out, reading};
    for (void *object : objects) if (object) release(object);
}
static void check() { drawn(), computed(); }

} // namespace from_text
