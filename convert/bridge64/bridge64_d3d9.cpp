// Direct3D 9 and D3DX for 64-bit programs: the kit's own calls and objects, as they are declared (calls64.py found the calls), and
// what the kit does not have itself: pictures from files, empty textures and shaders in HLSL. The D3DX calls that neither
// of them has fail with a line on stderr that names them.
#include "bridge64_d3d9.h"
#include "d3dx_frames64.h"
#include "effect_includes.h"
#include "hlsl_compile.h"
#include "hlsl_constants.h"
#include "hlsl_includes64.h"
#include "shader_assembler.h"
#include "shader_disassembler.h"

#include "../../kit/src/d3dx/manager.h"
#include "../../kit/src/d3dx/surface_dc.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <unordered_map>

namespace {
SHOWS64(IDirect3DDevice9, Present) SHOWS64(IDirect3DDevice9Ex, PresentEx) SHOWS64(IDirect3DSwapChain9, Present)
}
#define KIT64(I, name, function) Method64{slot64(&I::name), automatic64<&function>, #I "::" #name, shape64(plain64(&I::name))}
#include "interfaces64_d3d9.inc"
void bridge_objects_d3d9_64() { know_interfaces64_d3d9(); }

// The program's own object that gets an effect's settings. Calls of it as it stands would stop at each method.
namespace {
struct GuestManager final : ID3DXEffectStateManager {
    explicit GuestManager(void *object) : at(object) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override { return call(0, &iid, out); }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(call(1)); }
    ULONG STDMETHODCALLTYPE Release() override { return static_cast<ULONG>(call(2)); }
    HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *m) override { return call(3, state, m); }
    HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9 *m) override { return call(4, m); }
    HRESULT STDMETHODCALLTYPE SetLight(DWORD index, const D3DLIGHT9 *l) override { return call(5, index, l); }
    HRESULT STDMETHODCALLTYPE LightEnable(DWORD index, BOOL on) override { return call(6, index, on); }
    HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE state, DWORD value) override { return call(7, state, value); }
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirect3DBaseTexture9 *t) override { return call(8, stage, t); }
    HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) override { return call(9, stage, type, value); }
    HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) override { return call(10, sampler, type, value); }
    HRESULT STDMETHODCALLTYPE SetNPatchMode(FLOAT segments) override { return call(11, segments); }
    HRESULT STDMETHODCALLTYPE SetFVF(DWORD fvf) override { return call(12, fvf); }
    HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9 *s) override { return call(13, s); }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT index, const FLOAT *v, UINT count) override { return call(14, index, v, count); }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT index, const INT *v, UINT count) override { return call(15, index, v, count); }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT index, const BOOL *v, UINT count) override { return call(16, index, v, count); }
    HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9 *s) override { return call(17, s); }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT index, const FLOAT *v, UINT count) override { return call(18, index, v, count); }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT index, const INT *v, UINT count) override { return call(19, index, v, count); }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT index, const BOOL *v, UINT count) override { return call(20, index, v, count); }

private:
    template <class T> static uint64_t bits_of(T value)
    {
        uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof value);
        return bits;
    }
    template <class... A> HRESULT call(int slot, A... arguments) const
    {
        const uint64_t words[] = {bits_of(at), bits_of(arguments)...};
        return static_cast<HRESULT>(guest_callback64((*static_cast<const uint64_t *const *>(at))[slot], words, 1 + static_cast<int>(sizeof...(A))).whole);
    }
    void *at;
};
ID3DXEffectStateManager *manager_of(ID3DXEffectStateManager *program)
{
    static std::unordered_map<const void *, std::unique_ptr<GuestManager>> all; // by address: they stay
    if (guest_module_at64(**reinterpret_cast<const uint64_t *const *>(program)) < 0) return program;
    std::unique_ptr<GuestManager> &manager = all[program];
    if (!manager) manager = std::make_unique<GuestManager>(program);
    return manager.get();
}
[[maybe_unused]] const bool manager_is_set = (kit_d3dx_manager = manager_of, true);
}

BRIDGE_TABLE64(guest_d3d9_calls64) {
#include "calls64_d3d9.inc"
    {nullptr, nullptr, nullptr},
};

static int own_D3DPERF_BeginEvent(D3DCOLOR, const WCHAR *) { return 0; }
static int own_D3DPERF_EndEvent() { return 0; }
static void own_D3DPERF_SetMarker(D3DCOLOR, const WCHAR *) {}
static void own_D3DPERF_SetOptions(DWORD) {}
static DWORD own_D3DPERF_GetStatus() { return 0; }
static void own_D3DPERF_SetRegion(D3DCOLOR, const WCHAR *) {}
static BOOL own_D3DPERF_QueryRepeatFrame() { return FALSE; }
BRIDGE_TABLE64(guest_d3d9_64) {
    OWN64(D3DPERF_BeginEvent), OWN64(D3DPERF_EndEvent), OWN64(D3DPERF_SetMarker), OWN64(D3DPERF_SetOptions), OWN64(D3DPERF_GetStatus), OWN64(D3DPERF_SetRegion), OWN64(D3DPERF_QueryRepeatFrame), {nullptr, nullptr, nullptr},
};

// -- Pictures from files: the kit's calls for files in memory, with the file read first ------------------------------------

static HANDLE open_file(const char *path) { return CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr); }
static HANDLE open_file(const WCHAR *path) { return CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr); }
template <class C> static bool read_picture(const C *path, std::string &bytes) { return path && read_open_file(open_file(path), bytes, 256 << 20) && !bytes.empty(); }

template <class T> static void clear(T) {}
template <class I> static void clear(I **out) { if (out) *out = nullptr; }

// FromFile<char or WCHAR, the call for a file in memory>: the same arguments, with a path in place of the data and its size.
template <class C, auto Memory> struct FromFile;
template <class C, class... Rest, HRESULT(WINAPI *Memory)(LPCVOID, UINT, Rest...)> struct FromFile<C, Memory> {
    static HRESULT call(const C *path, Rest... rest)
    {
        std::string bytes;
        return path ? read_picture(path, bytes) ? Memory(bytes.data(), static_cast<UINT>(bytes.size()), rest...) : D3DXERR_INVALIDDATA : D3DERR_INVALIDCALL;
    }
};
template <class C, class Device, class... Rest, HRESULT(WINAPI *Memory)(Device, LPCVOID, UINT, Rest...)> struct FromFile<C, Memory> {
    static HRESULT call(Device device, const C *path, Rest... rest)
    {
        std::string bytes;
        (clear(rest), ...);
        if (!device || !path) return D3DERR_INVALIDCALL;
        return read_picture(path, bytes) ? Memory(device, bytes.data(), static_cast<UINT>(bytes.size()), rest...) : D3DXERR_INVALIDDATA;
    }
};
template <class C, class Target, class Palette, class Part, class... Rest, HRESULT(WINAPI *Memory)(Target, Palette, Part, LPCVOID, UINT, Rest...)> struct FromFile<C, Memory> {
    static HRESULT call(Target target, Palette palette, Part part, const C *path, Rest... rest)
    {
        std::string bytes;
        if (!target || !path) return D3DERR_INVALIDCALL;
        return read_picture(path, bytes) ? Memory(target, palette, part, bytes.data(), static_cast<UINT>(bytes.size()), rest...) : D3DXERR_INVALIDDATA;
    }
};

// -- Shaders ---------------------------------------------------------------------------------------------------------------

static HRESULT refused(ID3DXBuffer **errors, const char *call, const std::string &why, HRESULT result)
{
    std::fprintf(stderr, "%s: %s\n", call, why.c_str());
    if (errors && kit_d3dx_buffer(why.c_str(), why.size() + 1, errors) >= 0) com_seen(*errors); // the bridge looks only at what calls that went well give
    return result;
}
static HRESULT compile(const char *call, const std::string &source, const void *whole, const std::string &folder, const Macro *macros, uint64_t include, const char *entry, const char *profile,
                       DWORD flags, ID3DXBuffer **code, ID3DXBuffer **errors, ID3DXConstantTable **constants)
{
    clear(code), clear(errors), clear(constants);
    if (!entry || !profile) return D3DERR_INVALIDCALL;
    if (flags & ~0x1f7ffu) return refused(errors, call, "error: flags that D3DX does not have\n", E_INVALIDARG);
    std::string text, error;
    std::vector<uint32_t> words;
    if (!expanded(text, source, macros, include, folder, error, whole) || !hlsl_compile(text.data(), text.size(), entry, profile, words, error))
        return refused(errors, call, "error: " + (error.empty() ? "the shader does not compile" : error) + "\n", D3DERR_INVALIDCALL);
    bool known = false;
    const std::vector<BYTE> table = build_constant_table(text, entry, profile, flags, known);
    if (known) put_constant_table(words, table);
    if (constants) {
        if (!known) return refused(errors, call, "error: there is no table of this shader's constants\n", E_NOTIMPL);
        const HRESULT made = kit_d3dx_constant_table(table.data(), table.size(), constants);
        if (made < 0) return made;
    }
    return code ? kit_d3dx_buffer(words.data(), words.size() * 4, code) : D3D_OK;
}
static HRESULT own_D3DXCompileShader(const char *source, UINT size, const Macro *macros, uint64_t include, const char *entry, const char *profile, DWORD flags,
                                     ID3DXBuffer **code, ID3DXBuffer **errors, ID3DXConstantTable **constants)
{
    if (!source) return clear(code), clear(errors), clear(constants), D3DERR_INVALIDCALL;
    return compile("D3DXCompileShader", std::string(source, size), source, "", macros, include, entry, profile, flags, code, errors, constants);
}
static std::string folder_of(const char *path) { return dir_of(path); }
static std::string folder_of(const WCHAR *path) { return dir_of(narrow64(path)); }
template <class C> static HRESULT compile_file(const C *path, const Macro *macros, uint64_t include, const char *entry, const char *profile, DWORD flags,
                                               ID3DXBuffer **code, ID3DXBuffer **errors, ID3DXConstantTable **constants)
{
    std::string text;
    clear(code), clear(errors), clear(constants);
    if (!path || !read_open_file(open_file(path), text)) return refused(errors, "D3DXCompileShaderFromFile", "error: the file cannot be read\n", D3DXERR_INVALIDDATA);
    return compile("D3DXCompileShaderFromFile", text, text.c_str(), folder_of(path), macros, include, entry, profile, flags, code, errors, constants);
}
static HRESULT assemble(const char *call, const std::string &source, const void *whole, const std::string &folder, const Macro *macros, uint64_t include, DWORD flags, ID3DXBuffer **code, ID3DXBuffer **errors)
{
    clear(code), clear(errors);
    if (flags & ~0x1f7ffu) return refused(errors, call, "error: flags that D3DX does not have\n", E_INVALIDARG);
    std::string text, error;
    std::vector<uint32_t> words;
    if (!expanded(text, source, macros, include, folder, error, whole)) error = "error: " + error;
    else if (shader_assemble(text, words, error)) return code ? kit_d3dx_buffer(words.data(), words.size() * 4, code) : D3D_OK;
    return refused(errors, call, error + "\n", D3DXERR_INVALIDDATA);
}
static HRESULT own_D3DXAssembleShader(const char *source, UINT size, const Macro *macros, uint64_t include, DWORD flags, ID3DXBuffer **code, ID3DXBuffer **errors)
{
    if (!source) return clear(code), clear(errors), D3DERR_INVALIDCALL;
    return assemble("D3DXAssembleShader", std::string(source, size), source, "", macros, include, flags, code, errors);
}
template <class C> static HRESULT assemble_file(const C *path, const Macro *macros, uint64_t include, DWORD flags, ID3DXBuffer **code, ID3DXBuffer **errors)
{
    std::string text;
    clear(code), clear(errors);
    if (!path || !read_open_file(open_file(path), text)) return refused(errors, "D3DXAssembleShaderFromFile", "error: the file cannot be read\n", D3DXERR_INVALIDDATA);
    return assemble("D3DXAssembleShaderFromFile", text, text.c_str(), folder_of(path), macros, include, flags, code, errors);
}

// Shaders and effects as text, and the preprocessor alone.
static HRESULT give_text(const std::string &text, ID3DXBuffer **out) { return kit_d3dx_buffer(text.c_str(), text.size() + 1, out); }
static HRESULT own_D3DXDisassembleShader(const DWORD *code, BOOL color, const char *comments, ID3DXBuffer **out)
{
    std::string text;
    clear(out);
    if (!code || !out || !shader_disassemble(reinterpret_cast<const uint32_t *>(code), D3DXGetShaderSize(code) / 4, color != 0, comments, text)) return D3DERR_INVALIDCALL;
    return give_text(text, out);
}
static HRESULT own_D3DXDisassembleEffect(ID3DXEffect *effect, BOOL color, ID3DXBuffer **out)
{
    std::string text;
    clear(out);
    return out && effect && effect_disassemble(effect, color != 0, text) ? give_text(text, out) : D3DERR_INVALIDCALL;
}
static HRESULT preprocess(const std::string &source, const void *whole, const std::string &folder, const Macro *macros, uint64_t include, ID3DXBuffer **out, ID3DXBuffer **errors)
{
    std::string text, error;
    if (expanded(text, source, macros, include, folder, error, whole)) {
        try {
            return give_text(hlsl::preprocessed_text(text), out);
        } catch (const std::exception &e) { error = e.what(); }
    }
    return refused(errors, "D3DXPreprocessShader", "error: " + error + "\n", D3DXERR_INVALIDDATA);
}
static HRESULT own_D3DXPreprocessShader(const char *source, UINT size, const Macro *macros, uint64_t include, ID3DXBuffer **out, ID3DXBuffer **errors)
{
    clear(out), clear(errors);
    return source && out ? preprocess(std::string(source, size), source, "", macros, include, out, errors) : D3DERR_INVALIDCALL;
}
template <class C> static HRESULT preprocess_file(const C *path, const Macro *macros, uint64_t include, ID3DXBuffer **out, ID3DXBuffer **errors)
{
    std::string text;
    clear(out), clear(errors);
    if (!path || !out) return D3DERR_INVALIDCALL;
    if (!read_open_file(open_file(path), text)) return refused(errors, "D3DXPreprocessShaderFromFile", "error: the file cannot be read\n", D3DXERR_INVALIDDATA);
    return preprocess(text, text.c_str(), folder_of(path), macros, include, out, errors);
}

// The same from a resource, which is raw data.
static bool resource_text(HMODULE module, const char *name, std::string &text, WORD type = 10 /* RT_RCDATA */)
{
    const HRSRC found = name ? FindResourceA(module, name, MAKEINTRESOURCEA(type)) : nullptr;
    const HGLOBAL loaded = found ? LoadResource(module, found) : nullptr;
    const void *data = loaded ? LockResource(loaded) : nullptr;
    return data && (text.assign(static_cast<const char *>(data), SizeofResource(module, found)), !text.empty());
}
static bool resource_text(HMODULE module, const WCHAR *name, std::string &text)
{
    return reinterpret_cast<uintptr_t>(name) < 0x10000 ? resource_text(module, reinterpret_cast<const char *>(name), text) : resource_text(module, narrow64(name).c_str(), text);
}
template <class C> static HRESULT compile_resource(HMODULE module, const C *name, const Macro *macros, uint64_t include, const char *entry, const char *profile, DWORD flags,
                                                   ID3DXBuffer **code, ID3DXBuffer **errors, ID3DXConstantTable **constants)
{
    std::string text;
    if (resource_text(module, name, text)) return compile("D3DXCompileShaderFromResource", text, text.c_str(), "", macros, include, entry, profile, flags, code, errors, constants);
    return clear(code), clear(errors), clear(constants), name ? D3DXERR_INVALIDDATA : D3DERR_INVALIDCALL;
}
template <class C> static HRESULT assemble_resource(HMODULE module, const C *name, const Macro *macros, uint64_t include, DWORD flags, ID3DXBuffer **code, ID3DXBuffer **errors)
{
    std::string text;
    if (resource_text(module, name, text)) return assemble("D3DXAssembleShaderFromResource", text, text.c_str(), "", macros, include, flags, code, errors);
    return clear(code), clear(errors), name ? D3DXERR_INVALIDDATA : D3DERR_INVALIDCALL;
}
template <class C> static HRESULT preprocess_resource(HMODULE module, const C *name, const Macro *macros, uint64_t include, ID3DXBuffer **out, ID3DXBuffer **errors)
{
    std::string text;
    clear(out), clear(errors);
    if (!name || !out) return D3DERR_INVALIDCALL;
    return resource_text(module, name, text) ? preprocess(text, text.c_str(), "", macros, include, out, errors) : D3DXERR_INVALIDDATA;
}

static bool with_includes(std::string &out, const std::string &source, const D3DXMACRO *macros, ID3DXInclude *include, const char *folder, std::string &error)
{
    return expanded(out, source, reinterpret_cast<const Macro *>(macros), reinterpret_cast<uint64_t>(include), folder, error);
}
[[maybe_unused]] static const bool effects_as_text = (effect_includes = with_includes, true);

#define FORM64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
#define BOTH64(narrow, wide, memory) FORM64(narrow, FromFile<char, &memory>::call), FORM64(wide, FromFile<WCHAR, &memory>::call)
BRIDGE_TABLE64(guest_d3dx64) {
    BOTH64("D3DXGetImageInfoFromFileA", "D3DXGetImageInfoFromFileW", D3DXGetImageInfoFromFileInMemory),
    BOTH64("D3DXCreateTextureFromFileA", "D3DXCreateTextureFromFileW", D3DXCreateTextureFromFileInMemory),
    BOTH64("D3DXCreateTextureFromFileExA", "D3DXCreateTextureFromFileExW", D3DXCreateTextureFromFileInMemoryEx),
    BOTH64("D3DXCreateCubeTextureFromFileA", "D3DXCreateCubeTextureFromFileW", D3DXCreateCubeTextureFromFileInMemory),
    BOTH64("D3DXCreateCubeTextureFromFileExA", "D3DXCreateCubeTextureFromFileExW", D3DXCreateCubeTextureFromFileInMemoryEx),
    BOTH64("D3DXCreateVolumeTextureFromFileA", "D3DXCreateVolumeTextureFromFileW", D3DXCreateVolumeTextureFromFileInMemory),
    BOTH64("D3DXCreateVolumeTextureFromFileExA", "D3DXCreateVolumeTextureFromFileExW", D3DXCreateVolumeTextureFromFileInMemoryEx),
    BOTH64("D3DXLoadSurfaceFromFileA", "D3DXLoadSurfaceFromFileW", D3DXLoadSurfaceFromFileInMemory),
    BOTH64("D3DXLoadVolumeFromFileA", "D3DXLoadVolumeFromFileW", D3DXLoadVolumeFromFileInMemory),
    OWN64(D3DXCompileShader),
    FORM64("D3DXCompileShaderFromFileA", compile_file<char>), FORM64("D3DXCompileShaderFromFileW", compile_file<WCHAR>),
    OWN64(D3DXAssembleShader),
    FORM64("D3DXAssembleShaderFromFileA", assemble_file<char>), FORM64("D3DXAssembleShaderFromFileW", assemble_file<WCHAR>),
    OWN64(D3DXDisassembleShader), OWN64(D3DXDisassembleEffect), OWN64(D3DXPreprocessShader),
    FORM64("D3DXLoadMeshHierarchyFromXA", d3dx_frames64::load<D3DXLoadMeshHierarchyFromXA, const char *>),
    FORM64("D3DXLoadMeshHierarchyFromXW", d3dx_frames64::load<D3DXLoadMeshHierarchyFromXW, const WCHAR *>),
    FORM64("D3DXLoadMeshHierarchyFromXInMemory", d3dx_frames64::load<D3DXLoadMeshHierarchyFromXInMemory, const void *, DWORD>),
    FORM64("D3DXSaveMeshHierarchyToFileA", d3dx_frames64::save<D3DXSaveMeshHierarchyToFileA, char>),
    FORM64("D3DXSaveMeshHierarchyToFileW", d3dx_frames64::save<D3DXSaveMeshHierarchyToFileW, WCHAR>), FORM64("D3DXFrameDestroy", d3dx_frames64::destroy),
    FORM64("D3DXCompileShaderFromResourceA", compile_resource<char>), FORM64("D3DXCompileShaderFromResourceW", compile_resource<WCHAR>),
    FORM64("D3DXAssembleShaderFromResourceA", assemble_resource<char>), FORM64("D3DXAssembleShaderFromResourceW", assemble_resource<WCHAR>),
    FORM64("D3DXPreprocessShaderFromResourceA", preprocess_resource<char>), FORM64("D3DXPreprocessShaderFromResourceW", preprocess_resource<WCHAR>),
    FORM64("D3DXPreprocessShaderFromFileA", preprocess_file<char>), FORM64("D3DXPreprocessShaderFromFileW", preprocess_file<WCHAR>),
    {nullptr, nullptr, nullptr},
};

// -- What the kit does not have --------------------------------------------------------------------------------------------

static void missing(Cpu64 *c, const char *name, int arguments, int out, int number, const char *what)
{
    static std::vector<const char *> said;
    for (int i = out; i >= 0 && i < (out ? arguments : 1); ++i) {
        const uint64_t place = reinterpret_cast<const uint64_t *>(rest64(c, 0))[i];
        if (place && i && i == number) *reinterpret_cast<uint32_t *>(place) = 0;
        else if (place) M64(place) = 0;
    }
    if (std::find(said.begin(), said.end(), name) == said.end()) said.push_back(name), std::fprintf(stderr, "D3DX9: %s is not implemented by the porting kit (%s)\n", name, what);
    finish64(c, static_cast<uint32_t>(E_NOTIMPL));
}
#define MISSING64(name, arguments, out, number, what) static void raw_##name(Cpu64 *c) { missing(c, #name, arguments, out, number, what); }
#include "bridge64_d3dx_missing.inc"
#undef MISSING64
#define MISSING64(name, arguments, out, number, what) RAW64(name),
BRIDGE_TABLE64(guest_d3dx_missing64) {
#include "bridge64_d3dx_missing.inc"
    {nullptr, nullptr, nullptr},
};
