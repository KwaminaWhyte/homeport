/* D3DX shader compilation for converted games: ID3DXInclude, flags and constant tables. */
#include "bridge_d3d9.h"
#include "com_guest.h"
#include "hlsl_compile.h"
#include "../../kit/src/d3d9/d3dx_math.h"
#include "../../kit/src/d3d9/d3dx_extra.h"
#include "../../kit/src/d3dx/memory.h"
#include "hlsl_includes.h"
#include "hlsl_constants.h"
#include "shader_assembler.h"
#include "bridge_d3d9_d3dx.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace {

struct ShaderBuffer final : public ID3DXBuffer { // also there when the game has no Direct3D 9
    uint32_t size = 0, guest = 0;
    ShaderBuffer(uint32_t s, uint32_t g) : size(s), guest(g) {}
    ~ShaderBuffer() { if (guest) guest_free(guest); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override
    {
        const char *type = com_iid_is_iunknown(riid) ? "ID3DXBuffer" : com_iid_type(riid);
        if (!type || strcmp(type, "ID3DXBuffer")) { if (out) *out = nullptr; return E_NOINTERFACE; }
        if (out) *out = static_cast<ID3DXBuffer *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG left = --refs; if (!left) delete this; return left; }
    void *STDMETHODCALLTYPE GetBufferPointer() override { return guest ? &M8(guest) : nullptr; }
    DWORD STDMETHODCALLTYPE GetBufferSize() override { return size; }
    ULONG refs = 1;
};
ShaderBuffer *make_buffer(const void *data, uint32_t bytes)
{
    uint32_t guest = guest_alloc(bytes ? bytes : 1);
    if (guest && data && bytes) std::memcpy(&M8(guest), data, bytes);
    return new ShaderBuffer(bytes, guest);
}
} // namespace

void set_output_error(uint32_t errors_out, const std::string &error)
{
    if (!errors_out) return;
    auto *buffer = make_buffer(error.c_str(), static_cast<uint32_t>(error.size() + 1));
    if (buffer->guest) M8(buffer->guest + error.size()) = 0;
    M32(errors_out) = com_number(buffer, "ID3DXBuffer");
}

HRESULT compile_shader_guest(const std::string &base_source, uint32_t parent_guest, uint32_t include_object,
                             uint32_t defines, uint32_t entry, uint32_t profile, DWORD flags,
                             uint32_t shader_out, uint32_t errors_out, uint32_t constants_out)
{
    if (shader_out) M32(shader_out) = 0;
    if (errors_out) M32(errors_out) = 0;
    if (constants_out) M32(constants_out) = 0;
    if (!entry || !profile) {
        std::fprintf(stderr, "D3DXCompileShader: missing entry point or profile\n");
        return D3DERR_INVALIDCALL;
    }
    const DWORD known = 0x1F7FFu;
    if (flags & ~known) {
        char text[96];
        std::snprintf(text, sizeof text, "D3DXCompileShader: unsupported flags 0x%x", flags);
        std::fprintf(stderr, "%s\n", text);
        set_output_error(errors_out, text);
        return static_cast<HRESULT>(E_INVALIDARG);
    }
    std::string source;
    if (defines) {
        for (uint32_t at = defines; M32(at); at += 8) {
            const char *name = pointer<const char>(M32(at));
            const char *value = M32(at + 4) ? pointer<const char>(M32(at + 4)) : "1";
            source += "#define " + std::string(name) + " " + value + "\n";
        }
    }
    source += base_source;
    std::string expanded, error;
    std::set<std::string> macros;
    GuestInclude include(include_object);
    if (!expand_includes(expanded, source, include, parent_guest, "", 0, macros, error)) {
        std::fprintf(stderr, "D3DXCompileShader: %s\n", error.c_str());
        set_output_error(errors_out, error);
        return D3DERR_INVALIDCALL;
    }
    std::vector<uint32_t> code;
    bool ok = hlsl_compile(expanded.data(), expanded.size(), pointer<const char>(entry), pointer<const char>(profile), code, error);
    if (!ok) {
        if (error.empty()) error = "shader compilation failed";
        set_output_error(errors_out, error);
        std::fprintf(stderr, "D3DXCompileShader: %s\n", error.c_str());
        return D3DERR_INVALIDCALL;
    }
    bool table_ok = false;
    const std::vector<BYTE> table = build_constant_table(expanded, pointer<const char>(entry), pointer<const char>(profile), flags, table_ok);
    if (table_ok) put_constant_table(code, table);
    if (constants_out) {
        if (!table_ok) {
            error = "D3DXCompileShader: constant table could not be generated for this shader (E_NOTIMPL)";
            std::fprintf(stderr, "%s\n", error.c_str());
            set_output_error(errors_out, error);
            return static_cast<HRESULT>(E_NOTIMPL);
        }
        ID3DXConstantTable *constants = nullptr;
        const HRESULT made = kit_d3dx_constant_table(table.data(), table.size(), &constants);
        if (FAILED(made)) return made;
        M32(constants_out) = com_number(constants, "ID3DXConstantTable");
    }
    if (shader_out) M32(shader_out) = com_number(make_buffer(code.data(), static_cast<uint32_t>(code.size() * 4)), "ID3DXBuffer");
    return D3D_OK;
}

void bridge_D3DXCompileShader(Cpu *c)
{
    uint32_t src = argument(c, 0), size = argument(c, 1), defines = argument(c, 2), include = argument(c, 3);
    uint32_t entry = argument(c, 4), profile = argument(c, 5), flags = argument(c, 6);
    uint32_t shader_out = argument(c, 7), errors_out = argument(c, 8), constants_out = argument(c, 9);
    HRESULT hr = D3DERR_INVALIDCALL;
    if (src) {
        std::string base(pointer<const char>(src), size);
        hr = compile_shader_guest(base, src, include >= 0x10000 ? include : 0, defines, entry, profile, flags,
                                  shader_out, errors_out, constants_out);
    } else {
        if (shader_out) M32(shader_out) = 0;
        if (errors_out) M32(errors_out) = 0;
        if (constants_out) M32(constants_out) = 0;
        std::fprintf(stderr, "D3DXCompileShader: no shader source\n");
    }
    finish(c, static_cast<uint32_t>(hr), 10);
}

template <bool Wide> void bridge_D3DXCompileShaderFromFile(Cpu *c)
{
    uint32_t path = argument(c, 0), defines = argument(c, 1), include = argument(c, 2), entry = argument(c, 3), profile = argument(c, 4);
    DWORD flags = argument(c, 5);
    uint32_t shader_out = argument(c, 6), errors_out = argument(c, 7), constants_out = argument(c, 8);
    if (shader_out) M32(shader_out) = 0;
    if (errors_out) M32(errors_out) = 0;
    if (constants_out) M32(constants_out) = 0;
    std::vector<BYTE> bytes;
    if (!path || !read_guest_file(path, Wide, bytes)) {
        std::string error = "D3DXCompileShaderFromFile: could not read the shader file";
        std::fprintf(stderr, "%s\n", error.c_str());
        set_output_error(errors_out, error);
        finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 9);
        return;
    }
    uint32_t parent = 0;
    if (include >= 0x10000) {
        parent = guest_alloc(static_cast<uint32_t>(bytes.size() + 1));
        if (parent) {
            if (!bytes.empty()) std::memcpy(&M8(parent), bytes.data(), bytes.size());
            M8(parent + bytes.size()) = 0;
        }
    }
    std::string base(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    HRESULT hr = compile_shader_guest(base, parent, include >= 0x10000 ? include : 0, defines, entry, profile, flags,
                                      shader_out, errors_out, constants_out);
    if (parent) guest_free(parent);
    finish(c, static_cast<uint32_t>(hr), 9);
}


void bridge_D3DXCompileShaderFromFileA(Cpu *c) { bridge_D3DXCompileShaderFromFile<false>(c); }
void bridge_D3DXCompileShaderFromFileW(Cpu *c) { bridge_D3DXCompileShaderFromFile<true>(c); }

/* Shaders written as instructions. `text` is where the program has what it gave, for its own include object. */
static HRESULT assemble_guest(const char *call, const std::string &base, uint32_t text, uint32_t defines, uint32_t include_object, DWORD flags, uint32_t shader_out, uint32_t errors_out)
{
    std::string source, expanded, error;
    std::set<std::string> macros;
    std::vector<uint32_t> code;
    HRESULT result = D3DXERR_INVALIDDATA;
    for (uint32_t at = defines; at && M32(at); at += 8)
        source += std::string("#define ") + pointer<const char>(M32(at)) + " " + (M32(at + 4) ? pointer<const char>(M32(at + 4)) : "1") + "\n";
    GuestInclude include(include_object >= 0x10000 ? include_object : 0);
    if (flags & ~0x1f7ffu) error = "error: flags that D3DX does not have", result = E_INVALIDARG;
    else if (!expand_includes(expanded, source + base, include, text, "", 0, macros, error)) error = "error: " + error;
    else if (shader_assemble(expanded, code, error)) {
        if (shader_out) M32(shader_out) = make_buffer_number(code.data(), static_cast<uint32_t>(code.size() * 4));
        return D3D_OK;
    }
    std::fprintf(stderr, "%s: %s\n", call, error.c_str());
    set_output_error(errors_out, error + "\n");
    return result;
}
void bridge_D3DXAssembleShader(Cpu *c)
{
    const uint32_t text = argument(c, 0), code = argument(c, 5), errors = argument(c, 6);
    if (code) M32(code) = 0;
    if (errors) M32(errors) = 0;
    const HRESULT made = text ? assemble_guest("D3DXAssembleShader", std::string(pointer<const char>(text), argument(c, 1)), text, argument(c, 2), argument(c, 3), argument(c, 4), code, errors) : D3DERR_INVALIDCALL;
    finish(c, static_cast<uint32_t>(made), 7);
}
template <bool Wide> static void assemble_file(Cpu *c)
{
    const uint32_t code = argument(c, 4), errors = argument(c, 5);
    if (code) M32(code) = 0;
    if (errors) M32(errors) = 0;
    std::vector<BYTE> bytes;
    HRESULT made = D3DXERR_INVALIDDATA;
    if (read_guest_file(argument(c, 0), Wide, bytes)) {
        const uint32_t copy = guest_alloc(static_cast<uint32_t>(bytes.size() + 1)); // for the program's include object
        if (copy) std::memcpy(&M8(copy), bytes.data(), bytes.size()), M8(copy + bytes.size()) = 0;
        made = assemble_guest("D3DXAssembleShaderFromFile", std::string(bytes.begin(), bytes.end()), copy, argument(c, 1), argument(c, 2), argument(c, 3), code, errors);
        if (copy) guest_free(copy);
    } else {
        set_output_error(errors, "error: the file cannot be read\n");
    }
    finish(c, static_cast<uint32_t>(made), 6);
}
void bridge_D3DXAssembleShaderFromFileA(Cpu *c) { assemble_file<false>(c); }
void bridge_D3DXAssembleShaderFromFileW(Cpu *c) { assemble_file<true>(c); }

uint32_t make_buffer_number(const void *data, uint32_t bytes)
{
    ShaderBuffer *buffer = make_buffer(data, bytes);
    return com_number(buffer, "ID3DXBuffer");
}

/* The kit reads image files from memory only. File entry points read the bytes through the kit's own
 * file layer, so they resolve the same paths as the rest of the program, then hand them to the kit. */
bool read_guest_file(uint32_t path, bool wide, std::vector<BYTE> &bytes)
{
    if (!path || path < 0x10000) return false;
    HANDLE file = wide
        ? CreateFileW(pointer<const WCHAR>(path), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)
        : CreateFileA(pointer<const char>(path), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (!file || file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    bool ok = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= 0x10000000; /* 256 MB is plenty for an image */
    if (ok) bytes.resize(static_cast<size_t>(size.QuadPart));
    size_t done = 0;
    while (ok && done < bytes.size()) {
        DWORD got = 0;
        DWORD ask = static_cast<DWORD>(bytes.size() - done > 0x100000 ? 0x100000 : bytes.size() - done);
        ok = ReadFile(file, bytes.data() + done, ask, &got, nullptr) && got > 0;
        done += got;
    }
    CloseHandle(file);
    if (!ok) bytes.clear();
    return ok;
}



uint32_t bridge_blob(const void *data, uint32_t bytes)
{
    ShaderBuffer *buffer = make_buffer(data, bytes);
    if (buffer->guest && !data) std::memset(&M8(buffer->guest), 0, bytes);
    return com_number(buffer, "ID3DXBuffer");
}
