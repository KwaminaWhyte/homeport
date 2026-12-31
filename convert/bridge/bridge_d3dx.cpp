// D3DX for 32-bit programs: shader constants, buffers, sprites, fonts, lines and effects. The kit's objects keep what a program may look at in its own memory,
// so names, handles and data have addresses that it can use.
#include "bridge_d3d9.h"
#include "com_guest.h"
#include "effect_includes.h"
#include "hlsl_includes.h"
#include "../../kit/src/d3d9/d3dx_math.h"
#include "../../kit/src/d3dx/memory.h"

#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <vector>

SAME_LAYOUT(D3DXVECTOR4, 16);
SAME_LAYOUT(D3DXMATRIX, 64);
SAME_LAYOUT(D3DXVECTOR2, 8);
SAME_LAYOUT(D3DXVECTOR3, 12);
SAME_LAYOUT(D3DXFONT_DESCA, 56);
SAME_LAYOUT(D3DXFONT_DESCW, 88);
SAME_LAYOUT(TEXTMETRICW, 60);
COM_INTERFACE(ID3DXBuffer)
COM_INTERFACE(ID3DXConstantTable)
COM_INTERFACE(ID3DXSprite)
COM_INTERFACE(ID3DXFont)
COM_INTERFACE(ID3DXLine)
COM_INTERFACE(ID3DXEffect)
COM_INTERFACE(ID3DXEffectPool)
COM_INTERFACE(IDirect3DDevice9)
COM_INTERFACE(IDirect3DTexture9)
COM_INTERFACE(IDirect3DBaseTexture9)
COM_INTERFACE(IDirect3DVertexShader9)
COM_INTERFACE(IDirect3DPixelShader9)

static void *take_guest_memory(size_t bytes)
{
    const uint32_t address = bytes < 0x40000000 ? guest_alloc(static_cast<uint32_t>(bytes)) : 0;
    return address ? &M8(address) : nullptr;
}
static void give_guest_memory(void *block) { guest_free(guest_address(block)); }
static void *place_in_guest(unsigned address) { return address ? &M8(address) : nullptr; }
static void *object_in_guest(unsigned number) { return com_object(number); }
[[maybe_unused]] static const bool memory_is_set = (kit_d3dx_memory = {take_guest_memory, give_guest_memory, guest_address, place_in_guest, object_in_guest}, true);

static ID3DXConstantTable *table_of(Cpu *c) { return static_cast<ID3DXConstantTable *>(com_object(argument(c, 0))); }
static uint32_t text_address(const char *text) { return text && in_guest(text) ? guest_address(text) : 0; }

static void bridge_ID3DXConstantTable_GetDesc(Cpu *c)
{
    const uint32_t out = argument(c, 1);
    D3DXCONSTANTTABLE_DESC desc = {};
    const HRESULT hr = table_of(c)->GetDesc(out ? &desc : nullptr);
    if (SUCCEEDED(hr)) M32(out) = text_address(desc.Creator), M32(out + 4) = desc.Version, M32(out + 8) = desc.Constants;
    finish(c, static_cast<uint32_t>(hr), 2);
}
static void bridge_ID3DXConstantTable_GetConstantDesc(Cpu *c)
{
    const uint32_t out = argument(c, 2), count_at = argument(c, 3);
    UINT found = 0;
    HRESULT hr = table_of(c)->GetConstantDesc(pointer<const char>(argument(c, 1)), nullptr, &found);
    if (SUCCEEDED(hr)) {
        const UINT room = count_at ? M32(count_at) : 1;
        std::vector<D3DXCONSTANT_DESC> all(found);
        hr = table_of(c)->GetConstantDesc(pointer<const char>(argument(c, 1)), all.data(), &found);
        for (UINT i = 0; out && i < found && i < room; ++i) {
            const D3DXCONSTANT_DESC &d = all[i];
            const uint32_t words[] = {text_address(d.Name), static_cast<uint32_t>(d.RegisterSet), d.RegisterIndex, d.RegisterCount, static_cast<uint32_t>(d.Class), static_cast<uint32_t>(d.Type),
                                      d.Rows, d.Columns, d.Elements, d.StructMembers, d.Bytes, text_address(static_cast<const char *>(d.DefaultValue))};
            std::memcpy(&M8(out + i * sizeof words), words, sizeof words);
        }
        if (count_at) M32(count_at) = found;
    }
    finish(c, static_cast<uint32_t>(hr), 4);
}
template <auto Method> static void set_by_pointers(Cpu *c) // the program's list has 32-bit addresses
{
    const uint32_t list = argument(c, 3), count = argument(c, 4);
    std::vector<const D3DXMATRIX *> matrices;
    D3DXCONSTANT_DESC desc = {};
    if (list && SUCCEEDED(table_of(c)->GetConstantDesc(pointer<const char>(argument(c, 2)), &desc, nullptr))) {
        for (uint32_t i = 0; i < count && i < desc.Elements; ++i) matrices.push_back(M32(list + i * 4) ? pointer<const D3DXMATRIX>(M32(list + i * 4)) : nullptr);
    }
    const HRESULT hr = (table_of(c)->*Method)(static_cast<IDirect3DDevice9 *>(com_object(argument(c, 1))), pointer<const char>(argument(c, 2)), list ? matrices.data() : nullptr,
                                             list ? static_cast<UINT>(matrices.size()) : count);
    finish(c, static_cast<uint32_t>(hr), 5);
}
static void bridge_D3DXFindShaderComment(Cpu *c)
{
    const uint32_t out = argument(c, 2), bytes_out = argument(c, 3);
    LPCVOID data = nullptr;
    UINT bytes = 0;
    const HRESULT hr = D3DXFindShaderComment(pointer<const DWORD>(argument(c, 0)), argument(c, 1), &data, &bytes);
    if (out) M32(out) = data ? guest_address(data) : 0;
    if (bytes_out) M32(bytes_out) = bytes;
    finish(c, static_cast<uint32_t>(hr), 4);
}
template <LPCSTR(WINAPI *Profile)(LPDIRECT3DDEVICE9)> static void profile_of(Cpu *c)
{
    static std::map<std::string, uint32_t> copies; // these texts stay
    const char *name = Profile(static_cast<IDirect3DDevice9 *>(com_object(argument(c, 0))));
    uint32_t address = 0;
    if (name) {
        uint32_t &copy = copies[name];
        if (!copy) copy = guest_copy(name, std::strlen(name) + 1);
        address = copy;
    }
    finish(c, address, 1);
}

// -- Effects: descriptions with addresses, and values with addresses in them ------------------------------------------------

static ID3DXEffect *effect_of(Cpu *c) { return static_cast<ID3DXEffect *>(com_object(argument(c, 0))); }
static const char *handle_at(Cpu *c, size_t i) { return pointer<const char>(argument(c, i)); }
static void put(uint32_t out, std::initializer_list<uint32_t> words) { for (uint32_t word : words) M32(out) = word, out += 4; }
// Bytes in the program's memory: an address takes 4 there.
static uint32_t bytes_of(ID3DXEffect *effect, const D3DXPARAMETER_DESC &d, D3DXHANDLE handle)
{
    if (d.Class == D3DXPC_OBJECT) return 4 * (d.Elements ? d.Elements : 1);
    if (d.Class != D3DXPC_STRUCT) return d.Bytes;
    uint32_t bytes = 0;
    for (UINT i = 0; i < d.StructMembers; ++i) {
        const D3DXHANDLE member = effect->GetParameter(handle, i);
        D3DXPARAMETER_DESC one = {};
        effect->GetParameterDesc(member, &one);
        bytes += bytes_of(effect, one, member);
    }
    return bytes * (d.Elements ? d.Elements : 1);
}
template <class Desc> static HRESULT described(HRESULT (STDMETHODCALLTYPE ID3DXBaseEffect::*get)(D3DXHANDLE, Desc *), Cpu *c, Desc &desc)
{
    return (effect_of(c)->*get)(handle_at(c, 1), argument(c, 2) ? &desc : nullptr);
}
static void bridge_ID3DXEffect_GetDesc(Cpu *c)
{
    D3DXEFFECT_DESC d = {};
    const HRESULT hr = effect_of(c)->GetDesc(argument(c, 1) ? &d : nullptr);
    if (SUCCEEDED(hr)) put(argument(c, 1), {text_address(d.Creator), d.Parameters, d.Techniques, d.Functions});
    finish(c, static_cast<uint32_t>(hr), 2);
}
static void bridge_ID3DXEffect_GetParameterDesc(Cpu *c)
{
    D3DXPARAMETER_DESC d = {};
    const HRESULT hr = described(&ID3DXBaseEffect::GetParameterDesc, c, d);
    if (SUCCEEDED(hr)) put(argument(c, 2), {text_address(d.Name), text_address(d.Semantic), static_cast<uint32_t>(d.Class), static_cast<uint32_t>(d.Type), d.Rows, d.Columns, d.Elements,
                                            d.Annotations, d.StructMembers, static_cast<uint32_t>(d.Flags), bytes_of(effect_of(c), d, handle_at(c, 1))});
    finish(c, static_cast<uint32_t>(hr), 3);
}
static void bridge_ID3DXEffect_GetTechniqueDesc(Cpu *c)
{
    D3DXTECHNIQUE_DESC d = {};
    const HRESULT hr = described(&ID3DXBaseEffect::GetTechniqueDesc, c, d);
    if (SUCCEEDED(hr)) put(argument(c, 2), {text_address(d.Name), d.Passes, d.Annotations});
    finish(c, static_cast<uint32_t>(hr), 3);
}
static void bridge_ID3DXEffect_GetPassDesc(Cpu *c)
{
    D3DXPASS_DESC d = {};
    const HRESULT hr = described(&ID3DXBaseEffect::GetPassDesc, c, d);
    const auto code = [](const DWORD *at) { return at ? guest_address(at) : 0; };
    if (SUCCEEDED(hr)) put(argument(c, 2), {text_address(d.Name), d.Annotations, code(d.pVertexShaderFunction), code(d.pPixelShaderFunction)});
    finish(c, static_cast<uint32_t>(hr), 3);
}
static void bridge_ID3DXEffect_GetFunctionDesc(Cpu *c)
{
    D3DXFUNCTION_DESC d = {};
    const HRESULT hr = described(&ID3DXBaseEffect::GetFunctionDesc, c, d);
    if (SUCCEEDED(hr)) put(argument(c, 2), {text_address(d.Name), d.Annotations});
    finish(c, static_cast<uint32_t>(hr), 3);
}
// One value to or from the program's memory, which goes on behind it.
static HRESULT copy_value(ID3DXEffect *effect, D3DXHANDLE handle, uint32_t &at, bool set)
{
    D3DXPARAMETER_DESC d = {};
    HRESULT hr = effect->GetParameterDesc(handle, &d);
    if (FAILED(hr)) return hr;
    if (d.Class <= D3DXPC_MATRIX_COLUMNS) {
        hr = set ? effect->SetValue(handle, &M8(at), d.Bytes) : effect->GetValue(handle, &M8(at), d.Bytes);
        at += d.Bytes;
        return hr;
    }
    if (d.Elements || d.Class == D3DXPC_STRUCT) {
        for (UINT i = 0; SUCCEEDED(hr) && i < (d.Elements ? d.Elements : d.StructMembers); ++i)
            hr = copy_value(effect, d.Elements ? effect->GetParameterElement(handle, i) : effect->GetParameter(handle, i), at, set);
        return hr;
    }
    const uint32_t place = at;
    at += 4;
    const bool text = d.Type == D3DXPT_STRING, texture = d.Type >= D3DXPT_TEXTURE && d.Type <= D3DXPT_TEXTURECUBE;
    if (set) {
        const void *value = text ? pointer<const void>(M32(place)) : com_object(M32(place));
        return effect->SetValue(handle, &value, sizeof value);
    }
    void *value = nullptr;
    hr = effect->GetValue(handle, &value, sizeof value);
    if (FAILED(hr)) return hr;
    if (text) M32(place) = text_address(static_cast<const char *>(value));
    else M32(place) = value ? com_number(static_cast<IUnknown *>(value), texture ? "IDirect3DBaseTexture9" : d.Type == D3DXPT_VERTEXSHADER ? "IDirect3DVertexShader9" : "IDirect3DPixelShader9") : 0;
    return hr;
}
static void any_value(Cpu *c, bool set)
{
    ID3DXEffect *effect = effect_of(c);
    const D3DXHANDLE handle = handle_at(c, 1);
    uint32_t at = argument(c, 2);
    D3DXPARAMETER_DESC d = {};
    HRESULT hr = at ? effect->GetParameterDesc(handle, &d) : D3DERR_INVALIDCALL;
    if (SUCCEEDED(hr)) hr = argument(c, 3) < bytes_of(effect, d, handle) ? D3DERR_INVALIDCALL : copy_value(effect, handle, at, set);
    finish(c, static_cast<uint32_t>(hr), 4);
}
static void bridge_ID3DXEffect_SetValue(Cpu *c) { any_value(c, true); }
static void bridge_ID3DXEffect_GetValue(Cpu *c) { any_value(c, false); }
template <auto Method> static void matrix_list(Cpu *c)
{
    const uint32_t list = argument(c, 2), count = argument(c, 3);
    std::vector<D3DXMATRIX *> matrices;
    D3DXPARAMETER_DESC d = {};
    if (list && SUCCEEDED(effect_of(c)->GetParameterDesc(handle_at(c, 1), &d)))
        for (uint32_t i = 0; i < count && i < d.Elements; ++i) matrices.push_back(M32(list + i * 4) ? pointer<D3DXMATRIX>(M32(list + i * 4)) : nullptr);
    D3DXMATRIX *none = nullptr, **all = matrices.empty() ? &none : matrices.data();
    HRESULT hr;
    if constexpr (std::is_invocable_v<decltype(Method), ID3DXEffect *, D3DXHANDLE, D3DXMATRIX **, UINT>) hr = (effect_of(c)->*Method)(handle_at(c, 1), list ? all : nullptr, static_cast<UINT>(matrices.size()));
    else hr = (effect_of(c)->*Method)(handle_at(c, 1), list ? const_cast<const D3DXMATRIX **>(all) : nullptr, static_cast<UINT>(matrices.size()));
    finish(c, static_cast<uint32_t>(hr), 4);
}

// The program's own object that gets an effect's settings. What the kit points to is copied to the program's memory.
class GuestManager final : public ID3DXEffectStateManager {
public:
    explicit GuestManager(uint32_t address) : at(address) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **out) override { return *out = nullptr, E_NOINTERFACE; } // the kit asks for nothing
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(call(1)); }
    ULONG STDMETHODCALLTYPE Release() override { return static_cast<ULONG>(call(2)); }
    HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX *m) override { return call(3, state, lent(m, sizeof *m)); }
    HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9 *m) override { return call(4, lent(m, sizeof *m)); }
    HRESULT STDMETHODCALLTYPE SetLight(DWORD index, const D3DLIGHT9 *l) override { return call(5, index, lent(l, sizeof *l)); }
    HRESULT STDMETHODCALLTYPE LightEnable(DWORD index, BOOL on) override { return call(6, index, on); }
    HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE state, DWORD value) override { return call(7, state, value); }
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirect3DBaseTexture9 *t) override { return call(8, stage, wrap_d3d9(t, "IDirect3DBaseTexture9")); }
    HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) override { return call(9, stage, type, value); }
    HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) override { return call(10, sampler, type, value); }
    HRESULT STDMETHODCALLTYPE SetNPatchMode(FLOAT segments) override
    {
        uint32_t bits;
        std::memcpy(&bits, &segments, 4);
        return call(11, bits);
    }
    HRESULT STDMETHODCALLTYPE SetFVF(DWORD fvf) override { return call(12, fvf); }
    HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9 *s) override { return call(13, wrap_d3d9(s, "IDirect3DVertexShader9")); }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT index, const FLOAT *v, UINT count) override { return call(14, index, lent(v, size_t(count) * 16), count); }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT index, const INT *v, UINT count) override { return call(15, index, lent(v, size_t(count) * 16), count); }
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT index, const BOOL *v, UINT count) override { return call(16, index, lent(v, size_t(count) * 4), count); }
    HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9 *s) override { return call(17, wrap_d3d9(s, "IDirect3DPixelShader9")); }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT index, const FLOAT *v, UINT count) override { return call(18, index, lent(v, size_t(count) * 16), count); }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT index, const INT *v, UINT count) override { return call(19, index, lent(v, size_t(count) * 16), count); }
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT index, const BOOL *v, UINT count) override { return call(20, index, lent(v, size_t(count) * 4), count); }
    const uint32_t at;

private:
    template <class... A> HRESULT call(uint32_t slot, A... arguments)
    {
        const uint32_t words[] = {static_cast<uint32_t>(arguments)..., 0};
        uint32_t result = 0;
        com_guest_call(at, slot, words, static_cast<int>(sizeof...(A)), &result);
        return static_cast<HRESULT>(result);
    }
    uint32_t lent(const void *data, size_t bytes) // one place for all calls: a method is done with it when it returns
    {
        if (bytes > room) {
            if (place) guest_free(place);
            place = guest_alloc(static_cast<uint32_t>(bytes)), room = place ? bytes : 0;
        }
        if (place && bytes) std::memcpy(&M8(place), data, bytes);
        return place;
    }
    uint32_t place = 0;
    size_t room = 0;
};
static void bridge_ID3DXEffect_SetStateManager(Cpu *c)
{
    static std::map<uint32_t, std::unique_ptr<GuestManager>> all; // by address: they stay
    const uint32_t at = argument(c, 1);
    std::unique_ptr<GuestManager> *manager = at ? &all[at] : nullptr;
    if (manager && !*manager) *manager = std::make_unique<GuestManager>(at);
    finish(c, static_cast<uint32_t>(effect_of(c)->SetStateManager(manager ? manager->get() : nullptr)), 2);
}
static void bridge_ID3DXEffect_GetStateManager(Cpu *c)
{
    ID3DXEffectStateManager *manager = nullptr;
    const HRESULT hr = effect_of(c)->GetStateManager(argument(c, 1) ? &manager : nullptr);
    if (SUCCEEDED(hr)) M32(argument(c, 1)) = manager ? static_cast<GuestManager *>(manager)->at : 0;
    finish(c, static_cast<uint32_t>(hr), 2);
}

// Making one. Macros and an include object count for effects as text alone.
static std::vector<D3DXMACRO> macros_at(uint32_t at) // with an empty one at the end
{
    std::vector<D3DXMACRO> macros;
    for (; at && M32(at) && macros.size() < 4096; at += 8) macros.push_back({pointer<const char>(M32(at)), pointer<const char>(M32(at + 4))});
    return macros.push_back({nullptr, nullptr}), macros;
}
static bool with_includes(std::string &out, const std::string &source, const D3DXMACRO *macros, ID3DXInclude *include, const char *folder, std::string &error)
{
    std::string text;
    std::set<std::string> known;
    for (; macros && macros->Name; ++macros) text += std::string("#define ") + macros->Name + " " + (macros->Definition ? macros->Definition : "1") + "\n";
    return expand_includes(out, text + source, GuestInclude(include ? guest_address(include) : 0), uint32_t(0), folder, 0, known, error);
}
[[maybe_unused]] static const bool effects_as_text = (effect_includes = with_includes, true);
static ID3DXInclude *include_at(uint32_t at) { return at ? reinterpret_cast<ID3DXInclude *>(&M8(at)) : nullptr; }
struct EffectPlaces {
    uint32_t effect_at, errors_at;
    ID3DXEffect *effect = nullptr;
    ID3DXBuffer *errors = nullptr;
    ID3DXEffect **made() { return effect_at ? &effect : nullptr; }
    ID3DXBuffer **said() { return errors_at ? &errors : nullptr; }
    void done(Cpu *c, HRESULT hr, size_t arguments)
    {
        if (effect_at) M32(effect_at) = effect ? com_number(effect, "ID3DXEffect") : 0;
        if (errors_at) M32(errors_at) = errors ? com_number(errors, "ID3DXBuffer") : 0;
        finish(c, static_cast<uint32_t>(hr), arguments);
    }
};
template <size_t More> static void create_effect(Cpu *c) // More: 1 when the names of parameters to skip stand before the flags
{
    EffectPlaces places = {argument(c, 7 + More), argument(c, 8 + More)};
    const HRESULT hr = D3DXCreateEffectEx(static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0))), pointer<const void>(argument(c, 1)), argument(c, 2), macros_at(argument(c, 3)).data(), include_at(argument(c, 4)),
                                          More ? handle_at(c, 5) : nullptr, argument(c, 5 + More), static_cast<ID3DXEffectPool *>(d3d9_object(argument(c, 6 + More))), places.made(), places.said());
    places.done(c, hr, 9 + More);
}
template <auto Create, class Letter, size_t More> static void create_effect_from_file(Cpu *c)
{
    EffectPlaces places = {argument(c, 6 + More), argument(c, 7 + More)};
    const HRESULT hr = Create(static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0))), pointer<const Letter>(argument(c, 1)), macros_at(argument(c, 2)).data(), include_at(argument(c, 3)),
                              More ? handle_at(c, 4) : nullptr, argument(c, 4 + More), static_cast<ID3DXEffectPool *>(d3d9_object(argument(c, 5 + More))), places.made(), places.said());
    places.done(c, hr, 8 + More);
}
#define EFFECT(name) {"ID3DXEffect::" #name, automatic_method<ID3DXEffect, &ID3DXEffect::name>}

#define TABLE(name) METHOD(ID3DXConstantTable, name)
BRIDGE_TABLE(guest_bridge_d3dx) {
    CALL(D3DXCreateBuffer), CALL(D3DXGetShaderConstantTable), CALL(D3DXGetShaderConstantTableEx), OWN(D3DXFindShaderComment), CALL(D3DXGetShaderSize), CALL(D3DXGetShaderVersion),
    {"D3DXGetVertexShaderProfile", profile_of<D3DXGetVertexShaderProfile>}, {"D3DXGetPixelShaderProfile", profile_of<D3DXGetPixelShaderProfile>},
    CALL(D3DXCreateSprite), CALL(D3DXCreateLine), CALL(D3DXCreateFontA), CALL(D3DXCreateFontW), CALL(D3DXCreateFontIndirectA), CALL(D3DXCreateFontIndirectW),
    CALL(D3DXCreateEffectPool), {"D3DXCreateEffect", create_effect<0>}, {"D3DXCreateEffectEx", create_effect<1>},
    {"D3DXCreateEffectFromFileA", create_effect_from_file<D3DXCreateEffectFromFileExA, CHAR, 0>}, {"D3DXCreateEffectFromFileW", create_effect_from_file<D3DXCreateEffectFromFileExW, WCHAR, 0>},
    {"D3DXCreateEffectFromFileExA", create_effect_from_file<D3DXCreateEffectFromFileExA, CHAR, 1>}, {"D3DXCreateEffectFromFileExW", create_effect_from_file<D3DXCreateEffectFromFileExW, WCHAR, 1>},

    {"ID3DXBuffer::QueryInterface", com_query}, {"ID3DXBuffer::AddRef", com_addref}, {"ID3DXBuffer::Release", com_release},
    METHOD(ID3DXBuffer, GetBufferPointer), METHOD(ID3DXBuffer, GetBufferSize),

    {"ID3DXConstantTable::QueryInterface", com_query}, {"ID3DXConstantTable::AddRef", com_addref}, {"ID3DXConstantTable::Release", com_release},
    {"ID3DXConstantTable::GetBufferPointer", automatic_method<ID3DXBuffer, &ID3DXBuffer::GetBufferPointer>}, {"ID3DXConstantTable::GetBufferSize", automatic_method<ID3DXBuffer, &ID3DXBuffer::GetBufferSize>},
    OWN_METHOD(ID3DXConstantTable, GetDesc), OWN_METHOD(ID3DXConstantTable, GetConstantDesc), TABLE(GetSamplerIndex), TABLE(GetConstant), TABLE(GetConstantByName), TABLE(GetConstantElement),
    TABLE(SetDefaults), TABLE(SetValue), TABLE(SetBool), TABLE(SetBoolArray), TABLE(SetInt), TABLE(SetIntArray), TABLE(SetFloat), TABLE(SetFloatArray), TABLE(SetVector), TABLE(SetVectorArray),
    TABLE(SetMatrix), TABLE(SetMatrixArray), {"ID3DXConstantTable::SetMatrixPointerArray", set_by_pointers<&ID3DXConstantTable::SetMatrixPointerArray>},
    TABLE(SetMatrixTranspose), TABLE(SetMatrixTransposeArray), {"ID3DXConstantTable::SetMatrixTransposePointerArray", set_by_pointers<&ID3DXConstantTable::SetMatrixTransposePointerArray>},

    {"ID3DXSprite::QueryInterface", com_query}, {"ID3DXSprite::AddRef", com_addref}, {"ID3DXSprite::Release", com_release},
    METHOD(ID3DXSprite, GetDevice), METHOD(ID3DXSprite, GetTransform), METHOD(ID3DXSprite, SetTransform), METHOD(ID3DXSprite, SetWorldViewRH),
    METHOD(ID3DXSprite, SetWorldViewLH), METHOD(ID3DXSprite, Begin), METHOD(ID3DXSprite, Draw), METHOD(ID3DXSprite, Flush), METHOD(ID3DXSprite, End),
    METHOD(ID3DXSprite, OnLostDevice), METHOD(ID3DXSprite, OnResetDevice),

    {"ID3DXFont::QueryInterface", com_query}, {"ID3DXFont::AddRef", com_addref}, {"ID3DXFont::Release", com_release},
    METHOD(ID3DXFont, GetDevice), METHOD(ID3DXFont, GetDescA), METHOD(ID3DXFont, GetDescW), METHOD(ID3DXFont, GetTextMetricsA), METHOD(ID3DXFont, GetTextMetricsW),
    METHOD(ID3DXFont, GetDC), METHOD(ID3DXFont, GetGlyphData), METHOD(ID3DXFont, PreloadCharacters), METHOD(ID3DXFont, PreloadGlyphs), METHOD(ID3DXFont, PreloadTextA),
    METHOD(ID3DXFont, PreloadTextW), METHOD(ID3DXFont, DrawTextA), METHOD(ID3DXFont, DrawTextW), METHOD(ID3DXFont, OnLostDevice), METHOD(ID3DXFont, OnResetDevice),

    {"ID3DXLine::QueryInterface", com_query}, {"ID3DXLine::AddRef", com_addref}, {"ID3DXLine::Release", com_release},
    METHOD(ID3DXLine, GetDevice), METHOD(ID3DXLine, Begin), METHOD(ID3DXLine, Draw), METHOD(ID3DXLine, DrawTransform), METHOD(ID3DXLine, SetPattern),
    METHOD(ID3DXLine, GetPattern), METHOD(ID3DXLine, SetPatternScale), METHOD(ID3DXLine, GetPatternScale), METHOD(ID3DXLine, SetWidth), METHOD(ID3DXLine, GetWidth),
    METHOD(ID3DXLine, SetAntialias), METHOD(ID3DXLine, GetAntialias), METHOD(ID3DXLine, SetGLLines), METHOD(ID3DXLine, GetGLLines), METHOD(ID3DXLine, End),
    METHOD(ID3DXLine, OnLostDevice), METHOD(ID3DXLine, OnResetDevice),

    {"ID3DXEffectPool::QueryInterface", com_query}, {"ID3DXEffectPool::AddRef", com_addref}, {"ID3DXEffectPool::Release", com_release},
    {"ID3DXEffect::QueryInterface", com_query}, {"ID3DXEffect::AddRef", com_addref}, {"ID3DXEffect::Release", com_release},
    OWN_METHOD(ID3DXEffect, GetDesc), OWN_METHOD(ID3DXEffect, GetParameterDesc), OWN_METHOD(ID3DXEffect, GetTechniqueDesc), OWN_METHOD(ID3DXEffect, GetPassDesc),
    OWN_METHOD(ID3DXEffect, GetFunctionDesc), EFFECT(GetParameter), EFFECT(GetParameterByName), EFFECT(GetParameterBySemantic), EFFECT(GetParameterElement), EFFECT(GetTechnique),
    EFFECT(GetTechniqueByName), EFFECT(GetPass), EFFECT(GetPassByName), EFFECT(GetFunction), EFFECT(GetFunctionByName), EFFECT(GetAnnotation), EFFECT(GetAnnotationByName),
    OWN_METHOD(ID3DXEffect, SetValue), OWN_METHOD(ID3DXEffect, GetValue), EFFECT(SetBool), EFFECT(GetBool), EFFECT(SetBoolArray), EFFECT(GetBoolArray), EFFECT(SetInt), EFFECT(GetInt),
    EFFECT(SetIntArray), EFFECT(GetIntArray), EFFECT(SetFloat), EFFECT(GetFloat), EFFECT(SetFloatArray), EFFECT(GetFloatArray), EFFECT(SetVector), EFFECT(GetVector),
    EFFECT(SetVectorArray), EFFECT(GetVectorArray), EFFECT(SetMatrix), EFFECT(GetMatrix), EFFECT(SetMatrixArray), EFFECT(GetMatrixArray),
    {"ID3DXEffect::SetMatrixPointerArray", matrix_list<&ID3DXBaseEffect::SetMatrixPointerArray>},
    {"ID3DXEffect::GetMatrixPointerArray", matrix_list<&ID3DXBaseEffect::GetMatrixPointerArray>}, EFFECT(SetMatrixTranspose), EFFECT(GetMatrixTranspose), EFFECT(SetMatrixTransposeArray),
    EFFECT(GetMatrixTransposeArray), {"ID3DXEffect::SetMatrixTransposePointerArray", matrix_list<&ID3DXBaseEffect::SetMatrixTransposePointerArray>},
    {"ID3DXEffect::GetMatrixTransposePointerArray", matrix_list<&ID3DXBaseEffect::GetMatrixTransposePointerArray>}, EFFECT(SetString), EFFECT(GetString), EFFECT(SetTexture),
    EFFECT(GetTexture), EFFECT(GetPixelShader), EFFECT(GetVertexShader), EFFECT(SetArrayRange), EFFECT(GetPool), EFFECT(SetTechnique), EFFECT(GetCurrentTechnique),
    EFFECT(ValidateTechnique), EFFECT(FindNextValidTechnique), EFFECT(IsParameterUsed), EFFECT(Begin), EFFECT(BeginPass), EFFECT(CommitChanges), EFFECT(EndPass), EFFECT(End),
    EFFECT(GetDevice), EFFECT(OnLostDevice), EFFECT(OnResetDevice), OWN_METHOD(ID3DXEffect, SetStateManager), OWN_METHOD(ID3DXEffect, GetStateManager), EFFECT(BeginParameterBlock),
    EFFECT(EndParameterBlock), EFFECT(ApplyParameterBlock), EFFECT(DeleteParameterBlock), EFFECT(CloneEffect), EFFECT(SetRawValue),
    {nullptr, nullptr},
};
