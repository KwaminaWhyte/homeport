/* D3DX shader compilation for converted games: ID3DXInclude, flags and constant tables. */
#include "bridge_d3d9.h"
#include "hlsl_compile.h"
#include "../kit/src/d3d9/d3dx_math.h"
#include "../kit/src/d3d9/d3dx_extra.h"
#include "hlsl_internal.h"
#include "bridge_d3d9_d3dx.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace {

struct ShaderBuffer final : public IUnknown {
    uint32_t size = 0, guest = 0;
    ShaderBuffer(uint32_t s, uint32_t g) : size(s), guest(g) {}
    ~ShaderBuffer() { if (guest) guest_free(guest); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override
    {
        const char *type = com_iid_is_iunknown(riid) ? "ID3DXBuffer" : com_iid_type(riid);
        if (!type || strcmp(type, "ID3DXBuffer")) { if (out) *out = nullptr; return E_NOINTERFACE; }
        if (out) *out = static_cast<IUnknown *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG left = --refs; if (!left) delete this; return left; }
    ULONG refs = 1;
};
ShaderBuffer *make_buffer(const void *data, uint32_t bytes)
{
    uint32_t guest = guest_alloc(bytes ? bytes : 1);
    if (guest && data && bytes) std::memcpy(&M8(guest), data, bytes);
    return new ShaderBuffer(bytes, guest);
}
} // namespace

void bridge_ID3DXBuffer_GetBufferPointer(Cpu *c)
{
    auto *buffer = static_cast<ShaderBuffer *>(com_object(argument(c, 0)));
    finish_method(c, buffer->guest, 0);
}
void bridge_ID3DXBuffer_GetBufferSize(Cpu *c)
{
    auto *buffer = static_cast<ShaderBuffer *>(com_object(argument(c, 0)));
    finish_method(c, buffer->size, 0);
}

/* ID3DXInclude and shader includes. A game's include object is called through its guest vtable; without one,
 * included files are read relative to the including file's folder and the working directory. */
bool read_host_bytes(const std::string &path, std::string &out)
{
    HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (!file || file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    bool ok = GetFileSizeEx(file, &size) && size.QuadPart >= 0 && size.QuadPart <= 16 * 1024 * 1024;
    if (ok) out.resize(static_cast<size_t>(size.QuadPart));
    size_t done = 0;
    while (ok && done < out.size()) {
        DWORD got = 0;
        DWORD ask = static_cast<DWORD>(std::min<size_t>(out.size() - done, 0x100000));
        ok = ReadFile(file, &out[done], ask, &got, nullptr) && got > 0;
        done += got;
    }
    CloseHandle(file);
    return ok;
}

std::string dir_of(const std::string &path)
{
    size_t slash = path.find_last_of("\\/");
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

bool read_shader_file(const std::string &name, const std::string &dir, std::string &resolved, std::string &content)
{
    std::vector<std::string> tries;
    if (!dir.empty() && !(name.size() > 1 && name[1] == ':')) tries.push_back(dir + name);
    tries.push_back(name);
    for (const std::string &path : tries)
        if (read_host_bytes(path, content)) { resolved = path; return true; }
    return false;
}

bool guest_include_open(uint32_t object, uint32_t type, const std::string &name, uint32_t parent_guest,
                        std::string &content, uint32_t &data_guest)
{
    if (!object) return false;
    uint32_t table = M32(object);
    uint32_t function = table ? M32(table + 3 * 4) : 0;
    if (!function || name.size() > 4096) return false;
    uint32_t name_guest = guest_alloc(static_cast<uint32_t>(name.size() + 1));
    uint32_t out_data = guest_alloc(4), out_bytes = guest_alloc(4);
    bool ok = false;
    if (name_guest && out_data && out_bytes) {
        std::memcpy(&M8(name_guest), name.c_str(), name.size() + 1);
        M32(out_data) = 0, M32(out_bytes) = 0;
        uint32_t arguments[6] = {object, type, name_guest, parent_guest, out_data, out_bytes};
        uint32_t result = guest_callback(function, arguments, 6);
        uint32_t data = M32(out_data), bytes = M32(out_bytes);
        if ((result & 0x80000000u) == 0 && data && bytes && bytes <= 16 * 1024 * 1024) {
            content.assign(reinterpret_cast<const char *>(&M8(data)), bytes);
            data_guest = data;
            ok = true;
        }
    }
    if (name_guest) guest_free(name_guest);
    if (out_data) guest_free(out_data);
    if (out_bytes) guest_free(out_bytes);
    return ok;
}

void guest_include_close(uint32_t object, uint32_t data_guest)
{
    if (!object || !data_guest) return;
    uint32_t table = M32(object);
    uint32_t function = table ? M32(table + 4 * 4) : 0;
    if (!function) return;
    uint32_t arguments[2] = {object, data_guest};
    guest_callback(function, arguments, 2);
}

bool include_name(const std::string &line, std::string &name, bool &system)
{
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size() || line[i] != '#') return false;
    ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (line.compare(i, 7, "include") != 0) return false;
    i += 7;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size()) return false;
    char open = line[i], close = open == '"' ? '"' : open == '<' ? '>' : 0;
    if (!close) return false;
    size_t end = line.find(close, i + 1);
    if (end == std::string::npos) return false;
    name = line.substr(i + 1, end - i - 1);
    system = open == '<';
    return !name.empty();
}

std::string directive_word(const std::string &line)
{
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size() || line[i] != '#') return "";
    ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    size_t start = i;
    while (i < line.size() && ((line[i] >= 'a' && line[i] <= 'z') || (line[i] >= 'A' && line[i] <= 'Z') || line[i] == '_')) ++i;
    return line.substr(start, i - start);
}

std::string word_rest(const std::string &line)
{
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i < line.size() && line[i] == '#') ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    while (i < line.size() && ((line[i] >= 'a' && line[i] <= 'z') || (line[i] >= 'A' && line[i] <= 'Z') || line[i] == '_')) ++i;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    size_t start = i;
    while (i < line.size() && ((line[i] >= 'a' && line[i] <= 'z') || (line[i] >= 'A' && line[i] <= 'Z') || (line[i] >= '0' && line[i] <= '9') || line[i] == '_')) ++i;
    return line.substr(start, i - start);
}

bool expand_includes(std::string &out, const std::string &text, uint32_t include_object, uint32_t parent_guest,
                     const std::string &dir, int depth, std::set<std::string> &macros, std::string &error)
{
    if (depth > 32) { error = "shader: #include nested too deeply"; return false; }
    struct Cond { bool parent, taken, active; };
    std::vector<Cond> conds;
    bool active = true, in_comment = false;
    size_t at = 0;
    while (at < text.size() || (at == text.size() && at == 0)) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        bool last = end == text.size();
        at = last ? text.size() : end + 1;
        bool block_at_start = in_comment;
        for (size_t i = 0; i < line.size();) {
            if (in_comment) {
                if (i + 1 < line.size() && line[i] == '*' && line[i + 1] == '/') { in_comment = false; i += 2; }
                else ++i;
            } else {
                if (i + 1 < line.size() && line[i] == '/' && line[i + 1] == '/') break;
                if (i + 1 < line.size() && line[i] == '/' && line[i + 1] == '*') { in_comment = true; i += 2; }
                else ++i;
            }
        }
        if (!block_at_start) {
            std::string word = directive_word(line);
            if (word == "ifdef" || word == "ifndef") {
                std::string macro = word_rest(line);
                bool defined = macros.count(macro) != 0;
                bool cond = word == "ifdef" ? defined : !defined;
                conds.push_back({active, cond, active && cond});
                active = active && cond;
                out += line; out += '\n';
                continue;
            }
            if (word == "else") {
                if (conds.empty()) { error = "shader: #else without #ifdef"; return false; }
                Cond &c = conds.back();
                c.active = c.parent && !c.taken;
                c.taken = true;
                active = c.active;
                out += line; out += '\n';
                continue;
            }
            if (word == "endif") {
                if (conds.empty()) { error = "shader: #endif without #ifdef"; return false; }
                active = conds.back().parent;
                conds.pop_back();
                out += line; out += '\n';
                continue;
            }
            if (word == "if") {
                std::string rest = line.substr(line.find('#') + 1);
                size_t k = 0;
                while (k < rest.size() && (rest[k] == ' ' || rest[k] == '\t')) ++k;
                while (k < rest.size() && ((rest[k] >= 'a' && rest[k] <= 'z') || (rest[k] >= 'A' && rest[k] <= 'Z'))) ++k;
                while (k < rest.size() && (rest[k] == ' ' || rest[k] == '\t')) ++k;
                bool cond = !(rest.substr(k).find_first_not_of(" \t\r") == std::string::npos) && rest.substr(k, 1) != "0";
                conds.push_back({active, cond, active && cond});
                active = active && cond;
                out += line; out += '\n';
                continue;
            }
            if (word == "define") {
                if (active) macros.insert(word_rest(line));
                out += line; out += '\n';
                continue;
            }
            if (word == "undef") {
                if (active) macros.erase(word_rest(line));
                out += line; out += '\n';
                continue;
            }
            std::string name;
            bool system = false;
            if (word == "include" && include_name(line, name, system)) {
                if (!active) continue;
                std::string content;
                if (include_object) {
                    uint32_t data_guest = 0;
                    if (!guest_include_open(include_object, system ? 1u : 0u, name, parent_guest, content, data_guest)) {
                        error = "shader: ID3DXInclude could not open '" + name + "'";
                        return false;
                    }
                    bool ok = expand_includes(out, content, include_object, data_guest, dir, depth + 1, macros, error);
                    guest_include_close(include_object, data_guest);
                    if (!ok) return false;
                } else {
                    std::string resolved;
                    if (!read_shader_file(name, dir, resolved, content)) {
                        error = "shader: could not open include file '" + name + "'";
                        return false;
                    }
                    if (!expand_includes(out, content, 0, 0, dir_of(resolved), depth + 1, macros, error)) return false;
                }
                if (!out.empty() && out.back() != '\n') out += '\n';
                continue;
            }
        }
        out += line;
        if (!last) out += '\n';
    }
    return true;
}

void table_u16(std::vector<BYTE> &b, size_t at, unsigned v) { b[at] = BYTE(v); b[at + 1] = BYTE(v >> 8); }
void table_u32(std::vector<BYTE> &b, size_t at, uint32_t v)
{
    for (int i = 0; i < 4; ++i) b[at + size_t(i)] = BYTE(v >> (8 * i));
}

std::vector<BYTE> build_constant_table(const std::string &source, const char *profile, DWORD flags, bool &ok)
{
    ok = false;
    struct Entry { std::string name; WORD set, index, count, cls, type, rows, cols, elements, members; };
    std::vector<Entry> entries;
    uint32_t version = 0;
    try {
        hlsl::Program program = hlsl::parse_program(hlsl::preprocess(source));
        for (const hlsl::Global &g : program.globals) {
            Entry e = {};
            e.name = g.name;
            e.count = 1;
            e.rows = 1;
            e.cols = 1;
            e.elements = 1;
            if (g.type.kind == hlsl::Type::Sampler) {
                e.set = 3; /* D3DXRS_SAMPLER */
                e.index = WORD(g.reg_index);
                e.cls = 4; /* D3DXPC_OBJECT */
                e.type = 12; /* D3DXPT_SAMPLER2D */
            } else {
                e.set = 2; /* D3DXRS_FLOAT4 */
                e.index = WORD(g.reg_index);
                int comps = g.type.comps > 0 ? g.type.comps : 1;
                e.cls = WORD(comps == 1 ? 0 : 1); /* SCALAR or VECTOR */
                e.type = g.type.kind == hlsl::Type::Float ? 3 : g.type.kind == hlsl::Type::Bool ? 1 : 2;
                e.cols = WORD(comps);
            }
            entries.push_back(e);
        }
    } catch (...) {
        return {};
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.set != b.set ? a.set < b.set : a.index < b.index;
    });
    if (!std::strcmp(profile, "vs_3_0")) version = 0xFFFE0300u;
    else if (!std::strcmp(profile, "ps_3_0")) version = 0xFFFF0300u;
    else if (!std::strcmp(profile, "ps_2_0")) version = 0xFFFF0200u;
    size_t type_offset = 28 + entries.size() * 20, strings_offset = type_offset + entries.size() * 16;
    std::vector<BYTE> out(strings_offset, 0);
    auto add_string = [&](const std::string &text) {
        while (out.size() & 3) out.push_back(0);
        uint32_t offset = static_cast<uint32_t>(out.size());
        out.insert(out.end(), text.begin(), text.end());
        out.push_back(0);
        return offset;
    };
    uint32_t creator = add_string("Porting kit HLSL compiler");
    uint32_t target = add_string(profile);
    std::vector<uint32_t> names;
    names.reserve(entries.size());
    for (const Entry &e : entries) names.push_back(add_string(e.name));
    table_u32(out, 0, 28);
    table_u32(out, 4, creator);
    table_u32(out, 8, version);
    table_u32(out, 12, static_cast<uint32_t>(entries.size()));
    table_u32(out, 16, 28);
    table_u32(out, 20, flags);
    table_u32(out, 24, target);
    for (size_t i = 0; i < entries.size(); ++i) {
        const Entry &e = entries[i];
        size_t info = 28 + i * 20, type = type_offset + i * 16;
        table_u32(out, info, names[i]);
        table_u16(out, info + 4, e.set);
        table_u16(out, info + 6, e.index);
        table_u16(out, info + 8, e.count);
        table_u16(out, info + 10, 0);
        table_u32(out, info + 12, static_cast<uint32_t>(type));
        table_u32(out, info + 16, 0);
        table_u16(out, type + 0, e.cls);
        table_u16(out, type + 2, e.type);
        table_u16(out, type + 4, e.rows);
        table_u16(out, type + 6, e.cols);
        table_u16(out, type + 8, e.elements);
        table_u16(out, type + 10, e.members);
        table_u32(out, type + 12, 0);
    }
    ok = true;
    return out;
}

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
    if (!expand_includes(expanded, source, include_object, parent_guest, "", 0, macros, error)) {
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
    std::vector<BYTE> table;
    if (constants_out) {
        bool table_ok = false;
        table = build_constant_table(expanded, pointer<const char>(profile), flags, table_ok);
        if (!table_ok) {
            error = "D3DXCompileShader: constant table could not be generated for this shader (E_NOTIMPL)";
            std::fprintf(stderr, "%s\n", error.c_str());
            set_output_error(errors_out, error);
            return static_cast<HRESULT>(E_NOTIMPL);
        }
    }
    auto *shader = make_buffer(code.data(), static_cast<uint32_t>(code.size() * 4));
    if (shader_out) M32(shader_out) = com_number(shader, "ID3DXBuffer");
    else delete shader;
    if (constants_out) {
        auto *constants = make_buffer(table.data(), static_cast<uint32_t>(table.size()));
        M32(constants_out) = com_number(constants, "ID3DXBuffer");
    }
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
