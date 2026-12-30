// A small compiled effect (fx_2_0) of the kit's own making, for the kit's tests, a 32-bit and a 64-bit program. Offsets count
// from the third word. Whoever includes this has u32.
#pragma once
namespace effects {

struct Words {
    u32 at[1024], count;
    u32 put(u32 value) { return at[count] = value, count++ * 4; }
    u32 number(float value) { union { float f; u32 u; } bits = {value}; return put(bits.u); }
    void bytes(const void *from, u32 many) // with its length, and filled up to whole words
    {
        put(many);
        unsigned char *to = (unsigned char *)&at[count];
        for (u32 i = 0; i < many; ++i) to[i] = ((const unsigned char *)from)[i];
        count += (many + 3) / 4;
    }
};
static u32 length(const volatile char *text) { u32 n = 0; while (text[n]) ++n; return n + 1; } // volatile: else the compiler asks for strlen

enum : u32 { SCALAR, VECTOR, ROWS, COLUMNS, OBJECT, STRUCT };
enum : u32 { BOOL_TYPE = 1, INT_TYPE, FLOAT_TYPE, STRING_TYPE, TEXTURE2D = 7, SAMPLER2D = 12, PIXEL_SHADER = 15, VERTEX_SHADER };
enum Objects : u32 { NOTHING, LABEL, HINT, PAINT, WORDS, CODE, PASS_VERTEX, PASS_PIXEL, PAINT_NAME, OBJECTS };
enum Parameters : u32 { WORLD, TINT, WEIGHTS, COUNT, ON, LIGHTS, PAINT_PLACE, WORDS_PLACE, PICK, CORNERS, CODE_PLACE, PARAMETERS };

static Words data, lists, file;
static u32 text(const char *t) { const u32 at = data.count * 4; return data.bytes(t, length(t)), at; }
static u32 type(u32 kind, u32 shape, u32 name, u32 semantic, u32 elements, u32 columns = 0, u32 rows = 0)
{
    const u32 at = data.put(kind);
    data.put(shape), data.put(name), data.put(semantic), data.put(elements);
    if (shape < OBJECT) data.put(columns), data.put(rows);
    return at;
}
static u32 here() { return data.count * 4; }
static void parameter(u32 type_place, u32 value, u32 annotations = 0) { lists.put(type_place), lists.put(value), lists.put(0), lists.put(annotations); }

// Shaders that hand their input on, and give one colour.
static const u32 vertex_code[] = {0xfffe0300, 0x0200001f, 0x80000000, 0x900f0000, 0x0200001f, 0x80000000, 0xe00f0000, 0x02000001, 0xe00f0000, 0x90e40000, 0xffff};
static const u32 pixel_code[] = {0xffff0300, 0x02000001, 0x800f0800, 0xa0e40000, 0xffff};

static void write_parameters()
{
    const u32 none = data.put(0);
    u32 t = type(FLOAT_TYPE, ROWS, text("world"), text("World"), 0, 4, 4), v = here();
    for (int i = 0; i < 16; ++i) data.number((float)i);
    parameter(t, v);

    const u32 least = type(FLOAT_TYPE, SCALAR, text("least"), none, 0, 1, 1), least_value = data.number(0.5f);
    const u32 label = type(STRING_TYPE, OBJECT, text("label"), none, 0), label_value = data.put(LABEL);
    t = type(FLOAT_TYPE, VECTOR, text("tint"), text("Diffuse"), 0, 4, 1), v = here();
    for (int i = 1; i < 5; ++i) data.number((float)i / 4);
    parameter(t, v, 2), lists.put(least), lists.put(least_value), lists.put(label), lists.put(label_value);

    t = type(FLOAT_TYPE, SCALAR, text("weights"), none, 3, 1, 1), v = here();
    for (int i = 1; i < 4; ++i) data.number((float)i);
    parameter(t, v);
    t = type(INT_TYPE, SCALAR, text("count"), none, 0, 1, 1), v = data.put(3), parameter(t, v);
    t = type(BOOL_TYPE, SCALAR, text("on"), none, 0, 1, 1), v = data.put(1), parameter(t, v);

    const u32 at = text("at"), power = text("power"), lights = text("lights");
    t = type(0, STRUCT, lights, none, 2), data.put(2);
    type(FLOAT_TYPE, VECTOR, at, none, 0, 3, 1), type(FLOAT_TYPE, SCALAR, power, none, 0, 1, 1), v = here();
    for (int i = 0; i < 8; ++i) data.number((float)(10 + i));
    parameter(t, v);

    t = type(TEXTURE2D, OBJECT, text("paint"), none, 0), v = data.put(PAINT), parameter(t, v);
    t = type(STRING_TYPE, OBJECT, text("words"), none, 0), v = data.put(WORDS), parameter(t, v);

    const u32 texture = type(TEXTURE2D, OBJECT, none, none, 0), texture_value = data.put(PAINT_NAME);
    const u32 whole = type(INT_TYPE, SCALAR, none, none, 0, 1, 1), clamp = data.put(3), linear = data.put(2);
    t = type(SAMPLER2D, OBJECT, text("pick"), none, 0), v = data.put(3);
    const u32 settings[3][4] = {{164, 256, texture, texture_value}, {165, 256, whole, clamp}, {170, 256, whole, linear}};
    for (auto &s : settings) for (u32 word : s) data.put(word);
    parameter(t, v);

    t = type(FLOAT_TYPE, COLUMNS, text("corners"), none, 2, 3, 4), v = here();
    for (int i = 0; i < 24; ++i) data.number((float)i);
    parameter(t, v);
    t = type(VERTEX_SHADER, OBJECT, text("code"), none, 0), v = data.put(CODE), parameter(t, v);
}

static void state(u32 operation, u32 type_place, u32 value) { lists.put(operation), lists.put(0), lists.put(type_place), lists.put(value); }

static void write_techniques()
{
    const u32 none = data.put(0), whole = type(INT_TYPE, SCALAR, none, none, 0, 1, 1), off = data.put(0), one = data.put(1);
    const u32 vertex = type(VERTEX_SHADER, OBJECT, none, none, 0), vertex_value = data.put(PASS_VERTEX);
    const u32 pixel = type(PIXEL_SHADER, OBJECT, none, none, 0), pixel_value = data.put(PASS_PIXEL);
    const u32 hint = type(STRING_TYPE, OBJECT, text("hint"), none, 0), hint_value = data.put(HINT);
    lists.put(text("whole")), lists.put(1), lists.put(1), lists.put(hint), lists.put(hint_value);
    lists.put(text("only")), lists.put(1), lists.put(4), lists.put(hint), lists.put(hint_value);
    state(0, whole, off), state(13, whole, one), state(146, vertex, vertex_value), state(147, pixel, pixel_value);
    lists.put(text("two")), lists.put(0), lists.put(2);
    lists.put(text("a")), lists.put(0), lists.put(1), state(0, whole, one);
    lists.put(text("b")), lists.put(0), lists.put(0);
}

static void small(u32 object, const void *from, u32 many) { lists.put(object), lists.bytes(from, many); }
static void large(u32 technique, u32 owner, u32 setting, u32 kind, const void *from, u32 many)
{
    lists.put(technique), lists.put(owner), lists.put(0), lists.put(setting), lists.put(kind), lists.bytes(from, many);
}

static void write_objects()
{
    lists.put(4), lists.put(3);
    small(LABEL, "Tint", 5), small(HINT, "opaque", 7), small(WORDS, "some words", 11), small(CODE, vertex_code, sizeof vertex_code);
    large(0xffffffff, PICK, 0, 1, "paint", 6);
    large(0, 0, 2, 0, vertex_code, sizeof vertex_code), large(0, 0, 3, 0, pixel_code, sizeof pixel_code);
}

// The bytes of the effect: `file`.
static u32 make()
{
    data.count = lists.count = file.count = 0;
    lists.put(PARAMETERS), lists.put(2), lists.put(0), lists.put(OBJECTS);
    write_parameters(), write_techniques(), write_objects();
    file.put(0xfeff0901), file.put(data.count * 4);
    for (u32 i = 0; i < data.count; ++i) file.put(data.at[i]);
    for (u32 i = 0; i < lists.count; ++i) file.put(lists.at[i]);
    return file.count * 4;
}

} // namespace effects
