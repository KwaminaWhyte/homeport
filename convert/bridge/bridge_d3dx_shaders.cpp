// D3DX for 32-bit programs: shaders and effects as text of instructions, and the preprocessor alone.
#include "bridge_d3d9.h"
#include "bridge_d3d9_d3dx.h"
#include "com_guest.h"
#include "hlsl_includes.h"
#include "hlsl_internal.h"
#include "shader_disassembler.h"

#include <set>

static void bridge_D3DXDisassembleShader(Cpu *c) // (code, color, comments, out)
{
    const uint32_t code = argument(c, 0), comments = argument(c, 2), out = argument(c, 3);
    std::string text;
    HRESULT made = D3DERR_INVALIDCALL;
    if (out) M32(out) = 0;
    if (code && out) {
        const DWORD *words = pointer<const DWORD>(code);
        if (shader_disassemble(reinterpret_cast<const uint32_t *>(words), D3DXGetShaderSize(words) / 4, argument(c, 1) != 0, comments ? pointer<const char>(comments) : nullptr, text))
            M32(out) = make_buffer_number(text.c_str(), static_cast<uint32_t>(text.size() + 1)), made = D3D_OK;
    }
    finish(c, static_cast<uint32_t>(made), 4);
}
static void bridge_D3DXDisassembleEffect(Cpu *c) // (effect, color, out)
{
    const uint32_t out = argument(c, 2);
    std::string text;
    HRESULT made = D3DERR_INVALIDCALL;
    if (out) M32(out) = 0;
    if (out && argument(c, 0) && effect_disassemble(static_cast<ID3DXEffect *>(com_object(argument(c, 0))), argument(c, 1) != 0, text))
        M32(out) = make_buffer_number(text.c_str(), static_cast<uint32_t>(text.size() + 1)), made = D3D_OK;
    finish(c, static_cast<uint32_t>(made), 3);
}

// `text` is where the program has what it gave, for its own include object.
static HRESULT preprocess(const std::string &base, const std::string &folder, uint32_t text, uint32_t defines, uint32_t include_object, uint32_t out, uint32_t errors)
{
    std::string source, whole, error;
    std::set<std::string> macros;
    for (uint32_t at = defines; at && M32(at); at += 8)
        source += std::string("#define ") + pointer<const char>(M32(at)) + " " + (M32(at + 4) ? pointer<const char>(M32(at + 4)) : "1") + "\n";
    const GuestInclude include(include_object >= 0x10000 ? include_object : 0);
    if (expand_includes(whole, source + base, include, text, folder, 0, macros, error)) {
        try {
            const std::string all = hlsl::preprocessed_text(whole);
            M32(out) = make_buffer_number(all.c_str(), static_cast<uint32_t>(all.size() + 1));
            return D3D_OK;
        } catch (const std::exception &e) { error = e.what(); }
    }
    set_output_error(errors, "error: " + error + "\n");
    return D3DXERR_INVALIDDATA;
}
static void bridge_D3DXPreprocessShader(Cpu *c) // (text, bytes, defines, include, out, errors)
{
    const uint32_t text = argument(c, 0), out = argument(c, 4), errors = argument(c, 5);
    if (out) M32(out) = 0;
    if (errors) M32(errors) = 0;
    const HRESULT made = text && out ? preprocess(std::string(pointer<const char>(text), argument(c, 1)), "", text, argument(c, 2), argument(c, 3), out, errors) : D3DERR_INVALIDCALL;
    finish(c, static_cast<uint32_t>(made), 6);
}
template <bool Wide> static void preprocess_file(Cpu *c) // (file, defines, include, out, errors)
{
    const uint32_t file = argument(c, 0), out = argument(c, 3), errors = argument(c, 4);
    if (out) M32(out) = 0;
    if (errors) M32(errors) = 0;
    std::vector<BYTE> bytes;
    HRESULT made = file && out ? D3DXERR_INVALIDDATA : D3DERR_INVALIDCALL;
    if (file && out && read_guest_file(file, Wide, bytes)) {
        const uint32_t copy = guest_alloc(static_cast<uint32_t>(bytes.size() + 1)); // for the program's include object
        if (copy) std::memcpy(&M8(copy), bytes.data(), bytes.size()), M8(copy + bytes.size()) = 0;
        char name[MAX_PATH * 3] = "";
        if (Wide) WideCharToMultiByte(CP_ACP, 0, pointer<const WCHAR>(file), -1, name, sizeof name, nullptr, nullptr);
        made = preprocess(std::string(bytes.begin(), bytes.end()), dir_of(Wide ? name : pointer<const char>(file)), copy, argument(c, 1), argument(c, 2), out, errors);
        if (copy) guest_free(copy);
    } else if (file && out) {
        set_output_error(errors, "error: the file cannot be read\n");
    }
    finish(c, static_cast<uint32_t>(made), 5);
}

BRIDGE_TABLE(guest_bridge_d3dx_shaders) {
    OWN(D3DXDisassembleShader), OWN(D3DXDisassembleEffect), OWN(D3DXPreprocessShader),
    {"D3DXPreprocessShaderFromFileA", preprocess_file<false>}, {"D3DXPreprocessShaderFromFileW", preprocess_file<true>},
    {nullptr, nullptr},
};
