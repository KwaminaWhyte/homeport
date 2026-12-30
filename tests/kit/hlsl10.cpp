// The converter's small HLSL compiler for shader models 4 and 5, checked without a window: each shader is compiled and its words are run.
#include "dxbc.h"
#include "hlsl_compile.h"
#include "shader_values10.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int failures;
using Real = std::array<float, 4>;

struct Compiled {
    std::vector<uint8_t> file;
    std::vector<uint32_t> code;
    std::string error;
    bool good = false;
    std::vector<uint8_t> part(const char *name) const
    {
        for (auto &chunk : dxbc_chunks(file.data(), file.size())) if (dxbc_is(chunk, name)) return {chunk.begin() + 8, chunk.end()};
        return {};
    }
};
static Compiled compile(const std::string &source, const char *entry, const char *profile)
{
    Compiled c;
    c.good = hlsl_compile10(source, entry, profile, c.file, c.error);
    if (!c.good) return c;
    std::vector<uint8_t> words = c.part("SHEX");
    if (words.empty()) words = c.part("SHDR");
    c.code.resize(words.size() / 4);
    std::memcpy(c.code.data(), words.data(), c.code.size() * 4);
    const std::vector<uint8_t> rest(c.file.begin() + 20, c.file.end());
    const auto sum = dxbc_checksum(rest);
    if (std::memcmp(sum.data(), c.file.data() + 4, 16)) c.good = false, c.error = "the checksum is wrong";
    return c;
}
static void wrong(const std::string &name, const std::string &what) { fprintf(stderr, "%s: %s\n", name.c_str(), what.c_str()), ++failures; }
static void invalid(const char *name, const std::string &source, const char *entry, const char *profile, const char *says = "")
{
    const Compiled c = compile(source, entry, profile);
    if (c.good) wrong(name, "compiled when it should not");
    else if (c.error.empty() || c.error.find(says) == std::string::npos) wrong(name, "another message: " + c.error);
}
static std::string replaced(std::string s, const std::string &what, const std::string &with)
{
    for (size_t at = 0; (at = s.find(what, at)) != std::string::npos; at += with.size()) s.replace(at, what.size(), with);
    return s;
}
static ShaderValues10 values()
{
    ShaderValues10 v;
    for (uint32_t i = 0; i < 4; ++i) for (uint32_t k = 0; k < 4; ++k) v.inputs[i][k] = ShaderValues10::bits(float(i + k + 1));
    v.read_only[1] = {4, std::vector<uint32_t>(16), 0};
    for (uint32_t slot = 0; slot < 4; ++slot) for (uint32_t i = 0; i < 64; ++i) {
        ShaderValues10::Four four;
        for (uint32_t k = 0; k < 4; ++k) four[k] = ShaderValues10::bits(float(100 * slot + i) + 0.25f * float(k));
        v.constants[slot].push_back(four);
    }
    return v;
}
static void compare(const std::string &name, const Compiled &c, ShaderValues10 v, const Real &right)
{
    if (!c.good) return wrong(name, c.error);
    if (!v.run(c.code)) return wrong(name, "when it runs: " + v.trouble);
    Real got;
    for (size_t i = 0; i < 4; ++i) got[i] = v.outputs.count(0) ? ShaderValues10::real(v.outputs[0][i]) : NAN;
    for (size_t i = 0; i < 4; ++i) {
        if (std::fabs(got[i] - right[i]) <= 0.0001f * std::max(1.f, std::fabs(right[i]))) continue;
        char text[200];
        snprintf(text, sizeof text, "gives %g %g %g %g and not %g %g %g %g", got[0], got[1], got[2], got[3], right[0], right[1], right[2], right[3]);
        return wrong(name, text);
    }
}
// The language of models 2 and 3 is part of that of 4 and 5: the same shaders give the same numbers.
static void does(const char *name, const char *source, Real right, const char *profile = "ps")
{
    const bool vertex = profile[0] == 'v';
    // Of models 2 and 3 alone: tex2D, texture, constants beside the entry point, and a register for each field of a struct.
    for (const char *old : {"tex2D", "texture t", "uniform float4 k : register(c7)", "uniform extern struct"}) if (std::strstr(source, old)) return;
    std::string text = replaced(replaced(source, ": COLOR", ": SV_Target"), ") : POSITION {", ") : SV_Position {");
    for (const char *model : {"_4_0", "_5_0", "_5_1"}) {
        const std::string target = std::string(vertex ? "vs" : "ps") + model;
        compare(name + (", " + target), compile(text, "main", target.c_str()), values(), right);
    }
}
#include "hlsl_language.h"

// Shaders of model 4: a and b are (1, 2, 3, 4) and (2, 3, 4, 5), n of the cbuffer c in slot 1 is (100 + n, + 1/4, + 1/2, + 3/4).
static void both(const char *name, const std::string &source, Real right, const char *kind = "ps")
{
    for (const char *model : {"_4_0", "_5_0", "_5_1"}) { const std::string target = kind + std::string(model); compare(name + (", " + target), compile(source, "main", target.c_str()), values(), right); }
}
static void five(const char *name, const std::string &source, Real right) { for (const char *target : {"ps_5_0", "ps_5_1"}) compare(name + (", " + std::string(target)), compile(source, "main", target), values(), right); }
static std::string body(const std::string &text) { return "float4 main(float4 a : A, float4 b : B) : SV_Target { " + text + " }"; }

static void numbers()
{
    both("whole numbers", body("int4 i = int4(a); uint4 u = uint4(b); return float4(i.x + i.y * i.z, i.w % 3, u.w / u.x, -i.w / 3);"), {7, 1, 2, -1});
    both("negative ones", body("int i = -(int)a.w * 2; return float4(i / 3, i % 3, i >> 1, (uint)i >> 28);"), {-2, -2, -4, 15});
    both("without a sign", body("uint u = 0xffffffffu; uint v = 3000000000; return float4(u > 5u, u / 2 == 2147483647, v % 7, v >= u);"), {1, 1, 4, 0});
    both("bits", body("uint u = (uint)a.w; return float4((u << 3) | 1, (u ^ 7) & 6, ~u + 5, 1 << 4 >> 1 | 2);"), {33, 2, 0, 10});
    both("bits in the right order", body("int i = (int)a.w; bool t = i & 4 && i | 8 == 0; return float4(i & 4 == 4, t, i & 6 | 1, 3 ^ 1 | 4);"), {0, 1, 5, 6});
    both("changes in place", body("uint u = 6; u |= 9; u &= 13; u ^= 1; u <<= 2; u >>= 1; int i = 5; i %= 3; return float4(u, i, u++, u);"), {24, 2, 24, 25});
    both("behind and before", body("int i = 1; int j = i++ + i; int k = ++i * 2; return float4(i, j, k, i--);"), {3, 3, 6, 3});
    both("asint and back", body("return float4(asint(a.x) == 0x3f800000, asfloat(0x40490fdb), asuint(-a.x) >> 31, asfloat(asuint(a.y) ^ 0x80000000));"), {1, 3.1415927f, 1, -2});
    both("a smaller type", body("min16float x = a.y; half h = a.z; uint1 u = 3; unsigned int v = 4; dword w = 5; return float4(x * h, u, v, w);"), {6, 3, 4, 5});
    both("types with < >", body("vector<float, 3> v = {1, 2, 3}; matrix<float, 2, 2> m = {1, 2, 3, 4}; vector<int, 2> i = int2(7, 8); return float4(v.z, m[1][0], i);"), {3, 3, 7, 8});
    both("typedef", "typedef float3 V; typedef int Two[2]; " + body("V v = a.xyz; Two t = {5, 6}; return float4(v, t[1]);"), {1, 2, 3, 6});
    both("a condition for each number", body("return a.xyxy > 1.5 ? b : -b;"), {-2, 3, -4, 5});
    both("true is 1", body("bool3 t = a.xyz > 1.5; return float4(t.x + t.y + t.z, t.z * 5, dot(t, 1), (float)!t.x);"), {2, 5, 2, 1});
    both("min and max of whole ones", body("int2 i = int2(-3, 2); uint2 u = uint2(4294967295u, 2); return float4(min(i.x, i.y), max(i.x, i.y), min(u.x, u.y), clamp(-7, i.x, i.y));"), {-3, 2, 2, -3});
    both("round goes to the even one", body("return round(a * 0.5);"), {0, 1, 2, 2});
    both("abs and sign of whole ones", body("int i = -(int)a.z; return float4(abs(i), sign(i), abs(-a.y), -abs(a.x));"), {3, -1, 2, -1});
    both("matrices with rows", "row_major float2x3 m : register(c4); float2x3 n : register(c8); " + body("return float4(mul(a.xy, m).xy, mul(a.xy, n).xy);"), {4 + 2 * 5.f, 4.25f + 2 * 5.25f, 8 + 2 * 8.25f, 9 + 2 * 9.25f});
    both("#pragma pack_matrix", "#pragma pack_matrix(row_major)\nfloat2x3 m : register(c4);\n" + body("return float4(m[0], m[1].x);"), {4, 4.25f, 4.5f, 5});
    five("counting bits", body("uint u = (uint)a.w + 8; return float4(countbits(u), firstbithigh(u), firstbitlow(u), reversebits(u) >> 28);"), {2, 3, 2, 3});
    five("half numbers", body("return float4(f16tof32(0x3c00), f16tof32(f32tof16(1)), rcp(a.y), mad(a.x, a.y, a.z));"), {1, 1, 0.5f, 5});
}
static void ways()
{
    const char *const pick = "float4 pick(int i) { switch (i) { case 0: return 10; case 1: case 2: { float x = i; return x; } default: break; } return 7; } ";
    both("switch", pick + body("return float4(pick(0).x, pick(a.x).x, pick(b.x).x, pick(a.w).x);"), {10, 1, 2, 7});
    both("a switch in a loop", body("float s = 0; for (int i = 0; i < 6; ++i) { switch (i) { case 1: continue; case 2: s += 10; break; case 5: return float4(s, i, 0, 0); default: s += 1; } s += 100; } return 0;"), {413, 5, 0, 0});
    both("a function that leaves early in a loop", "float f(float4 v, int n) { for (int i = 0; i < 4; ++i) { if (i == n) return v[i]; } return -1; } "
        + body("float s = 0; for (int i = 2; i < 5; ++i) s = s * 10 + f(a, i); return float4(s, f(b, 0), f(b, 9), 0);"), {339, 2, -1, 0});
    both("do with continue", body("int n = 0, s = 0; do { ++n; if (n == 2) continue; s += n; } while (n < 4); return float4(n, s, 0, 0);"), {4, 8, 0, 0});
    both("returns in ifs in ifs", "float f(float x) { float y = 1; if (x > 1) { if (x > 2) { if (x > 3) return 40; y = 3; } else return 20; } y += 5; return y; } " + body("return float4(f(a.x), f(a.y), f(a.z), f(a.w));"), {6, 20, 8, 40});
    both("an if that has a texture in it", "Texture2D t; SamplerState s; " + body("float4 c = 0; if (a.x > 5) c = t.Sample(s, a.xy); else { c.x = t.Sample(s, a.zw).y; if (a.y < 3) return float4(c.x, 1, 2, 3); } return c;"), {4, 1, 2, 3});
    both("a counter behind its loop", body("float s = 0; for (int i = 0; i < 3; ++i) s += i; for (i = 5; i < 7; ++i) s += i; return float4(s, i, 0, 0);"), {14, 7, 0, 0});
    both("discard under such an if", "Texture2D t; SamplerState s; " + body("float x = 1; if (a.x > 5) { discard; x = t.Sample(s, a.xy).x; } clip(a.x); return x;"), {1, 1, 1, 1});
    both("a loop in such an if", "Texture2D t; SamplerState s; " + body("float x = 0; if (a.x < 5) { for (int i = 0; i < 9; ++i) { if (i > 2) break; x += t.Sample(s, a.xy).x + i; } } else { while (a.x > 1) { x = 100; a.x -= 1; } } return x;"), {6, 6, 6, 6});
    both("arrays that a number picks from", "static const float2 k[3] = {float2(1, 2), float2(3, 4), float2(5, 6)}; " + body("float v[4]; for (int i = 0; i < 4; ++i) v[i] = i * i; v[(int)a.y] += 0.5; return float4(k[(int)a.x], v[(int)a.y], v[3]);"), {3, 4, 4.5f, 9});
    both("functions of a struct", "struct P { float x; float2 k; void set(float v) { x = v; add(); } void add() { k += x; } float sum(float x) { return x + k.x + k.y; } bool off() { return x < 0; } }; P make() { P p = (P)0; p.set(3); return p; } "
        + body("P p = (P)0; p.set(a.y); p.set(1); return float4(p.x, p.k.x, p.sum(100), make().sum(0) + p.off());"), {1, 3, 106, 6});
    both("an array as a parameter", "float sum(float v[3], int n) { float s = 0; for (int i = 0; i < n; ++i) s += v[i]; return s; } " + body("float v[3] = {1, 10, 100}; return float4(sum(v, 2), sum(v, 3), v[0], 0);"), {11, 111, 1, 0});
    both("a struct with an array inside", "struct S { float2 at; float k[3]; }; " + body("S s[2]; s[0].at = a.xy; s[1].at = b.xy; for (int i = 0; i < 6; ++i) s[i / 3].k[i % 3] = i; int j = (int)a.x; return float4(s[j].at, s[j].k[j], s[1 - j].k[2]);"), {2, 3, 4, 2});
}
static void things()
{
    const std::string c = "cbuffer c : register(b1) { float3 x; float y; float2 z; float3 w; float k[3]; int n; row_major float4x3 m; float4 far : packoffset(c20); bool yes; }; ";
    both("where constants lie", c + body("return float4(y, z.y, w.x, k[1]);"), {100.75f, 101.25f, 102, 104});
    both("after an array and a matrix", c + body("return float4(asfloat(n), m[3].y, far.w, m._m21);"), {105.25f, 109.25f, 120.75f, 108.25f});
    both("a constant that a number picks", c + body("float s = 0; for (int i = 0; i < 3; ++i) s += k[i]; return float4(s, k[(int)a.x], m[(int)a.y].x, yes ? 1 : 0);"), {312, 104, 108, 1});
    both("an array of structs of constants", "struct L { float3 at; float far; float2 k[2]; }; cbuffer c : register(b1) { L l[4]; }; " + body("int i = (int)a.y; return float4(l[i].far, l[i].k[1].y, l[1].at.z, l[i - 1].k[(int)a.x].x);"), {106.75f, 108.25f, 103.5f, 105});
    both("a first value with a name", "static const int N = 3; cbuffer c : register(b1) { float x = N; float2 y; }; " + body("return x;"), {100, 100, 100, 100});
    both("constants without a block", "float2 p; float3 q; float r = 5; " + body("return float4(p.y, q.x, r, 0);"), {0.25f, 1, 1.75f, 0});
    both("Sample", "Texture2D<float4> t : register(t3); SamplerState s : register(s2); " + body("return t.Sample(s, a.zw).yxww;"), {4, 6, 0.5f, 0.5f});
    both("SampleLevel in a vertex shader", "Texture3D t; sampler s; float4 main(float4 a : A) : SV_Position { return t.SampleLevel(s, a.xyz, 2); }", {1, 2, 3, 2}, "vs");
    both("SampleBias, SampleGrad", "Texture2D t; SamplerState s; " + body("return float4(t.SampleBias(s, a.xy, 1.5).wx, t.SampleGrad(s, a.xy, a.zw, b.xy).wy);"), {2, 1, 6, 2});
    both("an offset", "Texture2D t; SamplerState s; " + body("return float4(t.Sample(s, a.xy, int2(-1, 7)).xy, t.Load(int3(5, 6, 1), int2(3, -8)).xy);"), {0.75f, 3.75f, 8, -2});
    both("Load", "Texture2D<uint4> t : register(t1); Texture2DArray<float2> u; " + body("return float4(asfloat(t.Load(int3(5, 6, 2)).xw), u[uint3(7, 8, 9)]);"), {6, 2, 7, 8});
    both("SampleCmp", "Texture2D<float> t; SamplerComparisonState s; " + body("return float4(t.SampleCmp(s, a.xy, 0.25), t.SampleCmpLevelZero(s, a.xy, 0.5), 0, 0);"), {1.25f, 1.5f, 0, 0});
    both("the size of a picture", "Texture2D t; " + body("uint w, h, n; t.GetDimensions(1, w, h, n); float x, y; t.GetDimensions(x, y); return float4(w, h, n, x + y);"), {32, 16, 6, 96});
    both("the size of a parameter", "Texture2D t; float2 size(Texture2D u) { float2 s; u.GetDimensions(s.x, s.y); return s; } " + body("return size(t).xyxy;"), {64, 32, 64, 32});
    both("one number of an element", "Buffer<uint4> t : register(t1); " + body("return 0 * t[1][(uint)a.x] + 1;"), {1, 1, 1, 1});
    both("textures as parameters and in arrays", "Texture2D t[3] : register(t4); SamplerState s; float4 get(Texture2D u, SamplerState v, float2 at) { return u.Sample(v, at); } " + body("return float4(get(t[0], s, a.xy).x, get(t[2], s, a.xy).x, t[1].Sample(s, a.xy).xy);"), {5, 7, 6, 2});
    five("Gather", "Texture2D t; SamplerState s; " + body("return t.GatherGreen(s, a.xy) + t.Gather(s, a.xy).x;"), {3, 4, 5, 6});
}
static uint32_t word(const std::vector<uint8_t> &data, size_t at) { return at + 4 <= data.size() ? dxbc_word(data, at) : ~0u; }
static std::string text(const std::vector<uint8_t> &data, size_t at) { std::string s; while (at < data.size() && data[at]) s += (char)data[at++]; return s; }
// "TEXCOORD1 2.zw 3" for each value that goes in or out: its name, register, letters and system value.
static std::string signature(const std::vector<uint8_t> &data)
{
    std::string all;
    for (uint32_t i = 0; i < word(data, 0) && i < 32; ++i) {
        const size_t at = 8 + 24 * i;
        all += (i ? ", " : "") + text(data, word(data, at)) + std::to_string(word(data, at + 4)) + " " + (word(data, at + 16) == ~0u ? "-" : std::to_string(word(data, at + 16))) + ".";
        for (int k = 0; k < 4; ++k) if (data[at + 20] >> k & 1) all += "xyzw"[k];
        if (word(data, at + 8)) all += " " + std::to_string(word(data, at + 8));
        if (word(data, at + 12) != 3) all += word(data, at + 12) == 1 ? " uint" : " int";
    }
    return all;
}
static void is(const std::string &name, const std::string &got, const std::string &right) { if (got != right) wrong(name, "gives " + got + "\n    and not " + right); }
static void files()
{
    const std::string between = "struct V { float4 at : SV_Position; float3 n : NORMAL; float2 uv : TEXCOORD0; float2 uv2 : TEXCOORD1; float fog : FOG; nointerpolation float id : ID; float w[2] : W; }; ";
    const std::string vertex = between + "V main(float3 p : POSITION, float2 uv : TEXCOORD, uint i : SV_VertexID) { V v = (V)0; v.at = float4(p, 1); v.uv = uv; v.id = i; v.w[1] = 3; return v; }";
    const Compiled vs = compile(vertex, "main", "vs_4_0"), ps = compile(between + "float4 main(V v, bool front : SV_IsFrontFace, out float deep : SV_Depth) : SV_Target1 { deep = v.at.z; return front ? v.uv2.xyxy : v.w[1]; }", "main", "ps_4_0");
    if (!vs.good || !ps.good) wrong("what goes from a vertex to a pixel", vs.error + ps.error);
    const std::string way = "SV_Position0 0.xyzw 1, NORMAL0 1.xyz, TEXCOORD0 2.xy, TEXCOORD1 2.zw, FOG0 1.w, ID0 3.x, W0 4.x, W1 4.y";
    is("into a vertex shader", signature(vs.part("ISGN")), "POSITION0 0.xyz, TEXCOORD0 1.xy, SV_VertexID0 2.x 6 uint");
    is("out of a vertex shader", signature(vs.part("OSGN")), way);
    is("into a pixel shader", signature(ps.part("ISGN")), way + ", SV_IsFrontFace0 5.x 9 uint");
    is("out of a pixel shader", signature(ps.part("OSGN")), "SV_Target1 1.xyzw, SV_Depth0 -.x");
    // What D3DReflect reads
    const Compiled r = compile("cbuffer first { float4 unused; }; cbuffer second { float4x4 world; float3 tint; float k[2]; struct { int n; float2 at; } s; }; float loose = 2; Texture2D<float> t; TextureCube cube : register(t5); SamplerState s0;"
        + body("return mul(a, world) + k[1] + t.Sample(s0, a.xy) + s.n + loose + cube.Sample(s0, a.xyz);"), "main", "ps_4_0");
    if (!r.good) return wrong("reflection", r.error);
    const std::vector<uint8_t> d = r.part("RDEF");
    std::string all;
    for (uint32_t i = 0, at = word(d, 12); i < word(d, 8); ++i, at += 32) all += text(d, word(d, at)) + ":" + std::to_string(word(d, at + 4)) + "@" + std::to_string(word(d, at + 20)) + "/" + std::to_string(word(d, at + 12)) + " ";
    is("what is bound", all, "s0:3@0/0 t:2@0/4 cube:2@5/9 second:0@0/0 $Globals:0@1/0 ");
    all.clear();
    for (uint32_t i = 0, at = word(d, 4); i < word(d, 0); ++i, at += 24) {
        all += text(d, word(d, at)) + "(" + std::to_string(word(d, at + 12)) + "): ";
        for (uint32_t k = 0, v = word(d, at + 8); k < word(d, at + 4); ++k, v += 24) {
            const uint32_t type = word(d, v + 16);
            all += text(d, word(d, v)) + " " + std::to_string(word(d, v + 4)) + "+" + std::to_string(word(d, v + 8)) + (word(d, v + 12) & 2 ? "" : " unused") + " " + std::to_string(word(d, type) & 0xffff) + "/" + std::to_string(word(d, type) >> 16)
                + " " + std::to_string(word(d, type + 4) & 0xffff) + "x" + std::to_string(word(d, type + 4) >> 16) + "[" + std::to_string(word(d, type + 8) & 0xffff) + "]"
                + (word(d, v + 20) ? " = " + std::to_string(ShaderValues10::real(word(d, word(d, v + 20)))).substr(0, 3) : "") + "; ";
        }
    }
    is("constants and their types", all, "second(128): world 0+64 3/3 4x4[0]; tint 64+12 unused 1/3 1x3[0]; k 80+20 0/3 1x1[2]; s 112+12 5/0 1x3[0]; $Globals(16): loose 0+4 0/3 1x1[0] = 2.0; ");
}
// Compute shaders: what is in the buffers afterwards.
static void computes(const std::string &name, const std::string &source, ShaderValues10 v, const std::vector<uint32_t> &right, uint32_t slot = 0, const char *target = "cs_5_0")
{
    if (!std::strcmp(target, "cs_5_0")) computes(name + ", cs_5_1", source, v, right, slot, "cs_5_1");
    const Compiled c = compile(source, "main", target);
    if (!c.good) return wrong(name, c.error);
    if (!v.run(c.code)) return wrong(name, "when it runs: " + v.trouble);
    if (v.uav[slot].words == right) return;
    std::string got = "gives";
    for (uint32_t w : v.uav[slot].words) got += " " + (w > 0x30000000 && w < 0xd0000000 ? std::to_string(ShaderValues10::real(w)) : std::to_string((int)w));
    wrong(name, got);
}
static void buffers()
{
    const auto f = [](float x) { return ShaderValues10::bits(x); };
    ShaderValues10 v;
    v.special[32] = {1, 2, 3, 0}, v.special[33] = {0, 1, 0, 0}, v.special[34] = {1, 0, 3, 0}, v.special[36] = {5, 5, 5, 5};
    const std::string head = "[numthreads(4, 2, 1)] void main(uint3 id : SV_DispatchThreadID, uint3 group : SV_GroupID, uint3 at : SV_GroupThreadID, uint i : SV_GroupIndex) { ";
    v.uav[0] = {4, std::vector<uint32_t>(4), 0};
    computes("the numbers of a thread", "RWStructuredBuffer<uint> o; " + head + "o[0] = id.y; o[id.x] = group.y + 10; o[2] = at.z; o[at.z] = i; }", v, {2, 11, 3, 5});
    v.uav[0] = {24, std::vector<uint32_t>(12), 0};
    v.read_only[2] = {24, {f(1), f(2), f(3), 4, f(5), f(6), f(7), f(8), f(9), 10, f(11), f(12)}, 0};
    computes("a buffer of structs", "struct P { float3 at; int n; float2 v; }; StructuredBuffer<P> p : register(t2); RWStructuredBuffer<P> o : register(u0); "
        + head + "P q = p[id.x]; q.at.y += p[0].v.x; q.n *= 2; o[1] = q; o[0].n = -1; o[0].v[id.x] = q.at.z; o[1].n++; }", v, {0, 0, 0, ~0u, 0, f(9), f(7), f(13), f(9), 21, f(11), f(12)});
    v.uav[0] = {4, std::vector<uint32_t>(8), 0}, v.read_only[0] = {4, {1, 2, 3, 4, 5, 6}, 0};
    computes("a buffer of bytes", "ByteAddressBuffer b; RWByteAddressBuffer o; " + head + "uint n; b.GetDimensions(n); o.Store(0, n); o.Store3(4 * id.x, b.Load3(8)); o.Store2(24, asuint(float2(1, id.x))); uint before; o.InterlockedAdd(4, 7, before); o.Store(16, before); }", v, {6, 10, 4, 5, 3, 0, f(1), f(1)});
    v.uav[0] = {4, {5, 5, 5, 5, 0, 0, 0, 0}, 0};
    computes("in one step", "RWStructuredBuffer<int> o; groupshared int g[4]; " + head + "InterlockedMin(o[0], -3); InterlockedOr(o[1], 8); int was; InterlockedExchange(o[2], 9, was); o[4] = was; InterlockedCompareExchange(o[3], 5, 6, was); o[5] = was + o[3];"
        "g[i - 3] = 40; InterlockedAdd(g[2], 2, was); GroupMemoryBarrierWithGroupSync(); o[6] = g[2]; o[7] = was; }", v, {~0u - 2, 13, 9, 6, 5, 11, 42, 40});
    v.uav[0] = {16, std::vector<uint32_t>(8), 0};
    computes("a buffer with a format", "RWBuffer<float2> o; " + head + "o[id.x] = float2(3, 4); o[0].y = 5; }", v, {0, f(5), f(5), f(5), f(3), f(4), f(4), f(4)}); // the card leaves out the last two
    v.uav[0] = {8, std::vector<uint32_t>(6), 1};
    computes("adding to the end of a buffer", "AppendStructuredBuffer<uint2> o; " + head + "o.Append(uint2(1, 2)); o.Append(id.yz); }", v, {0, 0, 1, 2, 2, 3});
    v.uav[0] = {4, std::vector<uint32_t>(2), 0};
    computes("shared structs", "struct S { float2 k; uint n; }; groupshared S g[8]; groupshared float one; RWStructuredBuffer<float> o; " + head + "g[i].k = float2(1, 2); g[i].n = 3; one = 4; S s = g[id.x + 4]; o[0] = s.k.y + s.n; o[1] = one + g[i].k[id.x]; }", v, {f(5), f(6)});
    v.uav[0] = {16, {f(1), f(2), f(3), 0, f(5), f(6), f(7), 0}, 0};
    computes("a function of a struct in a buffer", "struct P { float3 at; uint n; void up(float by) { at.y += by; n++; } }; RWStructuredBuffer<P> o; " + head + "o[id.x].up(0.5); if (o[0].at.x == 1) o[0].up(1); }", v, {f(1), f(3), f(3), 1, f(5), f(6.5f), f(7), 1});
    v.uav[0] = {4, std::vector<uint32_t>(2), 0};
    computes("a function that writes to a buffer", "RWStructuredBuffer<float> o; void put(uint i, float x) { if (i > 1) return; o[i] = x; } " + head + "for (uint k = 0; k < 9; ++k) put(k, k + 1); }", v, {f(1), f(2)});
    const Compiled c = compile("RWTexture2D<float4> o; StructuredBuffer<float4> s; " + head + "o[id.xy] = s[0]; }", "main", "cs_5_0");
    if (!c.good) return wrong("a picture that is written to", c.error);
    const std::vector<uint8_t> d = c.part("RDEF");
    std::string all;
    for (uint32_t i = 0, at = word(d, 12); i < word(d, 8); ++i, at += 32) all += text(d, word(d, at)) + ":" + std::to_string(word(d, at + 4)) + "@" + std::to_string(word(d, at + 20)) + "/" + std::to_string(word(d, at + 12)) + "/" + std::to_string(int(word(d, at + 16))) + " ";
    is("what a compute shader is bound to", all, "s:5@0/1/16 o:4@0/4/-1 ");
}
// Model 5.1: spaces of registers, and arrays that a number picks from. The slot of register r in space s is r + 100 * s.
static void spaces()
{
    const auto f = [](float x) { return ShaderValues10::bits(x); };
    const auto one = [](const char *name, const std::string &source, Real right, ShaderValues10 v = values()) { compare(name, compile(source, "main", "ps_5_1"), v, right); };
    const std::string pictures = "Texture2D t : register(t0, space1); Texture2D u[4] : register(t2, space1); Texture2D many[] : register(t0, space2); SamplerState s : register(s0, space1); SamplerState heap[2048] : register(s0); ";
    one("textures of two spaces", pictures + body("return float4(t.Sample(s, a.xy).x, u[2].Sample(s, a.xy).x, many[7].Sample(heap[9], a.xy).x, 0);"), {101, 105, 208, 0});
    one("one that a number picks", pictures + body("int i = (int)a.y; return float4(u[i].Sample(heap[i * 3], a.xy).x, u[i + 1].Load(int3(1, 0, 0)).x, many[i * i].Sample(s, a.xy).x, 0);"), {105, 106, 205, 0});
    one("a pick stays when its number changes", pictures + "static int n = 1; float late(Texture2D x) { n += 2; return x.Load(int3(0, 0, 0)).x; } float early(Texture2D x, int i) { i = 0; for (int k = 0; k < 2; ++k) ++i; return x.Load(int3(0, 0, 0)).x + i; } "
        + body("n = (int)a.x; float x = late(u[n]); int i = (int)a.y; float y = early(u[i], i); return float4(x, n, y, u[i].Load(int3(0, 0, 0)).x);"), {103, 3, 106, 104});
    one("a sampler with a name of its own", pictures + "StructuredBuffer<uint> which : register(t1, space0); static const SamplerState mine = heap[which[1]]; float4 get(Texture2D x, SamplerState y) { return x.Sample(y, float2(0, 0)); } " + body("return t.Sample(mine, a.xy).xyww + get(u[(uint)a.x], mine).xyww;"), {204, 2, 1, 1});
    ShaderValues10 v = values();
    for (uint32_t i = 100; i < 104; ++i) v.constants[i] = std::vector<ShaderValues10::Four>(2, {f((float)i), f(1), f(2), f((float)i * 2)});
    const std::string blocks = "struct K { float4 x; float y[1]; float2 z; }; ConstantBuffer<K> k : register(b0, space1); ConstantBuffer<K> more[3] : register(b1, space1); cbuffer old : register(b2) { float4 q; }; ";
    one("ConstantBuffer<>", blocks + body("K c = k; return float4(k.x.x, c.x.w, more[1].x.x, q.x);"), {100, 200, 102, 200}, v);
    one("constant buffers that a number picks", blocks + body("uint i = (uint)a.y; K c = more[i - 1]; return float4(more[i].x.x, more[i].x[i + 1], c.x.w, more[NonUniformResourceIndex(i)].x.x);"), {103, 206, 204, 103}, v);
    ShaderValues10 w;
    w.special[32] = {1, 2, 3, 0};
    w.uav[100] = {4, std::vector<uint32_t>(4), 0}, w.uav[201] = {4, std::vector<uint32_t>(4), 0}, w.read_only[302] = {8, {1, 2, 3, 4}, 0};
    const std::string head = "[numthreads(1, 1, 1)] void main(uint3 id : SV_DispatchThreadID) { ";
    computes("buffers of several spaces", "RWStructuredBuffer<uint> o : register(u0, space1); RWByteAddressBuffer b[2] : register(u0, space2); StructuredBuffer<uint2> in_[3] : register(t0, space3); "
        + head + "b[id.x].Store(4, 7); b[NonUniformResourceIndex(id.x)].InterlockedAdd(4, 2); o[id.y] = b[id.x].Load(4) + in_[id.y][id.x].y; o[3] = in_[2][0].x; }", w, {0, 0, 13, 1}, 100, "cs_5_1");
    // What the threads beside this one may have another number for says so in the words
    for (const bool says : {false, true}) {
        const Compiled c = compile(replaced(pictures + body("uint i = N((uint)a.x); return u[i + 1].Sample(heap[i], a.xy);"), "N(", says ? "NonUniformResourceIndex(" : "("), "main", "ps_5_1");
        ShaderValues10 run = values();
        if (!c.good || !run.run(c.code)) wrong("NonUniformResourceIndex", c.error + run.trouble);
        is("NonUniformResourceIndex", std::to_string(run.uneven), says ? "2" : "0");
    }
    // What D3DReflect reads: name, kind @ register + how many, space and id
    const Compiled r = compile(pictures + blocks + "Texture2D free; Texture2D free_too : register(space1); " + body("return t.Sample(s, a.xy) + u[(int)a.x].Sample(s, a.xy) + many[1].Sample(heap[1], a.xy) + k.x + more[1].x + q + free.Load(int3(0, 0, 0)) + free_too.Load(int3(0, 0, 0));"), "main", "ps_5_1");
    if (!r.good) return wrong("reflection of model 5.1", r.error);
    const std::vector<uint8_t> d = r.part("RDEF");
    std::string all;
    for (uint32_t i = 0, at = word(d, 12); i < word(d, 8); ++i, at += 40)
        all += text(d, word(d, at)) + ":" + std::to_string(word(d, at + 4)) + "@" + std::to_string(word(d, at + 20)) + "+" + std::to_string(word(d, at + 24)) + "/" + std::to_string(word(d, at + 32)) + "/" + std::to_string(word(d, at + 36)) + " ";
    is("what is bound in model 5.1", all, "s:3@0+1/1/0 heap:3@0+2048/0/1 t:2@0+1/1/0 u:2@2+4/1/1 many:2@0+0/2/2 free:2@0+1/0/3 free_too:2@1+1/1/4 k:0@0+1/1/0 more:0@1+3/1/1 old:0@2+1/0/2 ");
    is("its version", std::to_string(word(d, 16) & 0xffff) + " " + std::to_string(word(d, 40)), "1281 40");
    for (const char *target : {"ps_4_0", "ps_5_0"}) {
        invalid("a space", "Texture2D t : register(t0, space1); " + body("return t.Load(0);"), "main", target, "5.1");
        invalid("a space of constants", "cbuffer c : register(b0, space2) { float x; }; " + body("return x;"), "main", target, "5.1");
        invalid("ConstantBuffer<>", "struct K { float x; }; ConstantBuffer<K> k; " + body("return k.x;"), "main", target, "5.1");
        invalid("an array without a size", "Texture2D t[]; " + body("return t[0].Load(0);"), "main", target, "5.1");
        invalid("a texture that a number picks", "Texture2D t[2]; " + body("return t[(int)a.x].Load(0);"), "main", target, "5.1");
        invalid("NonUniformResourceIndex", body("return NonUniformResourceIndex(1);"), "main", target, "5.1");
    }
    invalid("a register outside of an array", "Texture2D t[2]; " + body("return t[2].Load(0);"), "main", "ps_5_1", "index of 2");
    invalid("a constant buffer outside of an array", "struct K { float x; }; ConstantBuffer<K> k[2]; " + body("return k[2].x;"), "main", "ps_5_1", "index of 2");
    invalid("all constant buffers at once", "struct K { float x; }; ConstantBuffer<K> k[2]; " + body("K c[2] = k; return c[1].x;"), "main", "ps_5_1", "one of them");
    invalid("a register space with another name", "Texture2D t : register(t0, place1); " + body("return t.Load(0);"), "main", "ps_5_1", "place1");
    invalid("a constant buffer that is written to", "struct K { float x; }; ConstantBuffer<K> k; " + body("k.x = 1; return 0;"), "main", "ps_5_1", "only be read");
}
static void refusals()
{
    invalid("a geometry shader", "[maxvertexcount(3)] void main() {}", "main", "gs_4_0", "gs_4_0");
    invalid("an unknown name", body("\n return q;"), "main", "ps_4_0", "line 2: the name q");
    invalid("a mistake in a file that is read too", "#define Q 1\n#line 1\n#line 1 \"inside.h\"\nfloat f(float x) {\n return y; }\n#line 3 \"\"\n" + body("return f(1);"), "main", "ps_4_0", "inside.h, line 2: the name y");
    invalid("a mistake behind it", "#line 1 \"inside.h\"\n\n#line 3 \"\"\n" + body("return y;"), "main", "ps_4_0", "line 3: the name y");
    invalid("a function of model 5", body("return countbits(3);"), "main", "ps_4_0", "model 5");
    invalid("Sample in a vertex shader", "Texture2D t; SamplerState s; float4 main() : SV_Position { return t.Sample(s, 0); }", "main", "vs_4_0", "SampleLevel");
    invalid("no semantic", "float4 main(float4 a) : SV_Target { return a; }", "main", "ps_4_0", "semantic");
    invalid("no such semantic", "float4 main(float4 a : SV_Foo) : SV_Target { return a; }", "main", "ps_4_0", "SV_Foo");
    invalid("double", body("double d = 1; return d;"), "main", "ps_5_0", "double");
    invalid("a cbuffer that is written to", "cbuffer c { float x; }; " + body("x = 1; return x;"), "main", "ps_4_0", "only be read");
    invalid("no entry point", body("return 1;"), "other", "ps_4_0", "other");
    invalid("an unknown target", body("return 1;"), "main", "ps_6_0", "ps_6_0");
    invalid("no numthreads", "void main() {}", "main", "cs_5_0", "numthreads");
}

int main()
{
    language();
    numbers();
    ways();
    things();
    files();
    buffers();
    spaces();
    refusals();
    if (failures) fprintf(stderr, "%d failure(s)\n", failures);
    return failures != 0;
}
