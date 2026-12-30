// An effect as text with texture stages, shaders written as instructions, and values for the parameters of an entry point. The same
// checks for a 32-bit and a 64-bit program, after effect_whole.h.
#pragma once
namespace effects {

static const char stages_effect[] = R"(
texture paint; float4 tint = {0.25, 0.5, 0, 1}; int stage_op = 4;
#define PLACE v0
#define COLOUR(r, g, b) def c1, r, g, b, 1
VertexShader kept = asm { vs_2_0
    dcl_position PLACE  // a comment with } in it
    /* and one
       of two lines } */ mov oPos, PLACE };
float4 chosen(uniform bool flip, uniform float4 base, uniform int times, uniform float add = 0.25) : COLOR
{
    float4 c = base;
    for (int i = 0; i < times; ++i) c += float4(0, 0, add, 0);
    if (flip) c = c.yxzw;
    return c;
}
void moved(float3 at : POSITION, uniform float by, out float4 to : POSITION) { to = float4(at.x + by, at.y, at.z, 1); }
technique instructions { pass p { ZEnable = false; CullMode = None; AlphaBlendEnable = false; VertexShader = <kept>;
    PixelShader = asm {
        ps_2_0
        COLOUR(0, 1, 0.5) ; for the } other one
#ifdef NEVER
        def c1, 1, 1, 1, 1
#endif
        mov oC0, c1
    }; } }
technique values { pass p { ZEnable = false; CullMode = None; AlphaBlendEnable = false; VertexShader = compile vs_2_0 moved(0.5 - 0.5); PixelShader = compile ps_2_0 chosen(true, tint, 2); } }
technique others { pass p { ZEnable = false; CullMode = None; AlphaBlendEnable = false; VertexShader = compile vs_3_0 moved(tint.x * 4); PixelShader = compile ps_3_0 chosen(false, float4(1, 0, 0, 1), 1, 0.5); } }
technique stages { pass p { ZEnable = false; CullMode = None; AlphaBlendEnable = false; VertexShader = NULL; PixelShader = NULL; TextureFactor = 0xff804000;
    Texture[1] = <paint>; MinFilter[1] = Linear; AddressU[1] = Clamp; ColorOp[0] = SelectArg1; ColorArg1[0] = TFactor | Complement; ColorOp[1] = Disable; AlphaOp[2] = <stage_op>;
    TexCoordIndex[1] = CameraSpaceNormal | 1; TextureTransformFlags[1] = Count3 | Projected; BumpEnvMat01[1] = 0.5; ResultArg[1] = Temp; } }
)";
static u32 stage_of(void *device, u32 stage, u32 state) { u32 value = 99; return call<66>(device, stage, state, &value) ? 98 : value; }
static bool drawn(void *device, void *effect, const char *technique, int x, u32 colour)
{
    settings_before(device);
    if (call<58>(effect, technique) || call<63>(effect, nullptr, 0u) || call<64>(effect, 0u)) return false;
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    const bool right = drawing_objects::near_to(x, 32, colour, 2);
    call<66>(effect), call<67>(effect);
    return right;
}

__attribute__((noinline)) static void check_stages(void *device)
{
    void *effect = nullptr, *errors = nullptr, *texture = nullptr, *now = nullptr;
    say("stages: an effect", D3DXCreateEffect(device, stages_effect, sizeof stages_effect - 1, nullptr, nullptr, 0, nullptr, &effect, &errors) == 0 && effect && !errors);
    if (errors) say(call<3, const char *>(errors), false);
    if (!effect) return;
    say("stages: shaders written as instructions", drawn(device, effect, "instructions", 32, 0x00ff80));
    say("stages: values for the parameters of a function", drawn(device, effect, "values", 32, 0x804080));
    say("stages: others for the same one, by shaders of model 3", drawn(device, effect, "others", 48, 0xff0080));
    call<34>(effect, "tint", LEAVE);
    say("stages: a parameter as a value can change", drawn(device, effect, "values", 32, 0xffffff));
    if (call<23>(device, 4u, 4u, 1u, 0u, 21u, 1u, &texture, nullptr)) return say("stages: a texture to set", false);
    call<52>(effect, "paint", texture);
    settings_before(device), call<69>(device, 1u, 1u, 1u);
    call<58>(effect, "stages"), call<63>(effect, nullptr, 0u), call<64>(effect, 0u);
    say("stages: what a stage does", stage_of(device, 0, 1) == 2 && stage_of(device, 0, 2) == 0x13 && stage_of(device, 1, 1) == 1 && stage_of(device, 2, 4) == 4);
    say("stages: numbers and names together", stage_of(device, 1, 11) == 0x10001 && stage_of(device, 1, 24) == 259 && stage_of(device, 1, 8) == 0x3f000000 && stage_of(device, 1, 28) == 5);
    say("stages: a texture and its states for a stage", call<64>(device, 1u, &now) == 0 && now == texture && sampler_of(device, 1, 6) == 2 && sampler_of(device, 1, 1) == 3);
    if (now) call<2, u32>(now);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("stages: what is drawn without shaders", drawing_objects::near_to(32, 32, 0x7fbfff, 2));
    call<66>(effect), call<67>(effect), now = nullptr;
    say("stages: everything as it was", stage_of(device, 0, 2) == 2 && stage_of(device, 1, 11) == 1 && sampler_of(device, 1, 1) == 1 && call<64>(device, 1u, &now) == 0 && !now);
    say("stages: let go", call<2, u32>(effect) == 0 && call<2, u32>(texture) == 0);
    say("stages: what is wrong", refuse(device, "technique t { pass p { VertexShader = asm { vs_2_0\nmoove oPos, v0\n }; } }", "asm") && refuse(device, "technique t { pass p { PixelShader = asm { vs_2_0\nmov oPos, c0\n }; } }", "kind")
        && refuse(device, "technique t { pass p { PixelShader = asm { ps_2_0", "ends") && refuse(device, "technique t { pass p { ColorOp[16] = Add; } }", "number") && refuse(device, "technique t { pass p { ZEnable[1] = true; } }", "number")
        && refuse(device, "float4 a(uniform float b) : COLOR { return b; } technique t { pass p { PixelShader = compile ps_3_0 a(1, 2); } }", "too many")
        && refuse(device, "float4 a(uniform float b, uniform float c) : COLOR { return b + c; } technique t { pass p { PixelShader = compile ps_3_0 a(1); } }", "too few"));
    damaged(device, stages_effect, "stages: damaged ones");
}

} // namespace effects
