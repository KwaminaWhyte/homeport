// ID3DXEffect, the same checks for the kit's own code, a 32-bit and a 64-bit program. Whoever includes this has u32,
// say(text, right) and call<place in the table, result>(object, arguments...).
#pragma once
#include "effect_file.h"
#ifdef CONSTANTS_API // how Windows' own functions are called; the kit's test has its own declarations
extern "C" {
CONSTANTS_API(int) D3DXCreateEffect(void *, const void *, u32, const void *, void *, u32, void *, void **, void **);
CONSTANTS_API(int) D3DXCreateEffectFromFileA(void *, const char *, const void *, void *, u32, void *, void **, void **);
}
#endif
namespace effects {

typedef const char *Handle;
struct Desc { const char *creator; u32 parameters, techniques, functions; };
struct ParameterDesc { const char *name, *semantic; u32 shape, type, rows, columns, elements, annotations, members, flags, bytes; };
struct TechniqueDesc { const char *name; u32 passes, annotations; };
struct PassDesc { const char *name; u32 annotations; const u32 *vertex, *pixel; };
static const int BAD = (int)0x8876086c, BAD_FILE = (int)0x88760b59;
static const Handle none = nullptr;
static bool same(const char *a, const char *b) { if (!a || !b) return false; while (*a && *a == *b) ++a, ++b; return *a == *b; }
static bool are(const float *a, const float *b, u32 count) { for (u32 i = 0; i < count; ++i) if (a[i] != b[i]) return false; return true; }
static Handle named(void *effect, const char *name) { return call<9, Handle>(effect, none, name); }

__attribute__((noinline)) static void names(void *effect)
{
    Desc whole = {};
    say("effect: how much is in it", call<3>(effect, &whole) == 0 && whole.creator && whole.parameters == PARAMETERS && whole.techniques == 2 && whole.functions == 0);
    const Handle world = named(effect, "world"), lights = named(effect, "lights");
    say("effect: a parameter by its name, number and semantic", world && call<8, Handle>(effect, none, 0u) == world && call<10, Handle>(effect, none, "WORLD") == world
        && !named(effect, "nothing") && !call<8, Handle>(effect, none, (u32)PARAMETERS) && !call<10, Handle>(effect, none, "Nothing"));
    const Handle second = call<11, Handle>(effect, lights, 1u);
    const Handle power = call<9, Handle>(effect, second, "power");
    say("effect: elements and members", second && power && named(effect, "lights[1].power") == power && call<8, Handle>(effect, second, 1u) == power
        && !call<11, Handle>(effect, lights, 2u) && !named(effect, "lights[2]") && !named(effect, "lights[]") && !named(effect, "lights[1"));
    const Handle least = call<19, Handle>(effect, "tint", "least");
    say("effect: annotations", least && call<18, Handle>(effect, "tint", 0u) == least && !call<18, Handle>(effect, "tint", 2u) && !call<19, Handle>(effect, world, "least") && named(effect, "tint@least") == least);
    say("effect: no functions", !call<16, Handle>(effect, 0u) && !call<17, Handle>(effect, "main"));
}

__attribute__((noinline)) static void descriptions(void *effect)
{
    ParameterDesc d = {};
    say("effect: a matrix", call<4>(effect, "world", &d) == 0 && same(d.name, "world") && same(d.semantic, "World") && d.shape == ROWS && d.type == FLOAT_TYPE && d.rows == 4 && d.columns == 4
        && d.elements == 0 && d.bytes == 64 && d.annotations == 0);
    say("effect: a vector with annotations", call<4>(effect, "tint", &d) == 0 && d.shape == VECTOR && d.rows == 1 && d.columns == 4 && d.annotations == 2 && d.bytes == 16);
    say("effect: an array", call<4>(effect, "corners", &d) == 0 && d.shape == COLUMNS && d.elements == 2 && d.rows == 4 && d.columns == 3 && d.bytes == 96 && !d.semantic);
    say("effect: structures", call<4>(effect, "lights", &d) == 0 && d.shape == STRUCT && d.members == 2 && d.elements == 2 && d.bytes == 32);
    say("effect: a texture and a text", call<4>(effect, "paint", &d) == 0 && d.shape == OBJECT && d.type == TEXTURE2D && d.bytes == sizeof(void *) && call<4>(effect, "words", &d) == 0 && d.type == STRING_TYPE);
    say("effect: no such parameter", call<4>(effect, "nothing", &d) == BAD && call<4>(effect, none, &d) == BAD);
}

__attribute__((noinline)) static void techniques(void *effect)
{
    const Handle whole = call<12, Handle>(effect, 0u), two = call<13, Handle>(effect, "two");
    TechniqueDesc t = {};
    PassDesc p = {};
    say("effect: techniques", whole && two && call<12, Handle>(effect, 1u) == two && !call<12, Handle>(effect, 2u) && !call<13, Handle>(effect, "three")
        && call<5>(effect, two, &t) == 0 && same(t.name, "two") && t.passes == 2 && t.annotations == 0 && call<5>(effect, "whole", &t) == 0 && t.annotations == 1);
    const Handle only = call<14, Handle>(effect, whole, 0u), b = call<15, Handle>(effect, two, "b");
    say("effect: passes", only && b && b == call<14, Handle>(effect, two, 1u) && !call<14, Handle>(effect, two, 2u) && !call<15, Handle>(effect, two, "only"));
    say("effect: the shaders of a pass", call<6>(effect, only, &p) == 0 && same(p.name, "only") && p.annotations == 1 && p.vertex && *p.vertex == 0xfffe0300 && p.pixel && *p.pixel == 0xffff0300
        && call<6>(effect, b, &p) == 0 && same(p.name, "b") && !p.vertex && !p.pixel);
    const char *hint = nullptr;
    say("effect: what is noted of them", call<51>(effect, call<19, Handle>(effect, whole, "hint"), &hint) == 0 && same(hint, "opaque") && call<18, Handle>(effect, only, 0u));
    say("effect: the technique in use", call<59, Handle>(effect) == whole && call<58>(effect, two) == 0 && call<59, Handle>(effect) == two && call<58>(effect, "whole") == 0
        && call<59, Handle>(effect) == whole && call<58>(effect, "three") == BAD);
}

__attribute__((noinline)) static void single_numbers(void *effect)
{
    float f = 0;
    int i = 0;
    say("effect: SetFloat and GetFloat", call<31>(effect, "count", &f) == 0 && f == 3 && call<30>(effect, "count", 7.75f) == 0 && call<27>(effect, "count", &i) == 0 && i == 7);
    say("effect: SetInt and GetInt", call<26>(effect, "weights[1]", -5) == 0 && call<31>(effect, "weights[1]", &f) == 0 && f == -5 && call<27>(effect, "tint@least", &i) == 0 && i == 0);
    say("effect: SetBool and GetBool", call<23>(effect, "on", &i) == 0 && i == 1 && call<22>(effect, "on", 0) == 0 && call<23>(effect, "on", &i) == 0 && i == 0
        && call<30>(effect, "on", 0.25f) == 0 && call<31>(effect, "on", &f) == 0 && f == 1);
    say("effect: one number for more than one", call<30>(effect, "tint", 1.0f) == BAD && call<31>(effect, "paint", &f) == BAD && call<30>(effect, "nothing", 1.0f) == BAD);
    float row[4] = {9, 9, 9, 9};
    const float two[2] = {20, 21};
    const int ints[3] = {4, 5, 6};
    say("effect: SetFloatArray and GetFloatArray", call<32>(effect, "weights", two, 2u) == 0 && call<33>(effect, "weights", row, 4u) == 0 && row[0] == 20 && row[1] == 21 && row[2] == 3 && row[3] == 9);
    say("effect: SetIntArray and GetBoolArray", call<28>(effect, "weights", ints, 3u) == 0 && call<33>(effect, "weights", row, 3u) == 0 && row[2] == 6 && call<25>(effect, "weights", (int *)row, 1u) == 0 && *(int *)row == 1);
}

__attribute__((noinline)) static void vectors_and_matrices(void *effect)
{
    float v[8] = {}, m[2][16], got[2][16];
    const float four[8] = {1, 2, 3, 4, 5, 6, 7, 8}, cut[4] = {1, 2, 3, 0};
    say("effect: SetVector and GetVector", call<35>(effect, "tint", v) == 0 && v[0] == 0.25f && v[3] == 1 && call<34>(effect, "tint", four) == 0 && call<35>(effect, "tint", v) == 0 && are(v, four, 4));
    say("effect: a vector for a shorter one", call<34>(effect, "lights[0].at", four) == 0 && call<35>(effect, "lights[0].at", v) == 0 && are(v, cut, 4) && call<34>(effect, "world", four) == BAD);
    say("effect: SetVectorArray", call<36>(effect, "weights", four, 2u) == 0 && call<37>(effect, "weights", v, 2u) == 0 && v[0] == 1 && v[1] == 0 && v[4] == 5 && call<36>(effect, "tint", four, 1u) == BAD);
    for (int i = 0; i < 32; ++i) m[i / 16][i % 16] = (float)(100 + i);
    say("effect: GetMatrix", call<39>(effect, "world", got[0]) == 0 && got[0][1] == 1 && got[0][4] == 4);
    say("effect: SetMatrix and GetMatrixTranspose", call<38>(effect, "world", m[0]) == 0 && call<45>(effect, "world", got[0]) == 0 && got[0][1] == 104 && got[0][4] == 101
        && call<44>(effect, "world", got[0]) == 0 && call<39>(effect, "world", got[1]) == 0 && are(got[1], m[0], 16));
    say("effect: SetMatrixArray", call<40>(effect, "corners", m, 2u) == 0 && call<41>(effect, "corners", got, 2u) == 0 && got[1][0] == 116 && got[1][2] == 118 && got[1][3] == 0 && got[1][4] == 120);
    const float *from[2] = {m[1], m[0]};
    float *to[2] = {got[1], got[0]};
    say("effect: matrices by their addresses", call<42>(effect, "corners", from, 2u) == 0 && call<43>(effect, "corners", to, 2u) == 0 && got[1][0] == 116 && got[0][0] == 100
        && call<48>(effect, "corners", from, 1u) == 0 && call<49>(effect, "corners", to, 1u) == 0 && got[1][1] == 117 && call<47>(effect, "corners", got, 1u) == 0 && got[0][1] == 117
        && call<46>(effect, "corners", m, 1u) == 0 && call<39>(effect, "corners[0]", got[0]) == 0 && got[0][1] == 104);
    say("effect: a matrix for what is none", call<38>(effect, "tint", m[0]) == BAD && call<40>(effect, "world", m, 1u) == BAD);
}

struct Light { float at[3], power; };
__attribute__((noinline)) static void whole_values(void *device, void *effect)
{
    Light lights[2] = {}, more[2] = {{{1, 2, 3}, 4}, {{5, 6, 7}, 8}};
    say("effect: GetValue of structures", call<21>(effect, "lights", lights, (u32)sizeof lights) == 0 && lights[1].at[0] == 14 && lights[1].power == 17 && call<21>(effect, "lights", lights, 8u) == BAD);
    float power = 0;
    say("effect: SetValue", call<20>(effect, "lights", more, 0xffffffffu) == 0 && call<31>(effect, "lights[1].power", &power) == 0 && power == 8 && call<20>(effect, "lights", more, 31u) == BAD);
    const char *words = nullptr, *again = nullptr;
    say("effect: a text", call<51>(effect, "words", &words) == 0 && same(words, "some words") && call<50>(effect, "words", "others") == 0 && call<21>(effect, "words", &again, (u32)sizeof again) == 0 && same(again, "others"));
    words = "a third";
    say("effect: a text by SetValue", call<20>(effect, "words", &words, (u32)sizeof words) == 0 && call<51>(effect, "words", &again) == 0 && same(again, "a third") && again != words);

    void *texture = nullptr, *found = (void *)1;
    say("effect: no texture yet", call<53>(effect, "paint", &found) == 0 && !found);
    if (call<23>(device, 4u, 4u, 1u, 0u, 21u, 1u, &texture, nullptr)) return say("effect: a texture to set", false);
    say("effect: SetTexture keeps it", call<52>(effect, "paint", texture) == 0 && call<1, u32>(texture) == 3 && call<2, u32>(texture) == 2);
    say("effect: GetTexture", call<53>(effect, "paint", &found) == 0 && found == texture && call<2, u32>(texture) == 2);
    found = nullptr;
    say("effect: a texture by GetValue", call<21>(effect, "paint", &found, (u32)sizeof found) == 0 && found == texture && call<2, u32>(texture) == 2);
    found = nullptr;
    say("effect: and taken away", call<20>(effect, "paint", &found, (u32)sizeof found) == 0 && call<2, u32>(texture) == 0 && call<52>(effect, "tint", nullptr) == BAD);

    void *shader = nullptr;
    say("effect: a shader that is a parameter", call<55>(effect, "code", &shader) == 0 && shader && call<54>(effect, "code", &found) == BAD);
    u32 bytes = 0;
    if (shader) say("effect: its code", call<4>(shader, nullptr, &bytes) == 0 && bytes == sizeof vertex_code), call<2, u32>(shader);
}

// Files with a few wrong bytes: some still make an effect, and none may do harm.
__attribute__((noinline)) static void damaged(void *device, u32 bytes)
{
    static u32 broken[1024];
    u32 seed = 1, made = 0, refused = 0;
    const auto random = [&](u32 below) { return seed = seed * 1103515245 + 12345, (seed >> 8) % below; };
    for (int round = 0; round < 3000; ++round) {
        for (u32 i = 0; i < file.count; ++i) broken[i] = file.at[i];
        for (u32 i = 0, many = 1 + random(3); i < many; ++i) broken[1 + random(file.count - 1)] = random(2) ? random(64) : seed ^ seed << 13;
        void *effect = nullptr;
        const int result = D3DXCreateEffect(device, broken, random(4) ? bytes : 4 + random(bytes - 4), nullptr, nullptr, 0, nullptr, &effect, nullptr);
        if (result) {
            ++refused;
            if (result != BAD_FILE && result != BAD) say("effect: how a damaged file fails", false);
            if (effect) say("effect: nothing from a damaged file", false);
            continue;
        }
        ++made;
        ParameterDesc d;
        Desc whole = {};
        call<3>(effect, &whole);
        for (u32 i = 0; i < whole.parameters && i < 20; ++i) call<4>(effect, call<8, Handle>(effect, none, i), &d);
        call<9, Handle>(effect, none, "lights[1].power");
        call<2, u32>(effect);
    }
    say("effect: damaged files", made > 100 && refused > 100);
}

static void check(void *device)
{
    const u32 bytes = make();
    void *effect = nullptr, *errors = (void *)1;
    say("effect: from a compiled file", D3DXCreateEffect(device, file.at, bytes, nullptr, nullptr, 0, nullptr, &effect, &errors) == 0 && effect && !errors);
    if (!effect) return;
    names(effect), descriptions(effect), techniques(effect), single_numbers(effect), vectors_and_matrices(effect), whole_values(device, effect);
    void *owner = nullptr;
    say("effect: its device", call<68>(effect, &owner) == 0 && owner == device);
    if (owner) call<2, u32>(owner);
    say("effect: let go", call<2, u32>(effect) == 0);
    say("effect: what is no effect", D3DXCreateEffect(device, vertex_code, sizeof vertex_code, nullptr, nullptr, 0, nullptr, &effect, nullptr) == BAD_FILE && !effect
        && D3DXCreateEffect(device, nullptr, 4, nullptr, nullptr, 0, nullptr, &effect, nullptr) == BAD && D3DXCreateEffectFromFileA(device, "none.fxo", nullptr, nullptr, 0, nullptr, &effect, nullptr) == BAD_FILE);
    damaged(device, bytes);
}

} // namespace effects
