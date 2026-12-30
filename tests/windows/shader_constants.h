// ID3DXConstantTable, the same checks for the kit's own code, a 32-bit and a 64-bit program. Whoever includes this has u32, u16,
// say(text, right) and call<place in the table, result>(object, arguments...).
#pragma once
#ifdef CONSTANTS_API // how Windows' own functions are called; the kit's test has its own declarations
extern "C" {
CONSTANTS_API(int) D3DXGetShaderConstantTable(const u32 *, void **);
CONSTANTS_API(int) D3DXFindShaderComment(const u32 *, u32, const void **, u32 *);
CONSTANTS_API(u32) D3DXGetShaderSize(const u32 *);
CONSTANTS_API(u32) D3DXGetShaderVersion(const u32 *);
CONSTANTS_API(const char *) D3DXGetPixelShaderProfile(void *);
CONSTANTS_API(int) D3DXCreateBuffer(u32, void **);
}
#endif
namespace shader_constants {

enum { VIEW, BONES, TINT, WEIGHTS, LIGHTS, LOOPS, LOOPS_TOO, FLAGS, PAINT, CUT, CONSTANTS };
struct Info { u32 name; u16 set, index, count, reserved; u32 type, value; };
struct Type { u16 kind, type, rows, columns, elements, members; u32 list; };
struct Member { u32 name, type; };
// A shader with nothing but its table, as Microsoft's compiler lays it out: every place counts from `size`.
struct Shader {
    u32 version, comment, ctab;
    u32 size, creator, table_version, constants, infos, flags, target;
    Info info[CONSTANTS];
    Type matrix, turned, vector, numbers, light, whole, switches, sampler, two_rows, point, number;
    Member members[2];
    float tint[4];
    char names[CONSTANTS][12], member_names[2][8], maker[8];
    u32 end;
};
#define PLACE(part) (u32)(__builtin_offsetof(Shader, part) - 12)
static Shader make(u32 version)
{
    Shader s = {};
    s.version = s.table_version = version, s.ctab = 0x42415443, s.end = 0xffff;
    s.comment = 0xfffe | (u32)(sizeof(Shader) / 4 - 3) << 16;
    s.size = 28, s.creator = s.target = PLACE(maker), s.constants = CONSTANTS, s.infos = PLACE(info);
    static const char names[CONSTANTS][12] = {"view", "bones", "tint", "weights", "lights", "loops", "loops", "flags", "paint", "cut"};
    static const Info infos[CONSTANTS] = {{0, 2, 0, 4, 0, PLACE(matrix), 0}, {0, 2, 4, 6, 0, PLACE(turned), 0}, {0, 2, 10, 1, 0, PLACE(vector), PLACE(tint)}, {0, 2, 11, 3, 0, PLACE(numbers), 0},
        {0, 2, 14, 4, 0, PLACE(light), 0}, {0, 1, 1, 1, 0, PLACE(whole), 0}, {0, 2, 18, 1, 0, PLACE(whole), 0}, {0, 0, 3, 2, 0, PLACE(switches), 0}, {0, 3, 5, 1, 0, PLACE(sampler), 0},
        {0, 2, 19, 2, 0, PLACE(two_rows), 0}};
    for (u32 i = 0; i < CONSTANTS; ++i) {
        s.info[i] = infos[i], s.info[i].name = PLACE(names) + i * 12;
        for (int j = 0; j < 12; ++j) s.names[i][j] = names[i][j];
    }
    s.matrix = {3, 3, 4, 4, 1, 0, 0}, s.turned = {3, 3, 4, 3, 2, 0, 0}, s.vector = {1, 3, 1, 4, 1, 0, 0}, s.numbers = {0, 3, 1, 1, 3, 0, 0};
    s.light = {5, 0, 1, 4, 2, 2, PLACE(members)}, s.whole = {0, 2, 1, 1, 1, 0, 0}, s.switches = {0, 1, 1, 1, 2, 0, 0}, s.sampler = {4, 12, 1, 1, 1, 0, 0};
    s.two_rows = {2, 3, 4, 4, 1, 0, 0}, s.point = {1, 3, 1, 3, 1, 0, 0}, s.number = {0, 3, 1, 1, 1, 0, 0};
    s.members[0] = {PLACE(member_names), PLACE(point)}, s.members[1] = {PLACE(member_names) + 8, PLACE(number)};
    for (int i = 0; i < 4; ++i) s.tint[i] = (float)(i + 1) / 4, s.member_names[0][i] = "at"[i > 2 ? 2 : i];
    for (int i = 0; i < 6; ++i) s.member_names[1][i] = "power"[i], s.maker[i] = "maker"[i];
    return s;
}
#undef PLACE

struct TableDesc { const char *creator; u32 version, constants; };
struct ConstantDesc { const char *name; u32 set, index, count, kind, type, rows, columns, elements, members, bytes; const void *value; };
static bool same(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }

// What the device has in so many registers from this one on.
static float registers[128];
static bool has(void *device, bool pixel, u32 first, u32 count, const float *wanted)
{
    if (pixel ? call<110>(device, first, registers, count) : call<95>(device, first, registers, count)) return false;
    for (u32 i = 0; i < count * 4; ++i) if (registers[i] != wanted[i]) return false;
    return true;
}
static void clear(void *device, bool pixel)
{
    static float all[128];
    for (int i = 0; i < 128; ++i) all[i] = 9;
    if (pixel) call<109>(device, 0u, all, 32u); else call<94>(device, 0u, all, 32u);
}

static void check_shader(void *device, bool pixel)
{
    static Shader shader;
    shader = make(pixel ? 0xffff0300 : 0xfffe0300);
    const u32 *code = &shader.version;
    const void *found = nullptr;
    void *table = nullptr;
    u32 bytes = 0;
    say("the size and version of a shader", D3DXGetShaderSize(code) == sizeof shader && D3DXGetShaderVersion(code) == shader.version);
    say("a comment in it", D3DXFindShaderComment(code, 0x42415443, &found, &bytes) == 0 && found == &shader.size && bytes == sizeof shader - 16);
    say("one that it does not have", D3DXFindShaderComment(code, 0x47554244, &found, &bytes) == 1 && !found && !bytes);
    say("the table of its constants", D3DXGetShaderConstantTable(code, &table) == 0 && table);
    if (!table) return;
    TableDesc whole = {};
    say("what it says of itself", call<5>(table, &whole) == 0 && whole.version == shader.version && whole.constants == CONSTANTS && same(whole.creator, "maker") && call<4, u32>(table) == bytes + sizeof shader - 16);
    say("its bytes", call<3, const u32 *>(table)[0] == 28);

    using Handle = const char *;
    const Handle none = nullptr, view = call<9, Handle>(table, none, "view"), bones = call<9, Handle>(table, none, "bones"), lights = call<9, Handle>(table, none, "lights");
    say("a constant by its name and by its number", view && call<8, Handle>(table, none, 0u) == view && call<8, Handle>(table, none, 1u) == bones && !call<8, Handle>(table, none, (u32)CONSTANTS)
        && !call<9, Handle>(table, none, "nothing"));
    ConstantDesc d = {}, two[2] = {};
    u32 count = 1;
    say("a matrix", call<6>(table, view, &d, &count) == 0 && count == 1 && same(d.name, "view") && d.set == 2 && d.index == 0 && d.count == 4 && d.kind == 3 && d.type == 3 && d.rows == 4 && d.columns == 4
        && d.elements == 1 && d.bytes == 64 && !d.value);
    say("an array", call<6>(table, bones, &d, &count) == 0 && d.elements == 2 && d.columns == 3 && d.bytes == 96);
    const Handle second = call<10, Handle>(table, bones, 1u);
    say("its second element", second && call<6>(table, second, &d, &count) == 0 && d.elements == 1 && d.index == 7 && d.count == 3 && d.bytes == 48 && !call<10, Handle>(table, bones, 2u)
        && call<9, Handle>(table, none, "bones[1]") == second);
    const Handle power = call<9, Handle>(table, none, "lights[1].power");
    say("a member of a structure in an array", power && call<6>(table, power, &d, &count) == 0 && same(d.name, "power") && d.index == 17 && d.count == 1 && d.kind == 0 && d.bytes == 4
        && call<8, Handle>(table, call<10, Handle>(table, lights, 1u), 1u) == power && call<9, Handle>(table, call<10, Handle>(table, lights, 1u), "power") == power);
    say("the structures", call<6>(table, lights, &d, &count) == 0 && d.kind == 5 && d.members == 2 && d.elements == 2 && d.bytes == 32);
    count = 2;
    say("one name in registers of two kinds", call<6>(table, "loops", &two[0], &count) == 0 && count == 2 && two[0].set == 1 && two[1].set == 2 && two[1].index == 18);
    say("a sampler", call<7, u32>(table, "paint") == 5 && call<7, u32>(table, "view") == ~0u);
    say("a default value", call<6>(table, "tint", &d, (u32 *)nullptr) == 0 && d.value && *(const float *)d.value == 0.25f);

    clear(device, pixel);
    float m[2][16];
    for (int i = 0; i < 32; ++i) m[i / 16][i % 16] = (float)i;
    const float turned[16] = {0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15};
    say("SetMatrix: a column in each register", call<21>(table, device, view, (const float *)m[0]) == 0 && has(device, pixel, 0, 4, turned));
    say("SetMatrixTranspose", call<24>(table, device, view, &m[0]) == 0 && has(device, pixel, 0, 4, m[0]));
    const float both[24] = {0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 16, 20, 24, 28, 17, 21, 25, 29, 18, 22, 26, 30};
    say("SetMatrixArray: three columns each", call<22>(table, device, bones, &m[0], 2u) == 0 && has(device, pixel, 4, 6, both));
    clear(device, pixel);
    const void *pointers[2] = {&m[0], &m[1]};
    say("SetMatrixPointerArray", call<23>(table, device, "bones", pointers, 2u) == 0 && has(device, pixel, 4, 6, both));
    say("SetMatrixTransposePointerArray", call<26>(table, device, bones, pointers, 2u) == 0 && has(device, pixel, 7, 3, m[1]));
    clear(device, pixel);
    say("SetMatrixTransposeArray, of one", call<25>(table, device, bones, &m[0], 1u) == 0 && has(device, pixel, 4, 3, m[0]) && registers[0] == 0 && call<21>(table, device, "bones[1]", &m[1]) == 0
        && has(device, pixel, 7, 3, both + 12));
    say("rows, and only as many as the shader has room for", call<21>(table, device, "cut", &m[1]) == 0 && has(device, pixel, 19, 2, m[1]) && has(device, pixel, 21, 1, (const float[]){9, 9, 9, 9}));
    const float four[4] = {5, 6, 7, 8}, more[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    say("SetVector", call<19>(table, device, "tint", four) == 0 && has(device, pixel, 10, 1, four));
    say("SetVectorArray on numbers: the first of each", call<20>(table, device, "weights", more, 2u) == 0 && has(device, pixel, 11, 3, (const float[]){1, 0, 0, 0, 5, 0, 0, 0, 9, 9, 9, 9}));
    say("SetFloat", call<17>(table, device, "weights[2]", 2.5f) == 0 && has(device, pixel, 13, 1, (const float[]){2.5f, 0, 0, 0}));
    say("SetFloatArray", call<18>(table, device, "weights", four, 3u) == 0 && has(device, pixel, 11, 3, (const float[]){5, 0, 0, 0, 6, 0, 0, 0, 7, 0, 0, 0}));
    say("SetValue on structures", call<12>(table, device, lights, more, 32u) == 0 && has(device, pixel, 14, 4, (const float[]){1, 2, 3, 0, 4, 0, 0, 0, 5, 6, 7, 0, 8, 0, 0, 0}));
    say("SetValue with too little", call<12>(table, device, lights, more, 31u) < 0);
    int ints[4] = {}, flags[2] = {};
    say("SetInt goes to both places", call<15>(table, device, "loops", 7) == 0 && has(device, pixel, 18, 1, (const float[]){7, 0, 0, 0})
        && (pixel ? call<112>(device, 1u, ints, 1u) : call<97>(device, 1u, ints, 1u)) == 0 && ints[0] == 7 && ints[1] == 0);
    say("a number with a point in a whole one", call<17>(table, device, "loops", 3.9f) == 0 && has(device, pixel, 18, 1, (const float[]){3, 0, 0, 0}));
    const int switches[2] = {0, 5};
    say("SetBoolArray", call<14>(table, device, "flags", switches, 2u) == 0 && (pixel ? call<114>(device, 3u, flags, 2u) : call<99>(device, 3u, flags, 2u)) == 0 && !flags[0] && flags[1]);
    say("SetBool", call<13>(table, device, "flags", 1) == 0 && (pixel ? call<114>(device, 3u, flags, 2u) : call<99>(device, 3u, flags, 2u)) == 0 && flags[0] && flags[1]);
    say("SetIntArray", call<16>(table, device, "weights", switches, 2u) == 0 && has(device, pixel, 11, 2, (const float[]){0, 0, 0, 0, 5, 0, 0, 0}));
    say("SetDefaults", call<11>(table, device) == 0 && has(device, pixel, 10, 1, shader.tint) && has(device, pixel, 11, 1, (const float[]){0, 0, 0, 0}));
    say("what cannot be: no such name, a sampler, no matrix, no device", call<17>(table, device, "nothing", 1.0f) < 0 && call<17>(table, device, "paint", 1.0f) < 0 && call<21>(table, device, "tint", &m[0]) < 0
        && call<17>(table, (void *)nullptr, "weights", 1.0f) < 0 && call<19>(table, device, view, (const float *)nullptr) < 0);
    say("the table ends", call<2, u32>(table) == 0);
}
// A handle of one table that is given to another: it still stands for its own constant, in its own shader's registers.
static void check_two_tables(void *device)
{
    static Shader vertex, pixel;
    vertex = make(0xfffe0300), pixel = make(0xffff0300);
    void *first = nullptr, *second = nullptr;
    if (D3DXGetShaderConstantTable(&vertex.version, &first) || D3DXGetShaderConstantTable(&pixel.version, &second)) return say("two tables", false);
    const float four[] = {1, 2, 3, 4}, before[] = {9, 9, 9, 9};
    const char *tint = call<9, const char *>(second, (const char *)nullptr, "tint");
    clear(device, false), clear(device, true);
    say("a handle of another table: SetValue", call<12>(first, device, tint, four, 16u) == 0 && has(device, true, 10, 1, four) && has(device, false, 10, 1, before));
    clear(device, true);
    say("a handle of another table: SetVector", call<19>(first, device, tint, four) == 0 && has(device, true, 10, 1, four) && has(device, false, 10, 1, before));
    clear(device, true);
    say("a handle of another table: SetFloatArray", call<18>(first, device, tint, four, 4u) == 0 && has(device, true, 10, 1, four) && has(device, false, 10, 1, before));
    call<2, u32>(second), call<2, u32>(first);
}
static void check(void *device)
{
    check_shader(device, false), check_shader(device, true), check_two_tables(device);
    static Shader broken;
    void *table = (void *)1, *buffer = nullptr;
    for (u32 i = 3; i < sizeof broken / 4 - 1; ++i) { // any number of a table can be wrong
        broken = make(0xfffe0300);
        (&broken.version)[i] = 0x7ffffff0;
        table = nullptr;
        if (D3DXGetShaderConstantTable(&broken.version, &table) == 0 && call<2, u32>(table) != 0) say("a broken table ends", false);
    }
    const u32 empty[] = {0xfffe0200, 0x02000001, 0xc00f0000, 0x90e40000, 0xffff};
    table = (void *)1;
    say("a shader without a table", D3DXGetShaderConstantTable(empty, &table) < 0 && !table && D3DXGetShaderSize(empty) == sizeof empty && D3DXGetShaderSize(nullptr) == 0);
    const u32 old[] = {0xffff0101, 0x00000051, 0xa00f0000, 0x0000ffff, 0x3f800000, 0, 0, 0x00000001, 0x800f0000, 0xa0e40000, 0xffff};
    say("one of version 1, with an end that is none", D3DXGetShaderSize(old) == sizeof old);
    say("the newest profile", same(D3DXGetPixelShaderProfile(device), "ps_3_0"));
    say("a buffer of zeros", D3DXCreateBuffer(100, &buffer) == 0 && call<4, u32>(buffer) == 100 && call<3, unsigned char *>(buffer)[99] == 0);
    call<3, unsigned char *>(buffer)[99] = 1;
    say("it ends", call<2, u32>(buffer) == 0);
}

}
