// The converter's small HLSL compiler, checked without a window.
#include "hlsl_compile.h"
#include "shader_values.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int failures;

static bool compile(const char *source, const char *entry, const char *profile, std::vector<uint32_t> &code, std::string &error)
{
    code.clear();
    error.clear();
    return hlsl_compile(source, strlen(source), entry, profile, code, error);
}

static void valid(const char *name, const char *source, const char *entry, const char *profile, uint32_t version)
{
    std::vector<uint32_t> code;
    std::string error;
    bool ok = compile(source, entry, profile, code, error);
    if (!ok) { fprintf(stderr, "%s: %s\n", name, error.c_str()); ++failures; return; }
    if (code.size() < 3 || code.front() != version || code.back() != 0x0000ffffu) {
        fprintf(stderr, "%s: bad shader bytes (%zu dwords, first %08x, last %08x)\n",
            name, code.size(), code.empty() ? 0u : code.front(), code.empty() ? 0u : code.back());
        ++failures;
    }
    if (!error.empty()) { fprintf(stderr, "%s: left an error: %s\n", name, error.c_str()); ++failures; }
}

static void invalid(const char *name, const char *source, const char *entry, const char *profile)
{
    std::vector<uint32_t> code;
    std::string error;
    if (compile(source, entry, profile, code, error)) { fprintf(stderr, "%s: compiled when it should not\n", name); ++failures; }
    if (error.empty()) { fprintf(stderr, "%s: no error message\n", name); ++failures; }
}

// The registers of a pixel shader of model 2 have their numbers from the semantics: TEXCOORD3 is t3, COLOR1 is v1.
static void inputs(const char *name, const char *source, std::vector<uint32_t> declared, uint32_t read)
{
    std::vector<uint32_t> code, found;
    std::string error;
    if (!compile(source, "main", "ps_2_0", code, error)) { fprintf(stderr, "%s: %s\n", name, error.c_str()); ++failures; return; }
    bool reads = false;
    for (size_t i = 1; i + 1 < code.size(); i += 1 + (code[i] >> 24 & 15)) {
        const uint32_t operation = code[i] & 0xffff;
        if (operation == 31 && (code[i + 2] & 0x70001800) != 0x20000800) found.push_back(code[i + 2] & 0x700018ff);
        for (uint32_t k = 2; operation != 31 && operation != 81 && k <= (code[i] >> 24 & 15); ++k) reads |= (code[i + k] & 0x700018ff) == read;
    }
    if (found != declared || !reads) {
        fprintf(stderr, "%s: declares", name);
        for (uint32_t f : found) fprintf(stderr, " %08x", f);
        fprintf(stderr, "%s\n", reads ? "" : ", and does not read the right one");
        ++failures;
    }
}

// The numbers of an expression of a (1, -2, 0.5, 3) and b (0.25, 2, -1, 4), as each kind of shader works them out.
static void number(const char *expression, ShaderValues::Four right, const char *more = "")
{
    const std::string globals = std::string("float4 a : register(c0); float4 b : register(c1);\n") + more;
    for (const char *profile : {"ps_3_0", "ps_2_0", "vs_3_0", "vs_2_0"}) {
        const bool vertex = profile[0] == 'v';
        const std::string source = globals + "\nfloat4 main() : " + (vertex ? "POSITION" : "COLOR") + " { return " + expression + "; }";
        std::vector<uint32_t> code;
        std::string error;
        ShaderValues values;
        values.registers[ShaderValues::place(2, 0)] = {1, -2, 0.5f, 3};
        values.registers[ShaderValues::place(2, 1)] = {0.25f, 2, -1, 4};
        if (!compile(source.c_str(), "main", profile, code, error) || !values.run(code)) {
            fprintf(stderr, "%s, %s: %s%s\n", expression, profile, error.c_str(), values.trouble.c_str());
            ++failures;
            continue;
        }
        const ShaderValues::Four got = values.registers[ShaderValues::place(!vertex ? 8 : profile[3] == '3' ? 6 : 4, 0)];
        for (size_t i = 0; i < 4; ++i) {
            if (std::fabs(got[i] - right[i]) <= 0.0001f * std::max(1.f, std::fabs(right[i]))) continue;
            fprintf(stderr, "%s, %s: gives %g %g %g %g\n", expression, profile, got[0], got[1], got[2], got[3]);
            ++failures;
            break;
        }
    }
}

static void numbers()
{
    number("a + b * 2 - b.yxwz", {-0.5f, 1.75f, -5.5f, 12});
    number("float4(dot(a, b), dot(a.xyz, b.xyz), dot(a.xy, b.xy), length(a.zw * float2(2, 0)))", {7.75f, -4.25f, -3.75f, 1});
    number("lerp(a, b, 0.5)", {0.625f, 0, -0.25f, 3.5f});
    number("float4(normalize(float3(3, 0, 4)), abs(a.y))", {0.6f, 0, 0.8f, 2});
    number("frac(a * 1.25)", {0.25f, 0.5f, 0.625f, 0.75f});
    number("max(a, min(b, 0.3))", {1, 0.3f, 0.5f, 3});
    number("saturate(a)", {1, 0, 0.5f, 1});
    number("saturate(a.z * b.x).xxxx", {0.125f, 0.125f, 0.125f, 0.125f});
    number("clamp(a, b.zzzz, b.xyxy)", {0.25f, -1, 0.25f, 2});
    number("clamp(a, 0, 2)", {1, 0, 0.5f, 2});
    number("pow(a, 3)", {1, -8, 0.125f, 27});
    number("pow(a, 5)", {1, -32, 0.03125f, 243});
    number("pow(a.xzwx, b)", {1, 0.25f, 1 / 3.f, 1});
    number("pow(a.w, b)", {std::pow(3.f, 0.25f), 9, 1 / 3.f, 81});
    number("pow(b.xyww, 0.5)", {0.5f, std::sqrt(2.f), 2, 2});
    number("pow(b, 1)", {0.25f, 2, -1, 4});
    number("float4(own(a.x), own(a.y), own(0), own(4))", {2, -1, 0, 5}, "float own(float x) { if (x > 0) return x + 1; if (x < 0) return x + 1; return 0; }");
    invalid("two arguments for saturate", "float4 main() : COLOR { return saturate(1, 2); }", "main", "ps_3_0");
    invalid("one argument for pow", "float4 main() : COLOR { return pow(2); }", "main", "ps_3_0");
}

// A vertex shader of model 2 has a register for each meaning, and declares only what it reads.
static void outputs()
{
    const char *source = R"(
        struct IN { float4 at : POSITION; float4 tint : COLOR1; float2 t : TEXCOORD0; };
        struct OUT { float2 t : TEXCOORD3; float4 tint : COLOR1; float fog : FOG; float4 at : POSITION; float size : PSIZE; };
        OUT main(IN i) { OUT o; o.at = i.at; o.fog = o.at.z * 2; o.tint = i.tint; o.t = i.t; o.size = 7; return o; }
    )";
    std::vector<uint32_t> code;
    std::string error;
    ShaderValues values;
    for (uint32_t i = 0; i < 3; ++i) values.registers[ShaderValues::place(1, i)] = {i + 1.f, i + 2.f, i + 3.f, i + 4.f};
    bool good = compile(source, "main", "vs_2_0", code, error) && code[0] == 0xfffe0200u && values.run(code);
    int declared = 0;
    for (size_t i = 1; good && i + 1 < code.size(); i = ShaderValues::next(code, i)) declared += (code[i] & 0xffff) == 31;
    const auto is = [&](uint32_t kind, uint32_t number, int n, ShaderValues::Four right) {
        const auto &got = values.registers[ShaderValues::place(kind, number)];
        return std::equal(right.begin(), right.begin() + n, got.begin());
    };
    good = good && declared == 3 && is(4, 0, 4, {1, 2, 3, 4}) && is(4, 1, 1, {6}) && is(4, 2, 1, {7}) && is(5, 1, 4, {2, 3, 4, 5}) && is(6, 3, 2, {3, 4});
    if (!good) { fprintf(stderr, "what a vertex shader of model 2 writes: %s%s\n", error.c_str(), values.trouble.c_str()); ++failures; }
    invalid("a normal out of model 2", "struct OUT { float4 at : POSITION; float3 n : NORMAL; }; OUT main() { OUT o; o.at = 1; o.n = 1; return o; }", "main", "vs_2_0");
    invalid("a third colour out of model 2", "float4 main() : COLOR2 { return 1; }", "main", "vs_2_0");
}

// Whole shaders whose colour is known: what they do, not how it is written.
static void does(const char *name, const char *source, ShaderValues::Four right, const char *profile = "ps_3_0")
{
    std::vector<uint32_t> code;
    std::string error;
    ShaderValues values;
    for (uint32_t i = 0; i < 4; ++i) values.registers[ShaderValues::place(1, i)] = {i + 1.f, i + 2.f, i + 3.f, i + 4.f};
    for (uint32_t i = 0; i < 40; ++i) values.registers[ShaderValues::place(2, i)] = {i + 0.f, i + 0.25f, i + 0.5f, i + 0.75f};
    if (!compile(source, "main", profile, code, error) || !values.run(code)) {
        fprintf(stderr, "%s: %s%s\n", name, error.c_str(), values.trouble.c_str());
        ++failures;
        return;
    }
    const ShaderValues::Four got = values.registers[ShaderValues::place(profile[0] == 'v' ? 6 : 8, 0)];
    for (size_t i = 0; i < 4; ++i) {
        if (std::fabs(got[i] - right[i]) <= 0.0001f * std::max(1.f, std::fabs(right[i]))) continue;
        fprintf(stderr, "%s: gives %g %g %g %g\n", name, got[0], got[1], got[2], got[3]);
        ++failures;
        break;
    }
}

static void whole()
{
    does("a return before the end", "float4 main(float4 a : TEXCOORD0) : COLOR { if (a.x > 0) return a; return 0; }", {1, 2, 3, 4});
    does("a return in a loop", "float4 main(float4 a : TEXCOORD0) : COLOR { for (int i = 0; i < 4; ++i) { a.x += 1; if (a.x > 2.5) return a; } return 0; }", {3, 2, 3, 4});
    does("numbers near to each other are not equal", "float4 main(float4 a : TEXCOORD0) : COLOR { return float4(a.x == 1.25, a.x == 1, a.x != 1.25, a.x != 1); }", {0, 1, 1, 0});
    does("what a loop reads again keeps its register",
        "float4 main(float4 a : TEXCOORD0) : COLOR { float4 k = a * 2; float4 sum = 0; for (int i = 0; i < 3; i++) { sum += k; float4 other = sum * 5; float4 more = other + a; sum.w = more.w; } return sum; }", {6, 12, 18, 1364});
}

// Direct3D takes no loops in a pixel shader of model 2, so every turn is written out, also when the body does not use the counter.
static void turns_written_out()
{
    const char *source = "float4 add(int times, float by) { float4 c = 0; for (int i = 0; i < times; ++i) { c.x += by; for (int j = 0; j < 2; ++j) c.y += by; } return c; } float4 main() : COLOR { return add(3, 0.25); }";
    std::vector<uint32_t> code;
    std::string error;
    does("loops in model 2", source, {0.75f, 1.5f, 0, 0}, "ps_2_0");
    bool loops = !compile(source, "main", "ps_2_0", code, error);
    for (size_t i = 1; i < code.size(); i += 1 + (code[i] >> 24 & 15)) loops |= (code[i] & 0xffff) == 38 || (code[i] & 0xffff) == 48; // rep, defi
    if (loops) fprintf(stderr, "a loop in a pixel shader of model 2 %s\n", error.c_str()), ++failures;
}

#include "hlsl_language.h"

int main()
{
    numbers();
    whole();
    turns_written_out();
    language();
    outputs();
    const char *vertex = R"(
        struct VS_IN { float3 pos : POSITION; };
        struct VS_OUT { float4 pos : POSITION; };
        VS_OUT main(VS_IN In) {
            VS_OUT o;
            o.pos = float4(In.pos.x, In.pos.y, In.pos.z, 1.0);
            return o;
        }
    )";
    const char *pixel = R"(
        sampler tex0 : register(s0);
        struct VS_OUT { float2 T0 : TEXCOORD0; };
        float4 main(VS_OUT In) : COLOR {
            return tex2D(tex0, In.T0);
        }
    )";
    const char *macros = R"(
        #define SCALE(x) ((x) * 2.0)
        sampler tex0 : register(s0);
        struct VS_OUT { float2 T0 : TEXCOORD0; };
        float4 main(VS_OUT In) : COLOR {
            const float4 k = { 0.5, 1.0, 2.0, 0.0 };
            float4 c = tex2D(tex0, In.T0);
            if (c.a < SCALE(0.25)) {
                c = float4(1.0, 1.0, 1.0, 1.0);
            }
            return c * k;
        }
    )";
    valid("vertex shader model 3", vertex, "main", "vs_3_0", 0xfffe0300u);
    valid("pixel shader model 2", pixel, "main", "ps_2_0", 0xffff0200u);
    valid("pixel shader model 3", pixel, "main", "ps_3_0", 0xffff0300u);
    valid("macros and constants", macros, "main", "ps_2_0", 0xffff0200u);
    const char *matrices = R"(
        uniform float4x4 turn : World;
        float3x3 tilt;
        float4 spare;
        struct IN { float4 pos : POSITION; };
        struct OUT { float4 pos : POSITION; float3 at : TEXCOORD0; };
        void turned(in float3 v, out float3 to, inout float one) { to = mul(tilt, v); one += 1; }
        void vertex(in IN i, out OUT o) { o.at = mul(i.pos, turn).xyz; o.pos = float4(normalize(o.at), dot(o.at, o.at)); return; }
        void pixel(in OUT i, out float4 colour : COLOR0) { colour = length(i.at) < 1 ? float4(1, 0, 0, 1) : float4(0, 0, 1, 1); }
        void misplaced(in OUT i, out float4 colour : COLOR0) { colour = i.pos; }
        void whole(in IN i, out OUT o) { o.pos = i.pos; o.at = turn; }
        void other(in IN i, out OUT o) { o.pos = i.pos; o.at = mul(i.pos.xyz, turn).xyz; }
    )";
    valid("matrices and what goes out", matrices, "vertex", "vs_3_0", 0xfffe0300u);
    valid("a struct with a position, in a pixel shader", matrices, "pixel", "ps_3_0", 0xffff0300u);
    const char *mixed = R"(
        sampler tex0 : register(s0);
        struct IN { float4 pos : POSITION; float4 tint : COLOR1; float2 b : TEXCOORD3; float2 a : TEXCOORD0; };
        float4 main(IN i) : COLOR { return tex2D(tex0, i.b) * i.tint; }
    )";
    inputs("a coordinate by its number", mixed, {0x10000001, 0x30000003, 0x30000000}, 0x30000003);
    inputs("a colour is no coordinate", mixed, {0x10000001, 0x30000003, 0x30000000}, 0x10000001);
    inputs("the first coordinate last", "struct IN { float2 b : TEXCOORD1; float2 a : TEXCOORD0; }; float4 main(IN i) : COLOR { return i.a.xyxy; }", {0x30000001, 0x30000000}, 0x30000000);
    invalid("model 2: a pixel shader that reads the position", "struct IN { float4 pos : POSITION; }; float4 main(IN i) : COLOR { return i.pos; }", "main", "ps_2_0");
    invalid("model 2: a ninth coordinate", "struct IN { float4 far : TEXCOORD8; }; float4 main(IN i) : COLOR { return i.far; }", "main", "ps_2_0");
    invalid("a pixel shader that reads the position", matrices, "misplaced", "ps_3_0");
    invalid("a matrix as a value", matrices, "whole", "vs_3_0");
    const std::string brackets = "float4 main() : COLOR { return " + std::string(100000, '(');
    invalid("nothing but brackets", brackets.c_str(), "main", "ps_2_0");
    invalid("empty source", "", "main", "ps_2_0");
    invalid("unknown profile", pixel, "main", "ps_4_0");
    invalid("wrong entry point", pixel, "not_main", "ps_2_0");
    invalid("syntax error", "float4 main() : COLOR { return }", "main", "ps_2_0");
    if (failures) fprintf(stderr, "%d HLSL failure(s)\n", failures);
    return failures != 0;
}
