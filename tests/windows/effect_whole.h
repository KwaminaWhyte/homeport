// An effect as text with all that a text can have so far. The same checks for a 32-bit and a 64-bit program, after effect_words.h.
#pragma once
namespace effects {

static const char whole_effect[] = R"(
#include "shared.fxh"
string about = "for a test"; shared float level = 100;
struct Lamp { float3 colour; float strength; bool on; };
struct Room { Lamp lamps[COUNT]; float2x3 turn; int number; };
Room room = {{{{1, 0, 0}, HALF, true}, {{0, 0, 1}, 2, false}}, {1, 2, 3, 4, 5, 6}, 7};
float weights[] = {0.25, 0.5, 1}; static const float QUARTER = HALF / 2; const float2 pair = {QUARTER, 1 / 4.0 + 1};
texture picture < string file = "a.png"; int size[2] = {64, 0x20}; float2 at = 0.5; >;
sampler2D seen : register(s2) < int order = 3; > = sampler_state { Texture = <picture>; MinFilter = POINT; MagFilter = Linear; MipFilter = None;
    AddressU = Clamp; AddressV = 2; MipMapLODBias = -0.5; MaxAnisotropy = 4; BorderColor = 0xff8040c0; };
sampler plain; sampler both[2] : register(s4) = {sampler_state { texture = (picture); }, sampler_state { AddressW = MIRROR; }};
struct Out { float4 at : POSITION; float2 place : TEXCOORD0; };
void vertex(float4 at : POSITION, out Out o) { o.at = at; o.place = at.xy * float2(0.5, -0.5) + 0.5; }
float4 lit(Out i, int which) { return float4(room.lamps[which].colour * room.lamps[which].strength * weights[2] + tex2D(seen, i.place).rgb, 1); }
float4 pixel(Out i) : COLOR0 { return lit(i, 0) + tex2D(both[0], i.place) * tex2D(both[1], i.place) * tex2D(plain, i.place).r; }
VertexShader kept = compile vs_3_0 vertex();
technique all < string about = "all of them"; >
{
    pass p < float speed = 2; bool good = true; >
    {
        ZEnable = false; CullMode = None; AlphaBlendEnable = FALSE; SrcBlend = One; DestBlend = InvSrcColor; BlendOp = Max;
        ColorWriteEnable = RED | GREEN | BLUE; AlphaRef = <level>; PointSpriteEnable = TRUE; PointSize = (level); DepthBias = -0.25f; Lighting = (true);
        VertexShader = <kept>; PixelShader = compile ps_3_0 pixel();
    }
}
)";
static const char shared_part[] = "#define HALF 0.5\n";
static int shared_opened, shared_closed;
static int OWN_CALL open_shared(void *, u32, const char *name, const void *, const void **data, u32 *size)
{
    if (!same(name, "shared.fxh")) return BAD;
    return ++shared_opened, *data = shared_part, *size = sizeof shared_part - 1, 0;
}
static int OWN_CALL close_shared(void *, const void *data) { return shared_closed += data == shared_part, 0; }

static void whole_types(void *effect)
{
    ParameterDesc d = {};
    const char *text = nullptr;
    float v[4] = {};
    int number = 0;
    const Handle room = call<9, Handle>(effect, none, "room"), lamp = call<9, Handle>(effect, none, "room.lamps[1]"), picture = call<9, Handle>(effect, none, "picture");
    say("whole: a struct", call<4>(effect, room, &d) == 0 && d.shape == 5 && d.members == 3 && d.bytes == 68 && call<4>(effect, lamp, &d) == 0 && d.members == 3 && d.bytes == 20);
    say("whole: its values", call<31>(effect, "room.lamps[0].strength", v) == 0 && v[0] == 0.5f && call<31>(effect, "room.lamps[1].strength", v) == 0 && v[0] == 2
        && call<23>(effect, "room.lamps[0].on", &number) == 0 && number == 1 && call<27>(effect, "room.number", &number) == 0 && number == 7);
    say("whole: an array that has its size from its values", call<4>(effect, call<9, Handle>(effect, none, "weights"), &d) == 0 && d.elements == 3 && d.bytes == 12 && call<31>(effect, "weights[1]", v) == 0 && v[0] == 0.5f);
    say("whole: values that are worked out", call<33>(effect, "pair", v, 2u) == 0 && v[0] == 0.25f && v[1] == 1.25f && !call<9, Handle>(effect, none, "QUARTER"));
    say("whole: a text", call<51>(effect, "about", &text) == 0 && same(text, "for a test"));
    say("whole: notes of a parameter", call<4>(effect, picture, &d) == 0 && d.annotations == 3 && d.type == 5 && call<51>(effect, call<19, Handle>(effect, picture, "file"), &text) == 0 && same(text, "a.png")
        && call<27>(effect, call<11, Handle>(effect, call<19, Handle>(effect, picture, "size"), 1u), &number) == 0 && number == 32);
    say("whole: samplers", call<4>(effect, call<9, Handle>(effect, none, "seen"), &d) == 0 && d.type == 12 && d.annotations == 1 && call<4>(effect, call<9, Handle>(effect, none, "both"), &d) == 0 && d.type == 10 && d.elements == 2);
    TechniqueDesc t = {};
    PassDesc p = {};
    const Handle all = call<13, Handle>(effect, "all"), pass = call<15, Handle>(effect, all, "p");
    say("whole: notes of a technique and a pass", call<5>(effect, all, &t) == 0 && t.annotations == 1 && call<6>(effect, pass, &p) == 0 && p.annotations == 2 && p.vertex && p.pixel
        && call<31>(effect, call<19, Handle>(effect, pass, "speed"), v) == 0 && v[0] == 2);
}

__attribute__((noinline)) static void check_whole(void *device)
{
    static const struct { const char *name, *value; } macros[] = {{"COUNT", "2"}, {nullptr, nullptr}};
    static const void *const table[] = {(const void *)open_shared, (const void *)close_shared};
    const void *const *include = table;
    void *effect = nullptr, *errors = nullptr;
    say("whole: an effect with macros and what it includes", D3DXCreateEffect(device, whole_effect, sizeof whole_effect - 1, macros, &include, 0, nullptr, &effect, &errors) == 0 && effect && !errors
        && shared_opened == 1 && shared_closed == 1);
    if (errors) say(call<3, const char *>(errors), false);
    if (!effect) return;
    whole_types(effect);
    settings_before(device), call<57>(device, 137u, 0u);
    call<58>(effect, "all"), call<63>(effect, nullptr, 0u), call<64>(effect, 0u);
    say("whole: states by their names", state_of(device, 171) == 5 && state_of(device, 168) == 7 && state_of(device, 156) == 1 && state_of(device, 195) == 0xbe800000 && state_of(device, 137) == 1 && state_of(device, 20) == 4);
    say("whole: states by a parameter", state_of(device, 24) == 100 && state_of(device, 154) == 0x42c80000);
    say("whole: states of a sampler", sampler_of(device, 2, 1) == 3 && sampler_of(device, 2, 2) == 2 && sampler_of(device, 2, 4) == 0xff8040c0 && sampler_of(device, 2, 5) == 2 && sampler_of(device, 2, 6) == 1
        && sampler_of(device, 2, 7) == 0 && sampler_of(device, 2, 8) == 0xbf000000 && sampler_of(device, 2, 10) == 4 && sampler_of(device, 5, 3) == 2);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("whole: what is drawn", drawing_objects::near_to(32, 32, 0x800000, 2));
    call<30>(effect, "room.lamps[0].strength", 1.0f), call<65>(effect);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("whole: and with another value in the struct", drawing_objects::near_to(32, 32, 0xff0000, 2));
    call<66>(effect), call<67>(effect);
    say("whole: everything as it was", state_of(device, 171) == 1 && state_of(device, 168) == 15 && state_of(device, 137) == 0 && sampler_of(device, 2, 1) == 1);
    say("whole: let go", call<2, u32>(effect) == 0);
}

} // namespace effects
