// The converter's small HLSL compiler, checked without a window.
#include "hlsl_compile.h"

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

int main()
{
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
    invalid("empty source", "", "main", "ps_2_0");
    invalid("unknown profile", pixel, "main", "ps_4_0");
    invalid("wrong entry point", pixel, "not_main", "ps_2_0");
    invalid("syntax error", "float4 main() : COLOR { return }", "main", "ps_2_0");
    if (failures) fprintf(stderr, "%d HLSL failure(s)\n", failures);
    return failures != 0;
}
