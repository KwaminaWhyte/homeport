// Effects as text, the same checks for a 32-bit and a 64-bit program. Whoever includes this has included effects_drawn.h.
#pragma once
namespace effects {

static const char words_of_effect[] = R"(
float4x4 turn : World; float3x4 tall; uniform float2 shift = {0.5, -0.25}; float gain = 2; int which = 3; bool flag = true;
float4 tint : Diffuse = float4(0.25, 0.5, 0, 1); float4 left_out; texture picture;
struct In { float4 at : POSITION; };
struct Out { float4 at : POSITION; float3 place : TEXCOORD0; };
void vertex(in In i, out Out o) { o.place = mul(i.at, turn).xyz; o.at = float4(o.place, 1); }
void pixel(in Out i, out float4 colour : COLOR0) { colour = i.place.x < 0 ? tint * gain : float4(0, 0, length(float2(0.6, 0.8)), 1); }
struct Older { float4 tint : COLOR1; float3 far : TEXCOORD1; float4 at : POSITION; float3 place : TEXCOORD0; };
void older(in In i, out Older o) { o.place = mul(i.at, turn).xyz; o.far = 5; o.tint = tint; o.at = float4(o.place, 1); }
void paler(in Older i, out float4 colour : COLOR0) { colour = i.place.x < 0 ? saturate(i.tint * gain) : float4(0, clamp(i.far.x, 0, 0.5), pow(0.5, 2), 1); }
technique paint { pass p { ZEnable = false; CullMode = None; SrcBlend = SrcAlpha; AlphaBlendEnable = FALSE; VertexShader = compile vs_3_0 vertex(); pixelshader = compile ps_3_0 pixel(); } }
technique Second { pass { zwriteenable = 0; VertexShader = NULL; } pass b { } }
technique before { pass p { ZEnable = false; CullMode = None; AlphaBlendEnable = FALSE; VertexShader = compile vs_2_0 older(); PixelShader = compile ps_2_0 paler(); } }
)";

static int refuse(void *device, const char *text, const char *word) // 1 when it fails and the message has the word
{
    void *effect = (void *)1, *errors = nullptr;
    const int result = D3DXCreateEffect(device, text, length(text) - 1, nullptr, nullptr, 0, nullptr, &effect, &errors);
    if (result != BAD_FILE || effect || !errors) return 0;
    const char *said = (const char *)call<3, void *>(errors);
    int found = 0;
    for (; *said && !found; ++said) {
        int i = 0;
        while (word[i] && said[i] == word[i]) ++i;
        found = !word[i];
    }
    call<2, u32>(errors);
    return found;
}

__attribute__((noinline)) static void check_words(void *device)
{
    void *effect = nullptr, *errors = nullptr;
    float v[4] = {};
    int whole = 0;
    say("words: an effect", D3DXCreateEffect(device, words_of_effect, sizeof words_of_effect, nullptr, nullptr, 0, nullptr, &effect, &errors) == 0 && effect && !errors);
    if (!effect) return;
    Desc desc = {};
    say("words: what is in it", call<3>(effect, &desc) == 0 && desc.parameters == 9 && desc.techniques == 3);
    say("words: first values", call<35>(effect, "tint", v) == 0 && v[0] == 0.25f && v[1] == 0.5f && v[3] == 1 && call<31>(effect, "gain", v) == 0 && v[0] == 2 && call<27>(effect, "which", &whole) == 0 && whole == 3
        && call<23>(effect, "flag", &whole) == 0 && whole == 1);
    say("words: names and semantics", call<10, Handle>(effect, none, "world") == call<9, Handle>(effect, none, "turn") && call<10, Handle>(effect, none, "Diffuse") == call<9, Handle>(effect, none, "tint")
        && call<13, Handle>(effect, "Second") && call<15, Handle>(effect, "Second", "b"));
    say("words: what the shaders use", call<62>(effect, "turn", "paint") && call<62>(effect, "tint", "paint") && !call<62>(effect, "left_out", "paint") && !call<62>(effect, "tall", "paint"));
    const float turn[16] = {-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; // left for right
    settings_before(device);
    call<38>(effect, "turn", turn), call<58>(effect, "paint"), call<63>(effect, nullptr, 0u), call<64>(effect, 0u);
    say("words: states", state_of(device, Z) == 0 && state_of(device, CULL) == 1 && state_of(device, 19) == 5);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("words: what is drawn", drawing_objects::near_to(8, 32, 0xff80ff00, 2) && drawing_objects::near_to(56, 32, 0xff0000ff, 2));
    call<66>(effect), call<67>(effect);
    settings_before(device);
    call<58>(effect, "before"), call<63>(effect, nullptr, 0u), call<64>(effect, 0u);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("words: drawn by shaders of model 2", drawing_objects::near_to(8, 32, 0xff80ff00, 2) && drawing_objects::near_to(56, 32, 0xff008040, 2));
    call<66>(effect), call<67>(effect);
    settings_before(device);
    say("words: let go", call<2, u32>(effect) == 0);
    say("words: what cannot be done yet is named", refuse(device, "row_major float4x4 a;", "row_major") && refuse(device, "struct A { texture b; }; A a;", "struct") && refuse(device, "technique t { pass p { LightEnable[0] = true; } }", "LightEnable")
        && refuse(device, "float4 a() : COLOR { return 1; } technique t { pass p { PixelShader = compile ps_3_0 a(1); } }", "values"));
    say("words: and what is wrong", refuse(device, "technique t { pass p {", "ends") && refuse(device, "float a = {1, 2};", "size") && refuse(device, "technique t { pass p { PixelShader = compile ps_3_0 none(); } }", "none")
        && refuse(device, "float \"", "string") && refuse(device, "#include \"other.fx\"\n", "other.fx") && refuse(device, "technique t { pass p { Unknown = 1; } }", "Unknown")
        && refuse(device, "sampler s = sampler_state { Texture = <a>; };", "parameter") && refuse(device, "technique t { pass p { VertexShader = compile ps_3_0 a(); } }", "kind"));
}

// Texts with a few bytes changed or the end missing: each fails with a message or gives an effect, and none stops the program.
template <u32 Size> __attribute__((noinline)) static void damaged(void *device, const char (&whole)[Size], const char *name)
{
    static char broken[Size];
    int made = 0, refused = 0, wrong = 0;
    u32 seed = 4;
    const auto random = [&](u32 below) { return seed = seed * 1103515245 + 12345, (seed >> 8) % below; };
    for (int i = 0; i < 600; ++i) {
        for (u32 j = 0; j < sizeof broken; ++j) broken[j] = whole[j];
        for (u32 j = 1 + random(4); j--;) broken[random(sizeof broken)] = random(3) ? whole[random(sizeof broken)] : (char)(32 + random(95));
        void *effect = nullptr;
        const int result = D3DXCreateEffect(device, broken, random(4) ? sizeof broken : 4 + random(sizeof broken - 4), nullptr, nullptr, 0, nullptr, &effect, nullptr);
        if (result) ++refused, wrong += (result != BAD_FILE && result != BAD) || effect;
        else if (effect) ++made, call<2, u32>(effect);
        else ++wrong;
    }
    say(name, made && refused && !wrong);
}
static void damaged_words(void *device) { damaged(device, words_of_effect, "words: damaged ones"); }

} // namespace effects
