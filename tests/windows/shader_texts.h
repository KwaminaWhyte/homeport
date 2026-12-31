// Shaders and effects taken apart, the preprocessor alone, and the table of constants inside a shader: the same checks for a 32-bit
// and a 64-bit program. Whoever includes this has assembled_shaders.h and LoadLibraryA and GetProcAddress before it.
#pragma once
#ifndef OWN_CALL
#define OWN_CALL
#endif
namespace texts {

template <class R = int, class... A> static R ask(const char *name, A... arguments) // a call of D3DX by its name
{
    void *function = GetProcAddress(LoadLibraryA("d3dx9_43.dll"), name);
    if (!function) return say(name, false), R{};
#ifdef _WIN64
    return ((R(*)(A...))function)(arguments...);
#else
    return ((R(__stdcall *)(A...))function)(arguments...);
#endif
}
static bool has(const char *text, const char *part)
{
    for (; *text; ++text) {
        int i = 0;
        while (part[i] && text[i] == part[i]) ++i;
        if (!part[i]) return true;
    }
    return false;
}
static const char *text_of(void *buffer) { return buffer ? call<3, const char *>(buffer) : ""; }
static void drop(void *&object) { if (object) call<2, u32>(object); object = nullptr; }

static const char part_text[] = "#define TWICE(x) ((x) * 2)\n";
static int opened, closed;
static int OWN_CALL open_text(void *, u32, const char *name, const void *, const void **data, u32 *size) { return opened += name[0] == 'm', *data = part_text, *size = sizeof part_text - 1, 0; }
static int OWN_CALL close_text(void *, const void *data) { return closed += data == part_text, 0; }

__attribute__((noinline)) static void check(void *device)
{
    static const char shader[] = "float4 tint; sampler2D paint; float4 main(float2 at : TEXCOORD0) : COLOR { return tex2D(paint, at) * tint; }";
    void *code = nullptr, *errors = nullptr, *table = nullptr, *text = nullptr, *again = nullptr;
    const char *const none = nullptr;
    const auto name_in = [&](const char *name) { return call<9, const char *>(table, none, name) != nullptr; };
    say("texts: a compiled shader", ask("D3DXCompileShader", shader, (u32)sizeof shader - 1, nullptr, nullptr, "main", "ps_2_0", 0u, &code, &errors, nullptr) == 0 && code);
    if (!code) return;
    const u32 *words = call<3, const u32 *>(code);
    say("texts: its table of constants is in it", ask("D3DXGetShaderConstantTable", words, &table) == 0 && table && name_in("tint") && name_in("paint"));
    drop(table);
    say("texts: Direct3D takes it", call<106>(device, words, &table) == 0 && table);
    drop(table);
    say("texts: taken apart", ask("D3DXDisassembleShader", words, 0, "mine", &text) == 0 && has(text_of(text), "// mine") && has(text_of(text), "ps_2_0") && has(text_of(text), "tint ")
        && has(text_of(text), "texld") && has(text_of(text), "oC0"));
    say("texts: and put together again", ask("D3DXAssembleShader", text_of(text), text ? call<4, u32>(text) : 0, nullptr, nullptr, 0u, &again, nullptr) == 0 && again
        && *call<3, u32 *>(again) == 0xffff0200 && call<106>(device, call<3, void *>(again), &table) == 0 && table);
    drop(table), drop(again), drop(text);
    say("texts: as a page", ask("D3DXDisassembleShader", words, 1, nullptr, &text) == 0 && has(text_of(text), "<pre>"));
    drop(text), drop(code);
    static const u32 broken[] = {0xffff0200, 0x03000002, 0x800f0000, 0xffff, 0xffff, 0xffff};
    text = &code;
    say("texts: what is no shader", ask("D3DXDisassembleShader", broken + 1, 0, nullptr, &text) == (int)0x8876086c && !text);

    static const char effect_text[] = "float4 main(float4 at : POSITION) : POSITION { return at; } technique whole { pass one { VertexShader = compile vs_2_0 main(); } pass two { ZEnable = 0; } }";
    void *effect = nullptr;
    say("texts: an effect", ask("D3DXCreateEffect", device, effect_text, (u32)sizeof effect_text - 1, nullptr, nullptr, 0u, nullptr, &effect, nullptr) == 0 && effect);
    if (effect) say("texts: taken apart, pass by pass", ask("D3DXDisassembleEffect", effect, 0, &text) == 0 && has(text_of(text), "technique whole") && has(text_of(text), "pass one") && has(text_of(text), "vs_2_0")
        && has(text_of(text), "pass two") && has(text_of(text), "No embedded pixel shader"));
    drop(text), drop(effect);

    static const char plain[] = "#include \"more\"\n#ifdef WIDE\nfloat a = TWICE(WIDE); // gone\n#else\nnothing\n#endif\n";
    struct Macro { const char *name, *value; } macros[] = {{"WIDE", "3"}, {nullptr, nullptr}};
    const void *const methods[] = {(const void *)open_text, (const void *)close_text}, *const *include = methods;
    say("texts: the preprocessor alone", ask("D3DXPreprocessShader", plain, (u32)sizeof plain - 1, macros, &include, &text, &errors) == 0 && !errors && opened == 1 && closed == 1
        && has(text_of(text), "float a = ( ( 3 ) * 2 ) ;") && !has(text_of(text), "gone") && !has(text_of(text), "nothing"));
    drop(text);
    text = &code;
    say("texts: a mistake in it", ask("D3DXPreprocessShader", "#if\n", 4u, nullptr, nullptr, &text, &errors) < 0 && !text && has(text_of(errors), "error"));
    drop(errors);
    text = &code;
    say("texts: no such file", ask("D3DXPreprocessShaderFromFileA", "none.fx", nullptr, nullptr, &text, &errors) == (int)0x88760b59 && !text && errors);
    drop(errors);
}

} // namespace texts
