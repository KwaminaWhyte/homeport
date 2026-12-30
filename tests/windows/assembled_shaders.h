// D3DXAssembleShader, the same checks for a 32-bit and a 64-bit program: the shaders are made and drawn with.
#pragma once
extern "C" {
CONSTANTS_API(int) D3DXAssembleShader(const char *, u32, const void *, void *, u32, void **, void **);
CONSTANTS_API(int) D3DXAssembleShaderFromFileA(const char *, const void *, void *, u32, void **, void **);
}
#ifndef OWN_CALL
#define OWN_CALL
#endif
namespace assembled {

static const char part[] = "add r0, c0, HALF\n";
static int asked, let_go;
static int OWN_CALL open_part(void *, u32, const char *name, const void *, const void **data, u32 *size) { return asked += name[0] == 'p', *data = part, *size = sizeof part - 1, 0; }
static int OWN_CALL close_part(void *, const void *data) { return let_go += data == part, 0; }
static void *code_of(void *buffer) { return call<3, void *>(buffer); }

__attribute__((noinline)) static void check(void *device)
{
    static const char vertex_text[] = "vs_1_1\ndcl_position v0\nmov oPos, v0\n", pixel_text[] = "ps_2_0\ndef c1, 0.5, 0, 0, 0\n#include \"part\"\nmov oC0, r0";
    struct Macro { const char *name, *value; } macros[] = {{"HALF", "c1.x"}, {nullptr, nullptr}};
    const void *const methods[] = {(const void *)open_part, (const void *)close_part}, *const *include = methods;
    void *vertex = nullptr, *pixel = nullptr, *errors = &asked, *vertex_shader = nullptr, *pixel_shader = nullptr;
    say("assembled: a vertex shader", D3DXAssembleShader(vertex_text, sizeof vertex_text - 1, nullptr, nullptr, 0, &vertex, &errors) == 0 && vertex && !errors && *(u32 *)code_of(vertex) == 0xfffe0101);
    say("assembled: a pixel shader with names and a part of the program", D3DXAssembleShader(pixel_text, sizeof pixel_text - 1, macros, &include, 0, &pixel, nullptr) == 0 && pixel && asked == 1 && let_go == 1);
    if (!vertex || !pixel) return;
    say("assembled: Direct3D takes them", call<91>(device, code_of(vertex), &vertex_shader) == 0 && call<106>(device, code_of(pixel), &pixel_shader) == 0);
    static const float corners[4][3] = {{-1, 1, 0}, {1, 1, 0}, {-1, -1, 0}, {1, -1, 0}}, tint[4] = {0.5f, -0.5f, 0, 0};
    call<57>(device, 7u, 0u), call<57>(device, 22u, 1u), call<57>(device, 27u, 0u);
    drawing_objects::begin(device);
    call<92>(device, vertex_shader), call<107>(device, pixel_shader), call<109>(device, 0u, tint, 1u);
    call<89>(device, 2u), call<83>(device, 5u, 2u, (const void *)corners, 12u);
    drawing_objects::finish(device);
    const u32 middle = drawing_objects::at(32, 32) & 0xffffff;
    say("assembled: the picture", middle >> 16 == 255 && (middle >> 8 & 255) == 0 && (middle & 255) >= 127 && (middle & 255) <= 128);
    call<92>(device, (void *)nullptr), call<107>(device, (void *)nullptr);
    call<2, u32>(vertex_shader), call<2, u32>(pixel_shader), call<2, u32>(vertex), call<2, u32>(pixel);

    void *none = &asked;
    static const char wrong[] = "vs_1_1\nmoov r0, r1\n";
    say("assembled: a mistake, with its line", D3DXAssembleShader(wrong, sizeof wrong, nullptr, nullptr, 0, &none, &errors) == (int)0x88760b59 && !none && errors && *(const u32 *)code_of(errors) == 0x3a293228); // "(2):"
    if (errors) call<2, u32>(errors);
    none = errors = &asked;
    say("assembled: no such file", D3DXAssembleShaderFromFileA("none.vsh", nullptr, nullptr, 0, &none, &errors) == (int)0x88760b59 && !none && errors);
    if (errors) call<2, u32>(errors);
}

} // namespace assembled
