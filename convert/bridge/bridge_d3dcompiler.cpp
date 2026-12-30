// D3DCompiler for 32-bit programs, and what d3d10.dll has of it: shaders of models 2 to 5 from their text, blobs and the parts of a
// compiled shader. The compiler itself is in the hlsl_*.cpp files; D3DReflect is in bridge_d3d11_reflect.cpp.
#include "bridge_d3d11.h"
#include "bridge_d3d9_d3dx.h"
#include "com_guest.h"
#include "dxbc.h"
#include "hlsl_compile.h"
#include "hlsl_includes.h"
#include "hlsl_internal.h"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace {

const char *text_at(uint32_t address) { return address ? pointer<const char>(address) : nullptr; }
HRESULT refused(uint32_t errors, const char *call, const std::string &text)
{
    if (errors) M32(errors) = bridge_blob(text.c_str(), static_cast<uint32_t>(text.size() + 1));
    std::fprintf(stderr, "%s: %s", call, text.c_str());
    return E_FAIL;
}
struct Text { // a shader's text and what the program gives with it; `at` is where the program has it
    std::string source, folder;
    uint32_t at, macros, include;
};
bool expanded(std::string &out, const Text &text, std::string &error)
{
    std::string all;
    for (uint32_t at = text.macros; at && M32(at); at += 8) all += std::string("#define ") + text_at(M32(at)) + " " + (M32(at + 4) ? text_at(M32(at + 4)) : "1") + "\n";
    std::set<std::string> known;
    const GuestInclude include(text.include > 1 ? text.include : 0); // 1 stands for Windows' own, which reads files
    return expand_includes(out, all + "#line 1\n" + text.source, include, text.at, text.folder, 0, known, error);
}
HRESULT compile(const char *call, const Text &from, uint32_t entry, uint32_t target, uint32_t flags, uint32_t code, uint32_t errors)
{
    if (code) M32(code) = 0;
    if (errors) M32(errors) = 0;
    if (!target || !entry) return E_INVALIDARG;
    std::string text, error;
    std::vector<uint8_t> shader;
    if (!expanded(text, from, error) || !hlsl_compile_any(text, text_at(entry), text_at(target), flags, shader, error))
        return refused(errors, call, "error: " + (error.empty() ? "the shader does not compile" : error) + "\n");
    if (code) M32(code) = bridge_blob(shader.data(), static_cast<uint32_t>(shader.size()));
    return S_OK;
}
HRESULT compile_memory(const char *call, uint32_t source, uint32_t size, uint32_t name, uint32_t macros, uint32_t include, uint32_t entry, uint32_t target, uint32_t flags, uint32_t code, uint32_t errors)
{
    if (!source) return E_INVALIDARG;
    return compile(call, {std::string(text_at(source), size), name && include ? dir_of(text_at(name)) : "" /* else nobody reads the name, and some give an address that holds nothing */, source, macros, include}, entry, target, flags, code, errors);
}

// (source, bytes, file, defines, include, entry, target, flags, flags of effects, shader, errors)
void bridge_D3DCompile(Cpu *c)
{
    const HRESULT made = compile_memory("D3DCompile", argument(c, 0), argument(c, 1), argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5), argument(c, 6), argument(c, 7), argument(c, 9), argument(c, 10));
    finish(c, static_cast<uint32_t>(made), 11);
}
// The same with three more behind the flags
void bridge_D3DCompile2(Cpu *c)
{
    const HRESULT made = compile_memory("D3DCompile2", argument(c, 0), argument(c, 1), argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5), argument(c, 6), argument(c, 7), argument(c, 12), argument(c, 13));
    finish(c, static_cast<uint32_t>(made), 14);
}
// (source, bytes, file, defines, include, entry, profile, flags, shader, errors)
void bridge_D3D10CompileShader(Cpu *c)
{
    const HRESULT made = compile_memory("D3D10CompileShader", argument(c, 0), argument(c, 1), argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5), argument(c, 6), argument(c, 7), argument(c, 8), argument(c, 9));
    finish(c, static_cast<uint32_t>(made), 10);
}
// (path, defines, include, entry, target, flags, flags of effects, shader, errors)
void bridge_D3DCompileFromFile(Cpu *c)
{
    const uint32_t path = argument(c, 0), code = argument(c, 7), errors = argument(c, 8);
    if (code) M32(code) = 0;
    if (errors) M32(errors) = 0;
    std::vector<BYTE> bytes;
    HRESULT made = path ? static_cast<HRESULT>(0x80070002u) : E_INVALIDARG; // the file is not there
    if (path && read_guest_file(path, true, bytes)) {
        const uint32_t copy = guest_alloc(static_cast<uint32_t>(bytes.size() + 1)); // for the program's include object
        if (copy) std::memcpy(&M8(copy), bytes.data(), bytes.size()), M8(copy + bytes.size()) = 0;
        char name[MAX_PATH * 3] = "";
        WideCharToMultiByte(CP_ACP, 0, pointer<const WCHAR>(path), -1, name, sizeof name, nullptr, nullptr);
        made = compile("D3DCompileFromFile", {std::string(bytes.begin(), bytes.end()), dir_of(name), copy, argument(c, 1), argument(c, 2)}, argument(c, 3), argument(c, 4), argument(c, 5), code, errors);
        if (copy) guest_free(copy);
    }
    finish(c, static_cast<uint32_t>(made), 9);
}
// (source, bytes, file, defines, include, text, errors)
void bridge_D3DPreprocess(Cpu *c)
{
    const uint32_t source = argument(c, 0), out = argument(c, 5), errors = argument(c, 6);
    if (out) M32(out) = 0;
    if (errors) M32(errors) = 0;
    if (!source || !out) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 7);
    std::string text, error, all;
    HRESULT made = S_OK;
    try {
        if (!expanded(text, {std::string(text_at(source), argument(c, 1)), argument(c, 2) && argument(c, 4) ? dir_of(text_at(argument(c, 2))) : "", source, argument(c, 3), argument(c, 4)}, error)) throw std::runtime_error(error);
        for (const std::string &token : hlsl::preprocess(text)) all += token + " ";
        M32(out) = bridge_blob(all.c_str(), static_cast<uint32_t>(all.size() + 1));
    } catch (const std::exception &e) { made = refused(errors, "D3DPreprocess", std::string("error: ") + e.what() + "\n"); }
    finish(c, static_cast<uint32_t>(made), 7);
}

// -- Blobs and the parts of a shader ---------------------------------------------------------------------------------------

void bridge_D3DCreateBlob(Cpu *c)
{
    const uint32_t out = argument(c, 1);
    if (out) M32(out) = bridge_blob(nullptr, argument(c, 0));
    finish(c, static_cast<uint32_t>(out ? S_OK : E_INVALIDARG), 2);
}
template <class Keep> HRESULT with_parts(uint32_t shader, uint32_t bytes, uint32_t out, Keep &&keep)
{
    if (!out) return E_INVALIDARG;
    M32(out) = 0;
    std::vector<std::vector<uint8_t>> chunks, kept;
    if (shader && bytes >= 32) chunks = dxbc_chunks(&M8(shader), bytes);
    if (chunks.empty()) return E_INVALIDARG;
    for (const auto &chunk : chunks) if (keep(chunk)) kept.push_back(chunk);
    if (kept.empty()) return E_FAIL;
    const std::vector<uint8_t> whole = dxbc_container(kept);
    return M32(out) = bridge_blob(whole.data(), static_cast<uint32_t>(whole.size())), S_OK;
}
HRESULT signatures(uint32_t shader, uint32_t bytes, bool input, bool output, bool patch, uint32_t out)
{
    return with_parts(shader, bytes, out, [&](const std::vector<uint8_t> &chunk) {
        return (input && dxbc_is(chunk, "ISGN")) || (output && (dxbc_is(chunk, "OSGN") || dxbc_is(chunk, "OSG5"))) || (patch && dxbc_is(chunk, "PCSG"));
    });
}
void bridge_D3DGetInputSignatureBlob(Cpu *c) { finish(c, static_cast<uint32_t>(signatures(argument(c, 0), argument(c, 1), true, false, false, argument(c, 2))), 3); }
void bridge_D3DGetOutputSignatureBlob(Cpu *c) { finish(c, static_cast<uint32_t>(signatures(argument(c, 0), argument(c, 1), false, true, false, argument(c, 2))), 3); }
void bridge_D3DGetInputAndOutputSignatureBlob(Cpu *c) { finish(c, static_cast<uint32_t>(signatures(argument(c, 0), argument(c, 1), true, true, false, argument(c, 2))), 3); }
// (shader, bytes, part, flags, blob)
void bridge_D3DGetBlobPart(Cpu *c)
{
    const uint32_t part = argument(c, 2), out = argument(c, 4); // D3D_BLOB_PART
    HRESULT made = E_FAIL;                                      // what helps to find mistakes is not kept
    if (out) M32(out) = 0;
    if (part <= 4 || !out) made = signatures(argument(c, 0), argument(c, 1), part == 0 || part == 2 || part == 4, part == 1 || part == 2 || part == 4, part == 3 || part == 4, out);
    finish(c, static_cast<uint32_t>(made), 5);
}
// (shader, bytes, what, blob), what of D3DCOMPILER_STRIP_FLAGS: reflection 1, debugging 2, tests 4, private 8
void bridge_D3DStripShader(Cpu *c)
{
    const uint32_t what = argument(c, 2);
    finish(c, static_cast<uint32_t>(with_parts(argument(c, 0), argument(c, 1), argument(c, 3), [&](const std::vector<uint8_t> &chunk) {
        return !((what & 1 && (dxbc_is(chunk, "RDEF") || dxbc_is(chunk, "STAT"))) || (what & 2 && (dxbc_is(chunk, "SDBG") || dxbc_is(chunk, "SPDB"))) || (what & 8 && dxbc_is(chunk, "PRIV")));
    })), 4);
}
void bridge_D3DDisassemble(Cpu *c) // (shader, bytes, flags, comments, text)
{
    if (argument(c, 4)) M32(argument(c, 4)) = 0;
    std::fprintf(stderr, "D3DDisassemble: there is no disassembler here\n");
    finish(c, static_cast<uint32_t>(argument(c, 4) ? E_NOTIMPL : E_INVALIDARG), 5);
}
void bridge_D3DReadFileToBlob(Cpu *c) // (path, blob)
{
    const uint32_t path = argument(c, 0), out = argument(c, 1);
    std::vector<BYTE> bytes;
    HRESULT made = path && out ? static_cast<HRESULT>(0x80070002u) : E_INVALIDARG;
    if (out) M32(out) = 0;
    if (path && out && read_guest_file(path, true, bytes)) M32(out) = bridge_blob(bytes.data(), static_cast<uint32_t>(bytes.size())), made = S_OK;
    finish(c, static_cast<uint32_t>(made), 2);
}

} // anonymous namespace

BRIDGE_TABLE(guest_bridge_d3dcompiler) {
    {"D3DCompile", bridge_D3DCompile},
    {"D3DCompile2", bridge_D3DCompile2},
    {"D3DCompileFromFile", bridge_D3DCompileFromFile},
    {"D3DPreprocess", bridge_D3DPreprocess},
    {"D3DCreateBlob", bridge_D3DCreateBlob},
    {"D3DGetInputSignatureBlob", bridge_D3DGetInputSignatureBlob},
    {"D3DGetOutputSignatureBlob", bridge_D3DGetOutputSignatureBlob},
    {"D3DGetInputAndOutputSignatureBlob", bridge_D3DGetInputAndOutputSignatureBlob},
    {"D3DGetBlobPart", bridge_D3DGetBlobPart},
    {"D3DStripShader", bridge_D3DStripShader},
    {"D3DDisassemble", bridge_D3DDisassemble},
    {"D3DReadFileToBlob", bridge_D3DReadFileToBlob},
    {"D3D10CompileShader", bridge_D3D10CompileShader},
    {nullptr, nullptr}};
