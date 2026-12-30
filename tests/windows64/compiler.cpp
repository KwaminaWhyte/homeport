// D3DCompiler: shaders of models 2 to 5 compile, what the compiler does not know fails in words, and what is in a shader that is compiled already.
#include "objects.h"
#include "shaders.h"

struct Macro { const char *name, *value; };
struct TypeDesc { u32 kind, type, rows, columns, elements, members, offset; const char *name; };
struct VariableDesc { const char *name; u32 start, size, flags; const void *first; u32 texture, textures, sampler, samplers; };
struct BufferDesc { const char *name; u32 kind, variables, size, flags; };
struct BindDesc { const char *name; u32 kind, place, count, flags, returns, dimension, samples; };
struct ParameterDesc { const char *name; u32 index, place, system, type; u8 mask, used; u32 stream, precision; };
struct ShaderDesc { u32 version; const char *creator; u32 flags, buffers, binds, inputs, outputs, more[31]; };
static_assert(sizeof(ShaderDesc) == 160 && sizeof(ParameterDesc) == 40);
static const Guid REFLECTION_43 = {0x0a233719, 0x3960, 0x4578, {0x9d, 0x7c, 0x20, 0x3b, 0x8b, 0x1d, 0x9c, 0xc1}},
                  REFLECTION_47 = {0x8d536ca1, 0x0cca, 0x4956, {0xa8, 0x37, 0x78, 0x69, 0x63, 0x75, 0x55, 0x84}};

API int D3DCompile(const char *, u64, const char *, const Macro *, void *, const char *, const char *, u32, u32, void **, void **);
API int D3DPreprocess(const char *, u64, const char *, const Macro *, void *, void **, void **);
API int D3DReflect(const void *, u64, const Guid *, void **);
API int D3DCreateBlob(u64, void **);
API int D3DGetInputSignatureBlob(const void *, u64, void **);
API int D3DStripShader(const void *, u64, u32, void **);

static u8 *bytes_of(void *blob) { return call<3, u8 *>(blob); }
static u64 size_of(void *blob) { return call<4, u64>(blob); }
static bool same(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
static bool has(const char *text, const char *part)
{
    for (; *text; ++text) {
        u32 i = 0;
        while (part[i] && text[i] == part[i]) ++i;
        if (!part[i]) return true;
    }
    return false;
}

static const char source[] = "#include \"scale.h\"\nstruct In { float3 pos : POSITION; };\nstruct Out { float4 pos : POSITION; };\n"
                             "Out main(In v) { Out o; o.pos = float4(v.pos.x * SCALE, v.pos.y, v.pos.z, LAST); return o; }\n";
static const char scale[] = "#define SCALE 2.0\n";
static int opened, closed;
static bool asked_right;
static int open_one(void *, u32 kind, const char *name, const void *parent, const void **data, u32 *size)
{
    asked_right = kind == 0 && !parent && same(name, "scale.h");
    return ++opened, *data = scale, *size = sizeof scale - 1, 0;
}
static int close_one(void *, const void *data) { return closed += data == scale, 0; }
static void behind() { say("nothing behind the two methods is called", false), ExitProcess(1); }
static const void *const table[] = {(const void *)open_one, (const void *)close_one, (const void *)behind, (const void *)behind, (const void *)behind};

static void compiling()
{
    const void *const *include = table;
    const Macro macros[] = {{"LAST", "1.0"}, {nullptr, nullptr}};
    void *code = nullptr, *errors = nullptr;
    say("a mistake in words, before anything went well", D3DCompile("float4 main() { return", 22, nullptr, nullptr, nullptr, "main", "ps_3_0", 0, 0, &code, &errors) < 0 && !code && errors && has((char *)bytes_of(errors), "error"));
    release(errors);
    say("a shader of model 3", D3DCompile(source, sizeof source - 1, "main.hlsl", macros, &include, "main", "vs_3_0", 0, 0, &code, &errors) == 0 && code && !errors
        && *(u32 *)bytes_of(code) == 0xfffe0300 && *(u32 *)(bytes_of(code) + size_of(code) - 4) == 0xffff);
    say("the program gives the included text", opened == 1 && closed == 1 && asked_right);
    say("a blob ends", release(code) == 0);
    bool refused = true;
    static const char *const newer[] = {"gs_5_0", "ps_6_0", "hs_5_0", "gs_4_0"};
    for (const char *target : newer) {
        code = (void *)1, errors = nullptr;
        refused &= D3DCompile(source, sizeof source - 1, nullptr, macros, &include, "main", target, 0, 0, &code, &errors) < 0 && !code && errors && has((char *)bytes_of(errors), target);
        if (errors) release(errors);
    }
    say("other kinds of shaders fail and say so", refused);
    static const char newest[] = "#include \"scale.h\"\ncbuffer Paint { row_major float2x3 turn; float4 colour[2]; };\nTexture2D<float4> t : register(t3); SamplerState s;\n"
                                 "float4 main(float2 uv : UV, float4 at : SV_Position) : SV_Target1\n{\n#ifdef WRONG\nreturn wrong;\n#endif\nreturn t.Sample(s, mul(turn, uv.xyx)) * colour[1] * SCALE; }\n";
    say("a shader of model 5", D3DCompile(newest, sizeof newest - 1, "main.hlsl", nullptr, &include, "main", "ps_5_0", 0, 0, &code, &errors) == 0 && code && !errors);
    if (code) {
        void *all = nullptr;
        ShaderDesc shader = {};
        BindDesc binds[3] = {};
        BufferDesc paint = {};
        VariableDesc v = {};
        TypeDesc t = {};
        ParameterDesc in = {}, out = {};
        say("and what is in it", D3DReflect(bytes_of(code), size_of(code), &REFLECTION_47, &all) == 0 && call<3>(all, &shader) == 0 && shader.version == 0x50 && shader.buffers == 1 && shader.binds == 3 && shader.inputs == 2 && shader.outputs == 1);
        for (u32 i = 0; i < 3; ++i) call<6>(all, i, &binds[i]);
        say("the texture, sampler and constants", same(binds[0].name, "s") && binds[0].kind == 3 && same(binds[1].name, "t") && binds[1].kind == 2 && binds[1].place == 3 && binds[1].dimension == 4 && same(binds[2].name, "Paint") && binds[2].kind == 0);
        void *buffer = call<4, void *>(all, 0u);
        say("each constant", call<0>(buffer, &paint) == 0 && paint.size == 64 && paint.variables == 2 && call<0>(call<1, void *>(buffer, 1u), &v) == 0 && same(v.name, "colour") && v.start == 32 && v.size == 32 && v.flags == 2
            && call<0>(call<1, void *>(call<1, void *>(buffer, 0u)), &t) == 0 && t.kind == 2 && t.rows == 2 && t.columns == 3 && same(t.name, "float2x3"));
        say("what goes in and out", call<7>(all, 1u, &in) == 0 && same(in.name, "SV_Position") && in.system == 1 && in.place == 1 && call<8>(all, 0u, &out) == 0 && same(out.name, "SV_Target") && out.index == 1 && out.system == 64 && out.place == 1);
        release(all), release(code);
    }
    const Macro wrong[] = {{"WRONG", nullptr}, {nullptr, nullptr}};
    say("the line of a mistake", D3DCompile(newest, sizeof newest - 1, "main.hlsl", wrong, &include, "main", "ps_5_0", 0, 0, &code, &errors) < 0 && errors && has((char *)bytes_of(errors), "line 7: the name wrong"));
    if (errors) release(errors);
    void *text = nullptr;
    say("only the preprocessor", D3DPreprocess(source, sizeof source - 1, nullptr, macros, &include, &text, nullptr) == 0 && has((char *)bytes_of(text), "2.0") && !has((char *)bytes_of(text), "SCALE"));
    release(text);
}
static void reflecting()
{
    void *all = nullptr;
    say("what is in a shader", D3DReflect(pixel_shader_4, sizeof pixel_shader_4, &REFLECTION_47, &all) == 0 && all);
    ShaderDesc shader = {};
    say("its numbers", call<3>(all, &shader) == 0 && shader.version == 0x40 && shader.buffers == 1 && shader.binds == 1 && shader.inputs == 1 && shader.outputs == 1 && same(shader.creator, "made here"));
    void *buffer = call<4, void *>(all, 0u), *variable = call<1, void *>(buffer, 0u), *type = call<1, void *>(variable);
    BufferDesc b = {};
    VariableDesc v = {};
    TypeDesc t = {};
    say("a buffer and what is in it", call<0>(buffer, &b) == 0 && same(b.name, "Paint") && b.variables == 1 && b.size == 16 && call<0>(variable, &v) == 0 && same(v.name, "colour") && v.size == 16
        && call<0>(type, &t) == 0 && t.kind == 1 && t.type == 3 && t.rows == 1 && t.columns == 4 && !t.name);
    say("by their names", call<5, void *>(all, "Paint") == buffer && call<10, void *>(all, "colour") == variable && call<2, void *>(buffer, "colour") == variable && call<2, void *>(variable) == buffer);
    void *none = call<5, void *>(all, "nothing");
    say("what is not there fails, and is not null", none && call<0>(none, &b) < 0 && call<0>(call<1, void *>(none, 3u), &v) < 0 && call<0>(call<1, void *>(call<10, void *>(all, "nothing")), &t) < 0);
    BindDesc bind = {};
    say("where it is bound", call<6>(all, 0u, &bind) == 0 && same(bind.name, "Paint") && bind.count == 1 && call<11>(all, "Paint", &bind) == 0 && call<6>(all, 1u, &bind) < 0);
    ParameterDesc in = {};
    in.precision = 7;
    say("what goes in", call<7>(all, 0u, &in) == 0 && same(in.name, "SV_Position") && in.system == 1 && in.type == 3 && in.mask == 15 && in.precision == 0);
    release(all);
    ParameterDesc old = {};
    old.precision = 7;
    say("compiler 43 has a shorter one", D3DReflect(vertex_shader, sizeof vertex_shader, &REFLECTION_43, &all) == 0 && call<7>(all, 0u, &old) == 0 && same(old.name, "POSITION") && old.precision == 7);
    release(all);
    u32 x = 0, y = 0, z = 0;
    say("the size of a group", D3DReflect(compute_shader, sizeof compute_shader, &REFLECTION_47, &all) == 0 && call<20, u32>(all, &x, &y, &z) == 4 && x == 4 && y == 1 && z == 1);
    say("it ends", release(all) == 0);
    say("no shader, no answer", D3DReflect(scale, sizeof scale, &REFLECTION_47, &all) < 0 && !all);
}
static void parts()
{
    void *blob = nullptr, *plain = nullptr, *all = nullptr;
    say("an empty blob", D3DCreateBlob(100, &blob) == 0 && size_of(blob) == 100 && bytes_of(blob) && release(blob) == 0);
    bool right = D3DGetInputSignatureBlob(vertex_shader_4, sizeof vertex_shader_4, &blob) == 0 && size_of(blob) == sizeof vertex_signature;
    for (u32 i = 0; right && i < sizeof vertex_signature; ++i) right = bytes_of(blob)[i] == vertex_signature[i];
    say("the signature alone, with its checksum", right);
    release(blob);
    ShaderDesc desc = {};
    say("without its reflection", D3DStripShader(pixel_shader_4, sizeof pixel_shader_4, 1, &plain) == 0 && size_of(plain) < sizeof pixel_shader_4
        && D3DReflect(bytes_of(plain), size_of(plain), &REFLECTION_47, &all) == 0 && call<3>(all, &desc) == 0 && desc.buffers == 0 && desc.inputs == 1 && desc.version == 0x40);
    release(all), release(plain);
}

extern "C" void start()
{
    compiling();
    reflecting();
    parts();
    ExitProcess(failures);
}
