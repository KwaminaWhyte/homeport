// An effect as text whose passes set lights, a material, transforms, a sampler and constants. The same checks for a 32-bit and a
// 64-bit program, after effect_stages.h.
#pragma once
namespace effects {

static const char fixed_effect[] = R"(
texture paint; float4 glow = {0.25, 0.5, 1, 1}; float3 way = {0, -1, 0}; bool lamp = true; float4 rows[2] = {1, 2, 3, 4, 5, 6, 7, 8};
float4x4 world = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
sampler pick = sampler_state { Texture = <paint>; MinFilter = Linear; AddressU = Clamp; };
technique lit { pass p { ZEnable = false; CullMode = None; AlphaBlendEnable = false; VertexShader = NULL; PixelShader = NULL; Lighting = true; ColorVertex = false;
    ColorOp[0] = SelectArg1; ColorArg1[0] = Diffuse; ColorOp[1] = Disable; Ambient = float4<0.0f, 0.0f, 0.0f, 1.0f>; FogColor = float3(1, 0.5, 0); FogEnd = 3.0 / 2;
    MaterialEmissive = <glow>; MaterialDiffuse = float4(0.5, 0, 0, 1); MaterialPower = 1.5 * 2;
    LightEnable[2] = <lamp>; LightType[2] = SPOT; LightPosition[2] = float3<10.0f, 1.0f, 23.0f>; LightAmbient[2] = {0.7, 0, 0, 1}; LightDirection[2] = <way>;
    LightRange[2] = 50; LightPhi[2] = 1; LightTheta[2] = 0.5; LightAttenuation1[2] = 0.25; LightType[3] = Point;
    WorldTransform[1] = <world>; TextureTransform[3] = float4x4(1, 0, 0, 0, 0, 1, 0, 0, 5, 6, 1, 0, 0, 0, 0, 1); PatchSegments = 1; Sampler[1] = <pick>; } }
technique constants { pass p { VertexShaderConstantF[5] = <rows>; VertexShaderConstant4[8] = <world>; PixelShaderConstant[3] = {1, 2, 3, 4, 5}; PixelShaderConstant1[6] = (glow);
    VertexShaderConstantI[1] = {1, 2, 3}; PixelShaderConstantB[2] = {true, false, true}; VertexShaderConstantF[12] = 0.5; } }
)";
template <int Get, int N, class... A> static bool holds(void *device, u32 first, const float (&wanted)[N], A... which)
{
    float got[32] = {};
    if (call<Get>(device, which..., got)) return false;
    for (const float number : wanted) if (got[first++] != number) return false;
    return true;
}
template <int N> static bool constant(void *device, bool vertex, u32 index, const float (&wanted)[N])
{
    const float *c = vertex ? vertex_constants(device, index, 1) : pixel_constants(device, index, 1);
    for (const float number : wanted) if (*c++ != number) return false;
    return true;
}

__attribute__((noinline)) static void check_fixed(void *device)
{
    void *effect = nullptr, *errors = nullptr, *texture = nullptr, *now = nullptr;
    say("lights: an effect", D3DXCreateEffect(device, fixed_effect, sizeof fixed_effect - 1, nullptr, nullptr, 0, nullptr, &effect, &errors) == 0 && effect && !errors);
    if (errors) say(call<3, const char *>(errors), false);
    if (!effect) return;
    if (call<23>(device, 4u, 4u, 1u, 0u, 21u, 1u, &texture, nullptr)) return say("lights: a texture to set", false);
    static const float before[17] = {0.125f, 0.125f, 0.125f, 1};
    int on = 9;
    call<52>(effect, "paint", texture), settings_before(device), call<49>(device, before), call<69>(device, 1u, 6u, 1u);
    const int begun = call<58>(effect, "lit") | call<63>(effect, nullptr, 0u) | call<64>(effect, 0u);
    say("lights: a pass with them", begun == 0);
    say("lights: the material", holds<50>(device, 0, {0.5f, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0.25f, 0.5f, 1, 1, 3}));
    say("lights: a light, with Direct3D's own values for the rest", holds<52>(device, 1, {1, 1, 1, 0, 0, 0, 0, 0, 0.7f, 0, 0, 1, 10, 1, 23, 0, -1, 0, 50, 0, 0, 0.25f, 0, 0.5f, 1}, 2u));
    u32 light[26] = {};
    say("lights: their kinds", call<52>(device, 2u, light) == 0 && light[0] == 2 && call<52>(device, 3u, light) == 0 && light[0] == 1);
    say("lights: which are on", call<54>(device, 2u, &on) == 0 && on && call<54>(device, 3u, &on) == 0 && !on);
    say("lights: transforms", holds<45>(device, 0, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, 257u) && holds<45>(device, 8, {5, 6, 1, 0}, 19u));
    say("lights: a sampler", call<64>(device, 1u, &now) == 0 && now == texture && sampler_of(device, 1, 6) == 2 && sampler_of(device, 1, 1) == 3);
    if (now) call<2, u32>(now);
    say("lights: colours and numbers that are worked out", state_of(device, 139) == 0xff000000 && state_of(device, 34) == 0xffff8000 && state_of(device, 37) == 0x3fc00000);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("lights: what is drawn", drawing_objects::near_to(32, 32, 0x4080ff, 2));
    static const float other[4] = {1, 0, 0.5f, 1};
    call<34>(effect, "glow", other), call<65>(effect);
    say("lights: a change", holds<50>(device, 0, {0.5f, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0.5f, 1, 3}));
    say("lights: which parameters are used", call<62>(effect, "paint", "lit") && call<62>(effect, "way", "lit") && !call<62>(effect, "rows", "lit") && !call<62>(effect, "paint", "constants"));
    call<66>(effect), call<67>(effect), now = nullptr;
    say("lights: the material as it was", holds<50>(device, 0, {0.125f, 0.125f, 0.125f, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    say("lights: and the light", call<54>(device, 2u, &on) == 0 && !on);
    say("lights: and the transforms", holds<45>(device, 0, {1, 0, 0, 0, 0, 1}, 257u));
    say("lights: and the texture", call<64>(device, 1u, &now) == 0 && !now);

    call<58>(effect, "constants"), call<63>(effect, nullptr, 0u);
    say("constants: a pass with them", call<64>(effect, 0u) == 0);
    say("constants: an array", constant(device, true, 5, {1, 2, 3, 4}) && constant(device, true, 6, {5, 6, 7, 8}));
    say("constants: a matrix by its columns", constant(device, true, 8, {1, 5, 9, 13}) && constant(device, true, 11, {4, 8, 12, 16}));
    say("constants: numbers", constant(device, false, 3, {1, 2, 3, 4}) && constant(device, false, 4, {5, 0, 0, 0}) && constant(device, true, 12, {0.5f, 0, 0, 0}));
    say("constants: a parameter", constant(device, false, 6, {1, 0, 0.5f, 1}));
    int whole[4] = {}, yes[3] = {9, 9, 9};
    say("constants: whole numbers", call<97>(device, 1u, whole, 1u) == 0 && whole[0] == 1 && whole[1] == 2 && whole[2] == 3 && whole[3] == 0);
    say("constants: yes and no", call<114>(device, 2u, yes, 3u) == 0 && yes[0] && !yes[1] && yes[2]);
    call<66>(effect), call<67>(effect);
    say("lights: let go", call<2, u32>(effect) == 0 && call<2, u32>(texture) == 0);
    say("lights: what is wrong", refuse(device, "technique t { pass p { MaterialDiffuse[1] = {1, 1, 1, 1}; } }", "number") && refuse(device, "float a; technique t { pass p { MaterialPower = a * 2; } }", "parameter")
        && refuse(device, "texture a; technique t { pass p { ViewTransform = <a>; } }", "cannot be") && refuse(device, "float a; technique t { pass p { Sampler[0] = <a>; } }", "cannot be")
        && refuse(device, "technique t { pass p { MaterialDiffuse = {1, 2, 3, 4, 5}; } }", "size") && refuse(device, "technique t { pass p { LightType[0] = Sun; } }", "LightType") && refuse(device, "technique t { pass p { LightPhi[0] = ; } }", "missing"));
    damaged(device, fixed_effect, "lights: damaged ones");
}

} // namespace effects
