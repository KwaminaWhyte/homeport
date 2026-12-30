// A compiled effect that draws, of the kit's own making: shaders with tables of constants, one with a preshader, settings that
// are expressions, and a shader chosen from an array.
#pragma once
#include "effect_file.h"
namespace effects {

enum : u32 { COMMENT = 0xfffe, TABLE_TAG = 0x42415443, PRESHADER_TAG = 0x53455250, OUTPUTS_TAG = 0x49535250, NUMBERS_TAG = 0x54494c43, CODE_TAG = 0x434c5846, OVER = 0xffff };
enum : u32 { VERTEX_3 = 0xfffe0300, PIXEL_3 = 0xffff0300, PRESHADER_2 = 0x46580201, EXPRESSION_2 = 0x46580200, FLOATS = 2, SAMPLERS = 3 };
enum DrawObjects : u32 { NO_OBJECT, PICTURE, ANY_PICTURE, SHADER_A, SHADER_B, DRAW_VERTEX, DRAW_PIXEL, NOTHING_YET, DRAW_OBJECTS };
enum DrawParameters : u32 { D_TINT, D_GAIN, D_TURN, D_WHICH, D_FLAG, D_BONES, D_PICTURE, D_PICK, D_SHADERS, D_LOOSE, DRAW_PARAMETERS };

static u32 open(Words &w, u32 tag) { const u32 at = w.count; return w.put(0), w.put(tag), at; }
static void close(Words &w, u32 at) { w.at[at] = COMMENT | (w.count - at - 1) << 16; }
struct Constant { const char *name; u32 set, index, count, shape, kind, rows, columns, elements; };
static void table(Words &w, u32 version, const Constant *all, u32 many)
{
    const u32 comment = open(w, TABLE_TAG), start = w.count;
    const auto place = [&] { return (w.count - start) * 4; };
    const auto name = [&](const char *text) {
        const u32 at = place(), n = length(text);
        unsigned char *to = (unsigned char *)&w.at[w.count];
        for (u32 i = 0; i < n; ++i) to[i] = (unsigned char)text[i];
        w.count += (n + 3) / 4;
        return at;
    };
    w.put(28), w.put(0), w.put(version), w.put(many), w.put(28), w.put(0), w.put(0);
    const u32 infos = w.count;
    for (u32 i = 0; i < many * 5; ++i) w.put(0);
    for (u32 i = 0; i < many; ++i) {
        const Constant &c = all[i];
        w.at[infos + i * 5] = name(c.name), w.at[infos + i * 5 + 1] = c.set | c.index << 16, w.at[infos + i * 5 + 2] = c.count, w.at[infos + i * 5 + 3] = place();
        w.put(c.shape | c.kind << 16), w.put(c.rows | c.columns << 16), w.put(c.elements), w.put(0);
    }
    w.at[start + 1] = place(), w.put(0x74696b); // "kit"
    close(w, comment);
}
static void numbers(Words &w, const double *all, u32 many)
{
    const u32 at = open(w, NUMBERS_TAG);
    w.put(many);
    for (u32 i = 0; i < many; ++i) { union { double d; u32 u[2]; } bits = {all[i]}; w.put(bits.u[0]), w.put(bits.u[1]); }
    close(w, at);
}
static void add(Words &w, const u32 *all, u32 many) { for (u32 i = 0; i < many; ++i) w.put(all[i]); }
#define ADD(w, ...) [&] { static const u32 all[] = {__VA_ARGS__}; add(w, all, sizeof all / 4); }()

// position * turn, and three bones that it reads in name alone
static void drawing_vertex(Words &w)
{
    static const Constant all[] = {{"bones", FLOATS, 4, 3, VECTOR, FLOAT_TYPE, 1, 4, 3}, {"turn", FLOATS, 0, 4, COLUMNS, FLOAT_TYPE, 4, 4, 1}};
    w.put(VERTEX_3), table(w, VERTEX_3, all, 2);
    ADD(w, 0x0200001f, 0x80000000, 0x900f0000, 0x0200001f, 0x80000000, 0xe00f0000, 0x03000014, 0xe00f0000, 0x90e40000, 0xa0e40000, OVER);
}
// tex2D(pick, tint) * c1, where c1 is tint * gain, worked out before
static void drawing_pixel(Words &w)
{
    static const Constant own[] = {{"pick", SAMPLERS, 0, 1, OBJECT, SAMPLER2D, 1, 1, 1}, {"tint", FLOATS, 0, 1, VECTOR, FLOAT_TYPE, 1, 4, 1}};
    static const Constant before[] = {{"gain", FLOATS, 1, 1, SCALAR, FLOAT_TYPE, 1, 1, 1}, {"tint", FLOATS, 0, 1, VECTOR, FLOAT_TYPE, 1, 4, 1}};
    w.put(PIXEL_3), table(w, PIXEL_3, own, 2);
    const u32 whole = open(w, PRESHADER_TAG);
    w.put(PRESHADER_2), table(w, PRESHADER_2, before, 2);
    u32 at = open(w, OUTPUTS_TAG);
    ADD(w, 1, 0, 0, 2, 0, 0, 1, 1, 1, 0, 0), close(w, at);
    const double none = 0;
    numbers(w, &none, 1);
    at = open(w, CODE_TAG);
    ADD(w, 2, 0xa0500004, 2, 0, 2, 4, 0, 2, 0, 0, 7, 0, 0x10000004, 1, 0, 7, 0, 0, 4, 4, 0xf0f0f0f0, 0x0f0f0f0f), close(w, at);
    w.put(OVER), close(w, whole);
    ADD(w, 0x0200001f, 0x90000000, 0xa00f0800, 0x02000001, 0x800f0001, 0xa0e40000, 0x03000042, 0x800f0000, 0x80e40001, 0xa0e40800, 0x03000005, 0x800f0800, 0x80e40000, 0xa0e40001, OVER);
}
static void plain_pixel(Words &w, u32 swizzle, u32 constants) // one part of tint in all four; the second has gain too, in name alone
{
    static const Constant all[] = {{"tint", FLOATS, 0, 1, VECTOR, FLOAT_TYPE, 1, 4, 1}, {"gain", FLOATS, 5, 1, SCALAR, FLOAT_TYPE, 1, 1, 1}};
    w.put(PIXEL_3), table(w, PIXEL_3, all, constants), w.put(0x02000001), w.put(0x800f0800), w.put(0xa0000000 | swizzle << 16), w.put(OVER);
}
static void expression(Words &w, double more) // which + more
{
    static const Constant all[] = {{"which", FLOATS, 0, 1, SCALAR, INT_TYPE, 1, 1, 1}};
    w.put(EXPRESSION_2), table(w, EXPRESSION_2, all, 1), numbers(w, &more, 1);
    const u32 at = open(w, CODE_TAG);
    ADD(w, 1, 0x20400001, 2, 0, 2, 0, 0, 1, 0, 0, 4, 0, 0xf0f0f0f0, 0x0f0f0f0f), close(w, at);
    w.put(OVER);
}

static void drawing_parameters(u32 shared)
{
    const u32 none = data.put(0);
    const auto last_flags = [&](u32 flags) { lists.at[lists.count - 2] = flags; };
    u32 t = type(FLOAT_TYPE, VECTOR, text("tint"), none, 0, 4, 1), v = here();
    data.number(0.25f), data.number(0.5f), data.number(0), data.number(1), parameter(t, v), last_flags(shared);
    t = type(FLOAT_TYPE, SCALAR, text("gain"), none, 0, 1, 1), v = data.number(2), parameter(t, v);
    t = type(FLOAT_TYPE, ROWS, text("turn"), none, 0, 4, 4), v = here();
    for (int i = 0; i < 16; ++i) data.number(i % 5 ? 0.0f : 1.0f);
    parameter(t, v);
    t = type(INT_TYPE, SCALAR, text("which"), none, 0, 1, 1), v = data.put(0), parameter(t, v);
    t = type(BOOL_TYPE, SCALAR, text("flag"), none, 0, 1, 1), v = data.put(1), parameter(t, v);
    t = type(FLOAT_TYPE, VECTOR, text("bones"), none, 3, 4, 1), v = here();
    for (int i = 0; i < 12; ++i) data.number((float)i);
    parameter(t, v);
    t = type(TEXTURE2D, OBJECT, text("picture"), none, 0), v = data.put(PICTURE), parameter(t, v), last_flags(shared);
    const u32 texture = type(TEXTURE2D, OBJECT, none, none, 0), texture_value = data.put(ANY_PICTURE);
    const u32 whole = type(INT_TYPE, SCALAR, none, none, 0, 1, 1), clamp = data.put(3), point = data.put(1);
    t = type(SAMPLER2D, OBJECT, text("pick"), none, 0), v = data.put(4);
    const u32 settings[4][4] = {{164, 256, texture, texture_value}, {165, 256, whole, clamp}, {169, 256, whole, point}, {170, 256, whole, point}};
    for (auto &s : settings) for (u32 word : s) data.put(word);
    parameter(t, v);
    t = type(PIXEL_SHADER, OBJECT, text("shaders"), none, 2), v = data.put(SHADER_A), data.put(SHADER_B), parameter(t, v);
    t = type(FLOAT_TYPE, SCALAR, text("loose"), none, 0, 1, 1), v = data.number(5), parameter(t, v);
}

static void drawing_techniques()
{
    const u32 none = data.put(0), whole = type(INT_TYPE, SCALAR, none, none, 0, 1, 1), zero = data.put(0), one = data.put(1);
    const u32 vertex = type(VERTEX_SHADER, OBJECT, none, none, 0), vertex_value = data.put(DRAW_VERTEX);
    const u32 pixel = type(PIXEL_SHADER, OBJECT, none, none, 0), pixel_value = data.put(DRAW_PIXEL), later = data.put(NOTHING_YET);
    lists.put(text("paint")), lists.put(0), lists.put(1), lists.put(text("p")), lists.put(0), lists.put(6);
    state(0, whole, zero), state(8, whole, zero), state(13, whole, zero), state(146, vertex, vertex_value), state(147, pixel, pixel_value);
    lists.put(103), lists.put(1), lists.put(whole), lists.put(one); // COLOROP of stage 1
    lists.put(text("chosen")), lists.put(0), lists.put(1), lists.put(text("p")), lists.put(0), lists.put(3);
    state(8, whole, one), state(146, vertex, vertex_value), state(147, pixel, later);
}

static u32 make_drawing(u32 shared)
{
    static Words part;
    data.count = lists.count = file.count = 0;
    lists.put(DRAW_PARAMETERS), lists.put(2), lists.put(0), lists.put(DRAW_OBJECTS);
    drawing_parameters(shared), drawing_techniques();
    lists.put(2), lists.put(7);
    for (u32 i = 0; i < 2; ++i) part.count = 0, plain_pixel(part, i * 0x55, 1 + i), small(SHADER_A + i, part.at, part.count * 4);
    large(0xffffffff, D_PICK, 0, 1, "picture", 8);
    part.count = 0, expression(part, 1), large(0, 0, 1, 0, part.at, part.count * 4);
    large(0, 0, 2, 1, "flag", 5);
    part.count = 0, drawing_vertex(part), large(0, 0, 3, 0, part.at, part.count * 4), large(1, 0, 1, 0, part.at, part.count * 4);
    part.count = 0, drawing_pixel(part), large(0, 0, 4, 0, part.at, part.count * 4);
    part.count = 0, part.bytes("shaders", 8), expression(part, 0), large(1, 0, 2, 2, part.at, part.count * 4);
    file.put(0xfeff0901), file.put(data.count * 4);
    add(file, data.at, data.count), add(file, lists.at, lists.count);
    return file.count * 4;
}

} // namespace effects
