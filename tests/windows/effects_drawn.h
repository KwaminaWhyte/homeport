// Drawing with ID3DXEffect, the same checks for the kit's own code, a 32-bit and a 64-bit program. Whoever includes this has what
// effects.h and drawing_objects.h ask for. OWN_CALL is how Windows calls a method of the program's own.
#pragma once
#include "effect_drawing_file.h"
#include "effects.h"
#ifdef CONSTANTS_API
extern "C" { CONSTANTS_API(int) D3DXCreateEffectPool(void **); }
#endif
#ifndef OWN_CALL
#define OWN_CALL
#endif
namespace effects {

enum : u32 { Z = 7, CULL = 22, ALPHA = 27, SHARED = 1, SAVE_NO_STATE = 1, SAVE_NO_SHADER = 2, SAVE_NO_SAMPLER = 4 };
static u32 state_of(void *device, u32 state) { u32 value = 99; return call<58>(device, state, &value) ? 98 : value; }
static u32 sampler_of(void *device, u32 stage, u32 state) { u32 value = 99; return call<68>(device, stage, state, &value) ? 98 : value; }
static float found[16];
static const float *vertex_constants(void *device, u32 first, u32 count) { return call<95>(device, first, found, count), found; }
static const float *pixel_constants(void *device, u32 first, u32 count) { return call<110>(device, first, found, count), found; }
static bool has_shaders(void *device)
{
    void *vertex = nullptr, *pixel = nullptr;
    call<93>(device, &vertex), call<108>(device, &pixel);
    if (vertex) call<2, u32>(vertex);
    if (pixel) call<2, u32>(pixel);
    return vertex && pixel;
}
static void *texture_of(void *device)
{
    void *texture = nullptr;
    call<64>(device, 0u, &texture);
    if (texture) call<2, u32>(texture);
    return texture;
}
static void quad(void *device)
{
    static const float corners[4][3] = {{-1, 1, 0}, {1, 1, 0}, {-1, -1, 0}, {1, -1, 0}};
    call<89>(device, 2u), call<83>(device, 5u, 2u, (const void *)corners, 12u);
}
static const float LEAVE[8] = {9, 9, 9, 9, 8, 8, 8, 8};
static void settings_before(void *device)
{
    call<57>(device, Z, 1u), call<57>(device, CULL, 3u), call<57>(device, ALPHA, 0u), call<109>(device, 0u, LEAVE, 2u), call<94>(device, 0u, LEAVE, 2u);
    call<69>(device, 0u, 1u, 1u), call<65>(device, 0u, nullptr), call<92>(device, nullptr), call<107>(device, nullptr);
}

__attribute__((noinline)) static void one_pass(void *device, void *effect, void *texture)
{
    u32 passes = 0;
    settings_before(device), call<52>(effect, "picture", texture);
    say("drawing: nothing before Begin", call<64>(effect, 0u) == BAD && call<65>(effect) == BAD && call<66>(effect) == BAD);
    say("drawing: Begin", call<63>(effect, &passes, 0u) == 0 && passes == 1 && state_of(device, Z) == 1 && call<64>(effect, 1u) == BAD && call<64>(effect, 0u) == 0);
    say("drawing: the settings of the pass", state_of(device, Z) == 0 && state_of(device, CULL) == 1 && state_of(device, ALPHA) == 1 && has_shaders(device));
    u32 stage = 99;
    say("drawing: a setting of a texture stage", call<66>(device, 1u, 1u, &stage) == 0 && stage == 1);
    say("drawing: a sampler and its texture", sampler_of(device, 0, 1) == 3 && sampler_of(device, 0, 5) == 1 && sampler_of(device, 0, 6) == 1 && texture_of(device) == texture);
    const float *c = pixel_constants(device, 0, 2);
    say("drawing: constants, and those worked out before", c[0] == 0.25f && c[1] == 0.5f && c[4] == 0.5f && c[5] == 1 && c[6] == 0 && c[7] == 2);
    c = vertex_constants(device, 0, 4), stage = c[0] == 1 && c[1] == 0 && c[15] == 1;
    say("drawing: constants of the vertex shader", stage && vertex_constants(device, 4, 3)[11] == 11);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("drawing: what is drawn", drawing_objects::near_to(32, 32, 0xff80ff00, 2) && drawing_objects::near_to(1, 62, 0xff80ff00, 2));
}

__attribute__((noinline)) static void changes(void *device, void *effect)
{
    const float other[4] = {0.5f, 0, 0.5f, 1};
    float turn[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    call<34>(effect, "tint", other), call<26>(effect, "which", 1), call<38>(effect, "turn", turn), call<22>(effect, "flag", 0);
    say("drawing: a change waits", pixel_constants(device, 0, 1)[0] == 0.25f && state_of(device, CULL) == 1);
    say("drawing: CommitChanges", call<65>(effect) == 0 && pixel_constants(device, 0, 2)[0] == 0.5f && found[4] == 1 && found[6] == 1 && state_of(device, CULL) == 2 && state_of(device, ALPHA) == 0
        && vertex_constants(device, 0, 4)[1] == 5 && found[4] == 2);
    call<52>(effect, "picture", nullptr);
    say("drawing: and a texture", call<65>(effect) == 0 && !texture_of(device));
    say("drawing: everything as it was", call<66>(effect) == 0 && call<67>(effect) == 0 && state_of(device, Z) == 1 && state_of(device, CULL) == 3 && state_of(device, ALPHA) == 0
        && pixel_constants(device, 0, 2)[0] == 9 && found[4] == 8 && vertex_constants(device, 0, 1)[0] == 9 && sampler_of(device, 0, 1) == 1 && !has_shaders(device));
    call<63>(effect, nullptr, SAVE_NO_STATE), call<64>(effect, 0u), call<66>(effect), call<67>(effect);
    say("drawing: nothing is kept when the program says so", state_of(device, Z) == 0 && has_shaders(device));
    settings_before(device);
    call<63>(effect, nullptr, SAVE_NO_SHADER | SAVE_NO_SAMPLER), call<64>(effect, 0u), call<66>(effect), call<67>(effect);
    say("drawing: or no shaders and samplers", state_of(device, Z) == 1 && has_shaders(device) && sampler_of(device, 0, 1) == 3 && pixel_constants(device, 0, 1)[0] == 0.5f);
}

__attribute__((noinline)) static void chosen(void *device, void *effect)
{
    Handle next = nullptr;
    const Handle paint = call<13, Handle>(effect, "paint"), other = call<13, Handle>(effect, "chosen");
    say("drawing: techniques that can be used", call<60>(effect, none) == 0 && call<60>(effect, "chosen") == 0 && call<61>(effect, none, &next) == 0 && next == paint
        && call<61>(effect, paint, &next) == 0 && next == other && call<61>(effect, other, &next) == 0 && !next);
    say("drawing: which parameters are used", call<62>(effect, "gain", none) && call<62>(effect, "which", none) && call<62>(effect, "picture", none) && call<62>(effect, "flag", "paint")
        && call<62>(effect, "bones[1]", none) && !call<62>(effect, "loose", none) && call<62>(effect, "gain", "chosen") && call<62>(effect, "shaders", "chosen"));
    const float turn[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, tint[4] = {1, 0, 0, 0};
    call<38>(effect, "turn", turn), call<34>(effect, "tint", tint), call<26>(effect, "which", 0), call<58>(effect, other);
    settings_before(device), call<57>(device, Z, 0u);
    call<63>(effect, nullptr, 0u), call<64>(effect, 0u);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("drawing: the first shader of an array", drawing_objects::is(32, 32, 0xffffffff));
    call<26>(effect, "which", 1), call<65>(effect);
    drawing_objects::begin(device), quad(device), drawing_objects::finish(device);
    say("drawing: and the second", drawing_objects::nothing());
    call<66>(effect), call<67>(effect), call<58>(effect, paint);
}

// What End puts back is found out once: it must hold what a later choice or a wider range sends.
__attribute__((noinline)) static void put_back(void *device, void *effect)
{
    void *copy = nullptr;
    if (call<77>(effect, device, &copy) || !copy) return say("put back: a copy", false);
    call<26>(copy, "which", 0), call<30>(copy, "gain", 6.0f), call<56>(copy, "bones", 1u, 2u);
    static const char *const both[] = {"chosen", "paint"};
    for (const char *technique : both) call<58>(copy, technique), call<63>(copy, nullptr, 0u), call<67>(copy);
    settings_before(device), call<109>(device, 5u, LEAVE, 1u), call<94>(device, 4u, LEAVE, 2u), call<94>(device, 6u, LEAVE, 1u);
    call<26>(copy, "which", 1), call<56>(copy, "bones", 0u, 3u);
    call<58>(copy, "chosen"), call<63>(copy, nullptr, 0u), call<64>(copy, 0u);
    say("put back: the other shader's constant is set", pixel_constants(device, 5, 1)[0] == 6);
    call<66>(copy), call<67>(copy);
    say("put back: and as it was", pixel_constants(device, 5, 1)[0] == 9);
    call<58>(copy, "paint"), call<63>(copy, nullptr, 0u), call<64>(copy, 0u);
    say("put back: the whole array is set", vertex_constants(device, 4, 3)[0] != 9 && found[8] != 9);
    call<66>(copy), call<67>(copy), vertex_constants(device, 4, 3);
    say("put back: and as it was too", found[0] == 9 && found[4] == 8 && found[8] == 9);
    call<2, u32>(copy);
}

__attribute__((noinline)) static void raw_values(void *device, void *effect)
{
    const float raw[8] = {21, 22, 23, 24, 31, 32, 33, 34};
    float got[16] = {};
    say("effect: SetRawValue of a matrix, by columns", call<78>(effect, "turn", raw, 16u, 16u) == 0 && call<39>(effect, "turn", got) == 0 && got[0] == 1 && got[1] == 21 && got[5] == 22 && got[13] == 24);
    say("effect: SetRawValue of an array", call<78>(effect, "bones", raw, 16u, 32u) == 0 && call<37>(effect, "bones", got, 3u) == 0 && got[3] == 3 && got[4] == 21 && got[8] == 31 && call<78>(effect, "bones", raw, 32u, 32u) == BAD);
    settings_before(device), call<94>(device, 4u, LEAVE, 2u), call<94>(device, 6u, LEAVE, 1u);
    say("effect: SetArrayRange", call<56>(effect, "bones", 1u, 2u) == 0 && call<56>(effect, "tint", 0u, 1u) == BAD);
    call<63>(effect, nullptr, 0u), call<64>(effect, 0u), vertex_constants(device, 4, 3);
    say("effect: only those go to the device", found[0] == 9 && found[4] == 21 && found[8] == 9);
    call<66>(effect), call<67>(effect), call<56>(effect, "bones", 0u, 3u);
}

__attribute__((noinline)) static void blocks(void *effect, void *texture)
{
    float gain = 0;
    void *now = nullptr;
    call<30>(effect, "gain", 3.0f), call<52>(effect, "picture", nullptr);
    say("effect: a parameter block", call<73>(effect) == 0 && call<73>(effect) == BAD);
    call<30>(effect, "gain", 4.0f), call<30>(effect, "gain", 5.0f), call<52>(effect, "picture", texture);
    const Handle block = call<74, Handle>(effect);
    say("effect: it keeps the changes for later", block && !call<74, Handle>(effect) && call<31>(effect, "gain", &gain) == 0 && gain == 3 && call<53>(effect, "picture", &now) == 0 && !now);
    say("effect: ApplyParameterBlock", call<75>(effect, block) == 0 && call<31>(effect, "gain", &gain) == 0 && gain == 5 && call<53>(effect, "picture", &now) == 0 && now == texture);
    if (now) call<2, u32>(now);
    say("effect: DeleteParameterBlock", call<76>(effect, block) == 0 && call<75>(effect, block) == BAD && call<76>(effect, block) == BAD && call<76>(effect, none) == BAD);
}

__attribute__((noinline)) static void pools_and_copies(void *device, void *effect, void *texture)
{
    void *pool = nullptr, *same_pool = nullptr, *one = nullptr, *two = nullptr, *copy = nullptr;
    float v[4] = {};
    const float tint[4] = {4, 3, 2, 1};
    const u32 bytes = make_drawing(SHARED);
    say("effect: a pool", D3DXCreateEffectPool(&pool) == 0 && pool);
    say("effect: two effects in it", D3DXCreateEffect(device, file.at, bytes, nullptr, nullptr, 0, pool, &one, nullptr) == 0 && call<34>(one, "tint", tint) == 0 && call<52>(one, "picture", texture) == 0
        && D3DXCreateEffect(device, file.at, bytes, nullptr, nullptr, 0, pool, &two, nullptr) == 0);
    if (!one || !two) return;
    say("effect: they share a parameter", call<35>(two, "tint", v) == 0 && are(v, tint, 4) && call<30>(two, "gain", 7.0f) == 0 && call<34>(two, "tint", LEAVE) == 0 && call<35>(one, "tint", v) == 0 && v[0] == 9
        && call<31>(one, "gain", v) == 0 && v[0] == 2);
    say("effect: its pool", call<57>(one, &same_pool) == 0 && same_pool == pool && call<57>(effect, &same_pool) == 0 && !same_pool);
    call<2, u32>(pool);
    say("effect: one ends", call<2, u32>(one) == 0 && call<53>(two, "picture", &one) == 0 && one == texture);
    if (one) call<2, u32>(one);
    call<30>(effect, "gain", 6.0f), call<58>(effect, "chosen");
    say("effect: CloneEffect", call<77>(effect, device, &copy) == 0 && copy && call<31>(copy, "gain", v) == 0 && v[0] == 6 && call<59, Handle>(copy) == call<13, Handle>(copy, "chosen"));
    call<58>(effect, "paint");
    if (copy) say("effect: the copy is on its own", call<30>(copy, "gain", 1.0f) == 0 && call<31>(effect, "gain", v) == 0 && v[0] == 6 && call<2, u32>(copy) == 0);
    say("effect: the other ends", call<2, u32>(two) == 0);
}

// The program's own object that gets the settings.
struct Manager { const void *table; u32 count, states, samplers, textures, shaders, stages, constants; float last[4]; void *texture; u32 cull; };
static int OWN_CALL m_query(Manager *, const void *, void **out) { return *out = nullptr, (int)0x80004002; }
static u32 OWN_CALL m_add(Manager *m) { return ++m->count; }
static u32 OWN_CALL m_release(Manager *m) { return --m->count; }
static int OWN_CALL m_two(Manager *, u32, u32) { return 0; }
static int OWN_CALL m_one(Manager *, u32) { return 0; }
static int OWN_CALL m_render(Manager *m, u32 state, u32 value) { if (state == CULL) m->cull = value; return ++m->states, 0; }
static int OWN_CALL m_texture(Manager *m, u32 stage, void *texture) { return ++m->textures, m->texture = stage ? nullptr : texture, 0; }
static int OWN_CALL m_stage(Manager *m, u32, u32, u32) { return ++m->stages, 0; }
static int OWN_CALL m_sampler(Manager *m, u32, u32, u32) { return ++m->samplers, 0; }
static int OWN_CALL m_float(Manager *, float) { return 0; }
static int OWN_CALL m_shader(Manager *m, void *shader) { return m->shaders += shader != nullptr, 0; }
static int OWN_CALL m_vertex(Manager *m, u32, const float *, u32 count) { return m->constants += count, 0; }
static int OWN_CALL m_pixel(Manager *m, u32 first, const float *from, u32 count)
{
    m->constants += count;
    for (u32 i = 0; first == 1 && i < 4; ++i) m->last[i] = from[i];
    return 0;
}
__attribute__((noinline)) static void managed(void *device, void *effect, void *texture)
{
    static const void *table[21] = {(void *)m_query, (void *)m_add, (void *)m_release, (void *)m_two, (void *)m_one, (void *)m_two, (void *)m_two, (void *)m_render, (void *)m_texture, (void *)m_stage,
        (void *)m_sampler, (void *)m_float, (void *)m_one, (void *)m_shader, (void *)m_vertex, (void *)m_vertex, (void *)m_vertex, (void *)m_shader, (void *)m_pixel, (void *)m_pixel, (void *)m_pixel};
    Manager manager = {table, 1, 0, 0, 0, 0, 0, 0, {}, nullptr, 0};
    const float tint[4] = {1, 2, 3, 4};
    void *same_one = nullptr;
    settings_before(device);
    call<34>(effect, "tint", tint), call<30>(effect, "gain", 2.0f), call<52>(effect, "picture", texture), call<26>(effect, "which", 1);
    say("manager: SetStateManager", call<71>(effect, &manager) == 0 && manager.count == 2 && call<72>(effect, &same_one) == 0 && same_one == &manager && manager.count == 3);
    manager.count = 2;
    call<63>(effect, nullptr, 0u), call<64>(effect, 0u);
    say("manager: it gets the settings", manager.states == 3 && manager.cull == 2 && manager.stages == 1 && manager.samplers == 3 && manager.shaders == 2);
    say("manager: a texture", manager.textures == 1 && manager.texture == texture);
    say("manager: constants", manager.constants == 9 && manager.last[0] == 2 && manager.last[3] == 8);
    say("manager: the device gets nothing", state_of(device, Z) == 1 && !texture_of(device) && !has_shaders(device) && pixel_constants(device, 0, 1)[0] == 9);
    call<66>(effect), call<67>(effect);
    say("manager: taken away", call<71>(effect, nullptr) == 0 && manager.count == 1 && call<72>(effect, &same_one) == 0 && !same_one);
}

static void check_drawing(void *device)
{
    const u32 bytes = make_drawing(0);
    void *effect = nullptr, *texture = nullptr;
    drawing_objects::Bits bits = {};
    say("drawing: an effect", D3DXCreateEffect(device, file.at, bytes, nullptr, nullptr, 0, nullptr, &effect, nullptr) == 0 && effect);
    say("drawing: a white texture", call<23>(device, 2u, 2u, 1u, 0u, 21u, 1u, &texture, nullptr) == 0 && call<19>(texture, 0u, &bits, nullptr, 0u) == 0);
    if (!effect || !texture || !bits.bits) return;
    for (int i = 0; i < 4; ++i) ((u32 *)(bits.bits + i / 2 * bits.pitch))[i % 2] = 0xffffffff;
    call<20>(texture, 0u);
    one_pass(device, effect, texture), changes(device, effect), chosen(device, effect), put_back(device, effect), raw_values(device, effect), blocks(effect, texture), managed(device, effect, texture), pools_and_copies(device, effect, texture);
    say("drawing: a lost device", call<69>(effect) == 0 && call<70>(effect) == 0 && call<63>(effect, nullptr, 0u) == 0 && call<64>(effect, 0u) == 0 && call<66>(effect) == 0 && call<67>(effect) == 0);
    settings_before(device);
    say("drawing: let go", call<2, u32>(effect) == 0 && call<2, u32>(texture) == 0);
    damaged(device, make_drawing(0));
}

} // namespace effects
