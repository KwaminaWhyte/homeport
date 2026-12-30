// The constant table that D3DXCompileShader makes from text, the same checks for a 32-bit and a 64-bit program. Whoever includes this
// has included shader_constants.h and declares D3DXCompileShader.
#pragma once
namespace shader_constants {

static const char compiled_text[] = R"(
struct Light { float4 at; float3 tint[2]; };
Light lights[2] : register(c20);
float4x3 bones[3];
float gain = 2.5; float2 shift[2] = {{1, 2}, 3, 4}; bool on = true; int unused;
static const float half_of = 0.5;
sampler2D paint = sampler_state { MinFilter = Linear; };
float4 main(float4 at : TEXCOORD0, uniform float4x4 view : register(c0), uniform float3 way = {0, 1, 0}, uniform sampler2D tex : register(s4), uniform float idle) : COLOR
{
    float4 to = mul(at, view) + lights[1].at + float4(lights[0].tint[1], 1) + float4(mul(at, bones[2]), on);
    return to * gain * half_of + shift[1].xyxy + way.xyzz + tex2D(tex, at.xy) + tex2D(paint, at.xy);
}
)";

static void check_compiled()
{
    using Handle = const char *;
    const Handle none = nullptr;
    void *code = nullptr, *errors = nullptr, *table = nullptr;
    say("a shader with constants of all kinds", D3DXCompileShader(compiled_text, sizeof compiled_text - 1, nullptr, nullptr, "main", "ps_3_0", 0, &code, &errors, &table) == 0 && code && table);
    if (!table) return;
    const auto is = [&](const char *name, u32 set, int index, u32 count, u32 kind, u32 rows, u32 columns, u32 elements, u32 members, u32 bytes) {
        ConstantDesc d = {};
        u32 one = 1;
        const Handle h = call<9, Handle>(table, none, name);
        return h && call<6>(table, h, &d, &one) == 0 && d.set == set && (index < 0 || (int)d.index == index) && d.count == count && d.kind == kind && d.rows == rows && d.columns == columns
            && d.elements == elements && d.members == members && d.bytes == bytes;
    };
    const auto first = [&](const char *name, int at, float wanted) {
        ConstantDesc d = {};
        return call<6>(table, name, &d, (u32 *)nullptr) == 0 && d.value && ((const float *)d.value)[at] == wanted;
    };
    say("uniform parameters of the entry point have a $", is("$view", 2, 0, 4, 3, 4, 4, 1, 0, 64) && is("$tex", 3, 4, 1, 4, 1, 1, 1, 0, 4) && is("$way", 2, -1, 1, 1, 1, 3, 1, 0, 12));
    say("what nothing reads is left out", !call<9, Handle>(table, none, "$idle") && !call<9, Handle>(table, none, "unused") && !call<9, Handle>(table, none, "half_of") && !call<9, Handle>(table, none, "view"));
    say("a structure in an array", is("lights", 2, 20, 6, 5, 1, 10, 2, 2, 80) && is("lights[1].tint", 2, 24, 2, 1, 1, 3, 2, 0, 24) && is("lights[1].tint[1]", 2, 25, 1, 1, 1, 3, 1, 0, 12));
    say("matrices in an array", is("bones", 2, -1, 9, 3, 4, 3, 3, 0, 144) && is("paint", 3, 0, 1, 4, 1, 1, 1, 0, 4));
    say("first values", first("gain", 0, 2.5f) && first("shift", 0, 1) && first("shift", 1, 2) && first("$way", 1, 1));
    say("the compiled table ends", call<2, u32>(table) == 0);
    call<2, u32>(code);
}

}
