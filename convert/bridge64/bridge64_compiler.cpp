// D3DCompiler for 64-bit programs. It compiles vertex, pixel and compute shaders of models 2 to 5; another kind is refused by name. Of
// shaders that are compiled already it gives the parts, and D3DReflect tells what is in them.
#include "bridge64.h"
#include "dxbc.h"
#include "hlsl_compile.h"
#include "hlsl_includes64.h"
#include "hlsl_internal.h"

#include <cstddef>
#include <cstdio>
#include <deque>
#include <memory>

// The interfaces of d3dcommon.h and d3d11shader.h. A text or an object that is not there is never null in reflection: it fails.
struct Kit3DBlob : IUnknown {
    virtual void *STDMETHODCALLTYPE GetBufferPointer() = 0;
    virtual SIZE_T STDMETHODCALLTYPE GetBufferSize() = 0;
};
struct TypeDesc { UINT kind, type, rows, columns, elements, members, offset; const char *name; };
struct VariableDesc { const char *name; UINT start, size, flags; const void *first; UINT texture, textures, sampler, samplers; };
struct BufferDesc { const char *name; UINT kind, variables, size, flags; };
struct BindDesc { const char *name; UINT kind, place, count, flags, returns, dimension, samples; };
struct BindDesc12 { const char *name; UINT kind, place, count, flags, returns, dimension, samples, space, id; }; // Direct3D 12 has two numbers more
struct ParameterDesc { const char *name; UINT index, place, system, type; BYTE mask, used; UINT stream; }; // compiler 47 has one number more
struct ShaderDesc { UINT version; const char *creator; UINT more[36]; };
static_assert(sizeof(TypeDesc) == 40 && sizeof(VariableDesc) == 48 && sizeof(BufferDesc) == 24 && sizeof(BindDesc) == 40 && sizeof(BindDesc12) == 48 && offsetof(BindDesc12, space) == 36 && sizeof(ParameterDesc) == 32 && sizeof(ShaderDesc) == 160);
struct ParameterDesc10 { const char *name; UINT index, place, system, type; BYTE mask, used; };
struct ShaderDesc10 { UINT version; const char *creator; UINT more[26]; };
static_assert(sizeof(ParameterDesc10) == 32 && sizeof(ShaderDesc10) == 120);
struct ReflectedBuffer;
// Direct3D 10's reflection has the same objects with shorter descriptions, which are the start of these: `old` says which to give.
struct ReflectedType {
    virtual HRESULT STDMETHODCALLTYPE GetDesc(TypeDesc *out);
    virtual ReflectedType *STDMETHODCALLTYPE GetMemberTypeByIndex(UINT i);
    virtual ReflectedType *STDMETHODCALLTYPE GetMemberTypeByName(const char *name);
    virtual const char *STDMETHODCALLTYPE GetMemberTypeName(UINT i);
    virtual HRESULT STDMETHODCALLTYPE IsEqual(ReflectedType *other);
    virtual ReflectedType *STDMETHODCALLTYPE GetSubType();
    virtual ReflectedType *STDMETHODCALLTYPE GetBaseClass();
    virtual UINT STDMETHODCALLTYPE GetNumInterfaces();
    virtual ReflectedType *STDMETHODCALLTYPE GetInterfaceByIndex(UINT);
    virtual HRESULT STDMETHODCALLTYPE IsOfType(ReflectedType *other);
    virtual HRESULT STDMETHODCALLTYPE ImplementsInterface(ReflectedType *);
    bool there = false, old = false;
    TypeDesc desc = {};
    std::vector<std::pair<const char *, ReflectedType *>> members;
};
struct ReflectedVariable {
    virtual HRESULT STDMETHODCALLTYPE GetDesc(VariableDesc *out);
    virtual ReflectedType *STDMETHODCALLTYPE GetType();
    virtual ReflectedBuffer *STDMETHODCALLTYPE GetBuffer();
    virtual UINT STDMETHODCALLTYPE GetInterfaceSlot(UINT);
    bool there = false, old = false;
    VariableDesc desc = {};
    ReflectedType *type = nullptr;
    ReflectedBuffer *buffer = nullptr;
};
struct ReflectedBuffer {
    virtual HRESULT STDMETHODCALLTYPE GetDesc(BufferDesc *out);
    virtual ReflectedVariable *STDMETHODCALLTYPE GetVariableByIndex(UINT i);
    virtual ReflectedVariable *STDMETHODCALLTYPE GetVariableByName(const char *name);
    bool there = false;
    BufferDesc desc = {};
    std::vector<ReflectedVariable *> variables;
};
struct KitReflection : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetDesc(ShaderDesc *out) = 0;
    virtual ReflectedBuffer *STDMETHODCALLTYPE GetConstantBufferByIndex(UINT i) = 0;
    virtual ReflectedBuffer *STDMETHODCALLTYPE GetConstantBufferByName(const char *name) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResourceBindingDesc(UINT i, BindDesc *out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetInputParameterDesc(UINT i, ParameterDesc *out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetOutputParameterDesc(UINT i, ParameterDesc *out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPatchConstantParameterDesc(UINT i, ParameterDesc *out) = 0;
    virtual ReflectedVariable *STDMETHODCALLTYPE GetVariableByName(const char *name) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResourceBindingDescByName(const char *name, BindDesc *out) = 0;
    virtual UINT STDMETHODCALLTYPE GetMovInstructionCount() = 0;
    virtual UINT STDMETHODCALLTYPE GetMovcInstructionCount() = 0;
    virtual UINT STDMETHODCALLTYPE GetConversionInstructionCount() = 0;
    virtual UINT STDMETHODCALLTYPE GetBitwiseInstructionCount() = 0;
    virtual UINT STDMETHODCALLTYPE GetGSInputPrimitive() = 0;
    virtual BOOL STDMETHODCALLTYPE IsSampleFrequencyShader() = 0;
    virtual UINT STDMETHODCALLTYPE GetNumInterfaceSlots() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMinFeatureLevel(UINT *out) = 0;
    virtual UINT STDMETHODCALLTYPE GetThreadGroupSize(UINT *x, UINT *y, UINT *z) = 0;
    virtual uint64_t STDMETHODCALLTYPE GetRequiresFlags() = 0;
};
struct KitReflection10 : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetDesc(ShaderDesc10 *out) = 0;
    virtual ReflectedBuffer *STDMETHODCALLTYPE GetConstantBufferByIndex(UINT i) = 0;
    virtual ReflectedBuffer *STDMETHODCALLTYPE GetConstantBufferByName(const char *name) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResourceBindingDesc(UINT i, BindDesc *out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetInputParameterDesc(UINT i, ParameterDesc10 *out) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetOutputParameterDesc(UINT i, ParameterDesc10 *out) = 0;
};

namespace {

template <> const Interface64 *interface64<Kit3DBlob>();
template <> const Interface64 *interface64<KitReflection>();
template <> const Interface64 *interface64<KitReflection10>();
#define UNKNOWN64(I) METHOD64(I, QueryInterface), METHOD64(I, AddRef), METHOD64(I, Release)
INTERFACE64(Kit3DBlob, nullptr, UNKNOWN64(Kit3DBlob), METHOD64(Kit3DBlob, GetBufferPointer), METHOD64(Kit3DBlob, GetBufferSize))
INTERFACE64(ReflectedType, nullptr, METHOD64(ReflectedType, GetDesc), METHOD64(ReflectedType, GetMemberTypeByIndex), METHOD64(ReflectedType, GetMemberTypeByName),
    METHOD64(ReflectedType, GetMemberTypeName), METHOD64(ReflectedType, IsEqual), METHOD64(ReflectedType, GetSubType), METHOD64(ReflectedType, GetBaseClass),
    METHOD64(ReflectedType, GetNumInterfaces), METHOD64(ReflectedType, GetInterfaceByIndex), METHOD64(ReflectedType, IsOfType), METHOD64(ReflectedType, ImplementsInterface))
INTERFACE64(ReflectedVariable, nullptr, METHOD64(ReflectedVariable, GetDesc), METHOD64(ReflectedVariable, GetType), METHOD64(ReflectedVariable, GetBuffer),
    METHOD64(ReflectedVariable, GetInterfaceSlot))
INTERFACE64(ReflectedBuffer, nullptr, METHOD64(ReflectedBuffer, GetDesc), METHOD64(ReflectedBuffer, GetVariableByIndex), METHOD64(ReflectedBuffer, GetVariableByName))
INTERFACE64(KitReflection, nullptr, UNKNOWN64(KitReflection), METHOD64(KitReflection, GetDesc), METHOD64(KitReflection, GetConstantBufferByIndex),
    METHOD64(KitReflection, GetConstantBufferByName), METHOD64(KitReflection, GetResourceBindingDesc), METHOD64(KitReflection, GetInputParameterDesc),
    METHOD64(KitReflection, GetOutputParameterDesc), METHOD64(KitReflection, GetPatchConstantParameterDesc), METHOD64(KitReflection, GetVariableByName),
    METHOD64(KitReflection, GetResourceBindingDescByName), METHOD64(KitReflection, GetMovInstructionCount), METHOD64(KitReflection, GetMovcInstructionCount),
    METHOD64(KitReflection, GetConversionInstructionCount), METHOD64(KitReflection, GetBitwiseInstructionCount), METHOD64(KitReflection, GetGSInputPrimitive),
    METHOD64(KitReflection, IsSampleFrequencyShader), METHOD64(KitReflection, GetNumInterfaceSlots), METHOD64(KitReflection, GetMinFeatureLevel),
    METHOD64(KitReflection, GetThreadGroupSize), METHOD64(KitReflection, GetRequiresFlags))
INTERFACE64(KitReflection10, nullptr, UNKNOWN64(KitReflection10), METHOD64(KitReflection10, GetDesc), METHOD64(KitReflection10, GetConstantBufferByIndex),
    METHOD64(KitReflection10, GetConstantBufferByName), METHOD64(KitReflection10, GetResourceBindingDesc), METHOD64(KitReflection10, GetInputParameterDesc),
    METHOD64(KitReflection10, GetOutputParameterDesc))

const GUID UNKNOWN = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}, BLOB = {0x8ba5fb08, 0x5195, 0x40e2, {0xac, 0x58, 0x0d, 0x98, 0x9c, 0x3a, 0x01, 0x02}},
           REFLECTION_10 = {0xd40e20b6, 0xf8f7, 0x42ad, {0xab, 0x20, 0x4b, 0xaf, 0x8f, 0x15, 0xdf, 0xaa}},
           REFLECTION_43 = {0x0a233719, 0x3960, 0x4578, {0x9d, 0x7c, 0x20, 0x3b, 0x8b, 0x1d, 0x9c, 0xc1}},
           REFLECTION_47 = {0x8d536ca1, 0x0cca, 0x4956, {0xa8, 0x37, 0x78, 0x69, 0x63, 0x75, 0x55, 0x84}},
           REFLECTION_12 = {0x5a58797d, 0xa72c, 0x478d, {0x8b, 0xa2, 0xef, 0xc6, 0xb0, 0xef, 0xe8, 0x8e}}; // the same functions
bool same(const GUID &a, const GUID &b) { return !std::memcmp(&a, &b, sizeof a); }

template <class I> struct Counted : I {
    virtual ~Counted() = default;
    virtual bool is(const GUID &iid) const = 0;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        if (!same(iid, UNKNOWN) && !is(iid)) return *out = nullptr, E_NOINTERFACE;
        return *out = static_cast<I *>(this), ++left, S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++left; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG now = --left;
        if (!now) delete this;
        return now;
    }
    ULONG left = 1;
};

struct Blob final : Counted<Kit3DBlob> {
    Blob(const void *from, size_t size) : bytes(size) { if (from && size) std::memcpy(bytes.data(), from, size); }
    bool is(const GUID &iid) const override { return same(iid, BLOB); }
    void *STDMETHODCALLTYPE GetBufferPointer() override { return bytes.data(); }
    SIZE_T STDMETHODCALLTYPE GetBufferSize() override { return bytes.size(); }
    std::vector<uint8_t> bytes;
};
HRESULT give_blob(Kit3DBlob **out, const void *from, size_t size) { return out ? *out = new Blob(from, size), S_OK : E_INVALIDARG; }
HRESULT give_blob(Kit3DBlob **out, const std::vector<uint8_t> &bytes) { return give_blob(out, bytes.data(), bytes.size()); }
HRESULT refused(Kit3DBlob **errors, const char *call, const std::string &why)
{
    std::fprintf(stderr, "%s: %s\n", call, why.c_str());
    if (errors) give_blob(errors, why.c_str(), why.size() + 1), com_seen(*errors); // the bridge looks only at what calls that went well give
    return E_FAIL;
}

// -- Reflection ------------------------------------------------------------------------------------------------------------

// All that the program gets points into this, and lives as long.
struct Reflection final : Counted<KitReflection> {
    Reflection(const std::vector<std::vector<uint8_t>> &parts, const GUID &asked) : iid_of(asked), chunks(parts)
    {
        for (std::vector<uint8_t> &chunk : chunks) {
            chunk.push_back(0); // the last text ends
            if (dxbc_is(chunk, "RDEF")) definitions(chunk.data() + 8, chunk.size() - 9);
            else if (dxbc_is(chunk, "ISGN")) signature(chunk, 0);
            else if (dxbc_is(chunk, "OSGN") || dxbc_is(chunk, "OSG5")) signature(chunk, 1);
            else if (dxbc_is(chunk, "PCSG")) signature(chunk, 2);
            else if ((dxbc_is(chunk, "SHDR") || dxbc_is(chunk, "SHEX")) && chunk.size() > 12) code = dxbc_word(chunk, 8);
            else if (dxbc_is(chunk, "STAT")) for (size_t i = 0; i < 37 && 12 + 4 * i < chunk.size(); ++i) counts[i] = dxbc_word(chunk, 8 + 4 * i);
        }
        if (code) version = code; // the definitions write it in another way: 0xfffe0500 for vs_5_0
    }
    bool is(const GUID &iid) const override { return same(iid, iid_of); }

    HRESULT STDMETHODCALLTYPE GetDesc(ShaderDesc *out) override
    {
        if (!out) return E_FAIL;
        ShaderDesc desc = {version, creator, {}};
        const UINT more[] = {flags, static_cast<UINT>(buffers.size()), static_cast<UINT>(binds.size()), static_cast<UINT>(parameters[0].size()), static_cast<UINT>(parameters[1].size()),
                             counts[0], counts[1], 0, counts[2], counts[3], counts[14], counts[15], counts[16], counts[17], counts[18], counts[4], counts[5], counts[6]};
        std::copy(std::begin(more), std::end(more), desc.more);
        desc.more[27] = static_cast<UINT>(parameters[2].size());
        return *out = desc, S_OK;
    }
    ReflectedBuffer *STDMETHODCALLTYPE GetConstantBufferByIndex(UINT i) override { return i < buffers.size() ? buffers[i] : &no_buffer; }
    ReflectedBuffer *STDMETHODCALLTYPE GetConstantBufferByName(const char *name) override
    {
        for (ReflectedBuffer *b : buffers) if (name && !std::strcmp(b->desc.name, name)) return b;
        return &no_buffer;
    }
    HRESULT STDMETHODCALLTYPE GetResourceBindingDesc(UINT i, BindDesc *out) override { return i < binds.size() && out ? give(binds[i], out) : E_INVALIDARG; }
    HRESULT STDMETHODCALLTYPE GetInputParameterDesc(UINT i, ParameterDesc *out) override { return parameter(0, i, out); }
    HRESULT STDMETHODCALLTYPE GetOutputParameterDesc(UINT i, ParameterDesc *out) override { return parameter(1, i, out); }
    HRESULT STDMETHODCALLTYPE GetPatchConstantParameterDesc(UINT i, ParameterDesc *out) override { return parameter(2, i, out); }
    ReflectedVariable *STDMETHODCALLTYPE GetVariableByName(const char *name) override
    {
        for (ReflectedBuffer *b : buffers) if (ReflectedVariable *v = b->GetVariableByName(name); v->there) return v;
        return &no_variable;
    }
    HRESULT STDMETHODCALLTYPE GetResourceBindingDescByName(const char *name, BindDesc *out) override
    {
        for (const BindDesc12 &b : binds) if (name && out && !std::strcmp(b.name, name)) return give(b, out);
        return E_INVALIDARG;
    }
    UINT STDMETHODCALLTYPE GetMovInstructionCount() override { return counts[19]; }
    UINT STDMETHODCALLTYPE GetMovcInstructionCount() override { return counts[20]; }
    UINT STDMETHODCALLTYPE GetConversionInstructionCount() override { return counts[21]; }
    UINT STDMETHODCALLTYPE GetBitwiseInstructionCount() override { return 0; }
    UINT STDMETHODCALLTYPE GetGSInputPrimitive() override { return 0; }
    BOOL STDMETHODCALLTYPE IsSampleFrequencyShader() override { return FALSE; }
    UINT STDMETHODCALLTYPE GetNumInterfaceSlots() override { return 0; }
    HRESULT STDMETHODCALLTYPE GetMinFeatureLevel(UINT *out) override { return out ? *out = (version >> 4 & 15) >= 5 ? 0xb000 : 0xa000, S_OK : E_INVALIDARG; }
    UINT STDMETHODCALLTYPE GetThreadGroupSize(UINT *x, UINT *y, UINT *z) override // dcl_thread_group, where the instructions are
    {
        UINT size[3] = {};
        for (const std::vector<uint8_t> &chunk : chunks) {
            if (!dxbc_is(chunk, "SHEX") && !dxbc_is(chunk, "SHDR")) continue;
            for (size_t at = 16; at + 16 < chunk.size();) {
                const uint32_t word = dxbc_word(chunk, at), kind = word & 0x7ff, length = kind == 53 ? dxbc_word(chunk, at + 4) : word >> 24 & 127; // 53: data
                if (kind == 155) for (size_t i = 0; i < 3; ++i) size[i] = dxbc_word(chunk, at + 4 + 4 * i);
                if (kind == 155 || !length) break;
                at += 4 * size_t{length};
            }
        }
        if (x) *x = size[0];
        if (y) *y = size[1];
        if (z) *z = size[2];
        return size[0] * size[1] * size[2];
    }
    uint64_t STDMETHODCALLTYPE GetRequiresFlags() override { return 0; }

    void make_old()
    {
        for (ReflectedType &type : types) type.old = true;
        for (ReflectedVariable &variable : variable_list) variable.old = true;
    }
    static inline ReflectedType no_type;
    static inline ReflectedVariable no_variable;
    static inline ReflectedBuffer no_buffer;

  private:
    static uint32_t word(const uint8_t *p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
    static uint32_t half(const uint8_t *p) { uint16_t v; std::memcpy(&v, p, 2); return v; }
    HRESULT give(const BindDesc12 &bind, BindDesc *out) const
    {
        return std::memcpy(static_cast<void *>(out), &bind, same(iid_of, REFLECTION_12) ? sizeof bind : offsetof(BindDesc12, space)), S_OK;
    }
    HRESULT parameter(int list, UINT i, ParameterDesc *out) const
    {
        if (!out || i >= parameters[list].size()) return E_INVALIDARG;
        *out = parameters[list][i];
        if (!same(iid_of, REFLECTION_43)) reinterpret_cast<UINT *>(out)[8] = 0; // its smallest precision: whole
        return S_OK;
    }
    void signature(const std::vector<uint8_t> &chunk, int list)
    {
        const uint8_t *part = chunk.data() + 8;
        const size_t size = chunk.size() - 9, each = dxbc_is(chunk, "OSG5") ? 28 : 24, stream = each - 24;
        for (uint64_t i = 0, count = size >= 8 ? word(part) : 0; i < count && word(part + 4) + (i + 1) * each <= size; ++i) {
            const uint8_t *e = part + word(part + 4) + i * each;
            const uint32_t at = word(e + stream);
            const char *name = at < size ? reinterpret_cast<const char *>(part + at) : "";
            parameters[list].push_back({name, word(e + stream + 4), word(e + stream + 16), dxbc_system_value(name, word(e + stream + 8)), word(e + stream + 12),
                                        e[stream + 20], e[stream + 21], stream ? word(e) : 0});
        }
    }
    ReflectedType *type_at(const uint8_t *part, size_t size, uint32_t at, uint32_t offset, bool five, int depth)
    {
        if (uint64_t{at} + (five ? 36 : 16) > size || depth > 16) return &no_type;
        const uint8_t *t = part + at;
        types.emplace_back();
        ReflectedType *type = &types.back(); // a deque: they stay where they are
        type->there = true;
        type->desc = {half(t), half(t + 2), half(t + 4), half(t + 6), half(t + 8), half(t + 10), offset, nullptr};
        if (five && word(t + 32) && word(t + 32) < size) type->desc.name = reinterpret_cast<const char *>(part + word(t + 32));
        const uint32_t members = word(t + 12);
        for (uint64_t i = 0; i < type->desc.members && members + (i + 1) * 12 <= size; ++i) {
            const uint8_t *m = part + members + i * 12;
            type->members.emplace_back(word(m) < size ? reinterpret_cast<const char *>(part + word(m)) : "", type_at(part, size, word(m + 4), word(m + 8), five, depth + 1));
        }
        return type;
    }
    void definitions(const uint8_t *part, size_t size)
    {
        if (size < 28) return;
        const auto text = [&](uint32_t at) { return at < size ? reinterpret_cast<const char *>(part + at) : ""; };
        version = word(part + 16), flags = word(part + 20), creator = text(word(part + 24));
        const bool five = size >= 60 && !std::memcmp(part + 28, "RD11", 4);
        const uint64_t buffer_size = five ? std::max(word(part + 36), 24u) : 24, bind_size = five ? std::max(word(part + 40), 32u) : 32, variable_size = five ? std::max(word(part + 44), 40u) : 24;
        for (uint64_t i = 0; i < word(part) && word(part + 4) + (i + 1) * buffer_size <= size; ++i) {
            const uint8_t *b = part + word(part + 4) + i * buffer_size;
            buffer_list.emplace_back();
            ReflectedBuffer *buffer = &buffer_list.back();
            buffer->there = true;
            for (uint64_t k = 0; k < word(b + 4) && word(b + 8) + (k + 1) * variable_size <= size; ++k) {
                const uint8_t *v = part + word(b + 8) + k * variable_size;
                variable_list.emplace_back();
                ReflectedVariable *variable = &variable_list.back();
                variable->there = true, variable->buffer = buffer;
                variable->desc = {text(word(v)), word(v + 4), word(v + 8), word(v + 12), nullptr, 0, 0, 0, 0};
                if (const uint32_t first = word(v + 20); first && uint64_t{first} + word(v + 8) <= size) variable->desc.first = part + first;
                if (five) variable->desc.texture = word(v + 24), variable->desc.textures = word(v + 28), variable->desc.sampler = word(v + 32), variable->desc.samplers = word(v + 36);
                variable->type = type_at(part, size, word(v + 16), 0, five, 0);
                buffer->variables.push_back(variable);
            }
            buffer->desc = {text(word(b)), word(b + 20), static_cast<UINT>(buffer->variables.size()), word(b + 12), word(b + 16)};
            buffers.push_back(buffer);
        }
        for (uint64_t i = 0; i < word(part + 8) && word(part + 12) + (i + 1) * bind_size <= size; ++i) {
            const uint8_t *b = part + word(part + 12) + i * bind_size;
            const bool spaces = five && bind_size >= 40; // model 5.1
            binds.push_back({text(word(b)), word(b + 4), word(b + 20), word(b + 24), word(b + 28), word(b + 8), word(b + 12), word(b + 16), spaces ? word(b + 32) : 0, spaces ? word(b + 36) : 0});
        }
    }

    const GUID iid_of;
    std::vector<std::vector<uint8_t>> chunks;
    UINT version = 0, code = 0, flags = 0, counts[37] = {};
    const char *creator = "";
    std::deque<ReflectedType> types;
    std::deque<ReflectedVariable> variable_list;
    std::deque<ReflectedBuffer> buffer_list;
    std::vector<ReflectedBuffer *> buffers;
    std::vector<BindDesc12> binds;
    std::vector<ParameterDesc> parameters[3];
};

struct Reflection10 final : Counted<KitReflection10> {
    explicit Reflection10(const std::vector<std::vector<uint8_t>> &parts) : all(parts, REFLECTION_43) { all.make_old(); }
    bool is(const GUID &iid) const override { return same(iid, REFLECTION_10); }
    HRESULT STDMETHODCALLTYPE GetDesc(ShaderDesc10 *out) override
    {
        ShaderDesc desc;
        return out && all.GetDesc(&desc) >= 0 ? std::memcpy(out, &desc, sizeof *out), S_OK : E_FAIL;
    }
    ReflectedBuffer *STDMETHODCALLTYPE GetConstantBufferByIndex(UINT i) override { return all.GetConstantBufferByIndex(i); }
    ReflectedBuffer *STDMETHODCALLTYPE GetConstantBufferByName(const char *name) override { return all.GetConstantBufferByName(name); }
    HRESULT STDMETHODCALLTYPE GetResourceBindingDesc(UINT i, BindDesc *out) override { return all.GetResourceBindingDesc(i, out); }
    HRESULT STDMETHODCALLTYPE GetInputParameterDesc(UINT i, ParameterDesc10 *out) override { return shorter(all.GetInputParameterDesc(i, &full), out); }
    HRESULT STDMETHODCALLTYPE GetOutputParameterDesc(UINT i, ParameterDesc10 *out) override { return shorter(all.GetOutputParameterDesc(i, &full), out); }

  private:
    HRESULT shorter(HRESULT result, ParameterDesc10 *out) const
    {
        if (!out) return E_INVALIDARG;
        if (result >= 0) *out = {full.name, full.index, full.place, full.system, full.type, full.mask, full.used};
        return result;
    }
    Reflection all;
    ParameterDesc full = {};
};

} // namespace

HRESULT ReflectedType::GetDesc(TypeDesc *out) { return there && out ? std::memcpy(static_cast<void *>(out), &desc, old ? 28 : sizeof desc), S_OK : E_FAIL; }
ReflectedType *ReflectedType::GetMemberTypeByIndex(UINT i) { return i < members.size() ? members[i].second : &Reflection::no_type; }
ReflectedType *ReflectedType::GetMemberTypeByName(const char *name)
{
    for (auto &[own, type] : members) if (name && !std::strcmp(own, name)) return type;
    return &Reflection::no_type;
}
const char *ReflectedType::GetMemberTypeName(UINT i) { return i < members.size() ? members[i].first : nullptr; }
HRESULT ReflectedType::IsEqual(ReflectedType *other) { return !there || !other ? E_FAIL : other == this ? S_OK : S_FALSE; }
ReflectedType *ReflectedType::GetSubType() { return nullptr; }
ReflectedType *ReflectedType::GetBaseClass() { return nullptr; }
UINT ReflectedType::GetNumInterfaces() { return 0; }
ReflectedType *ReflectedType::GetInterfaceByIndex(UINT) { return nullptr; }
HRESULT ReflectedType::IsOfType(ReflectedType *other) { return IsEqual(other); }
HRESULT ReflectedType::ImplementsInterface(ReflectedType *) { return there ? S_FALSE : E_FAIL; }
HRESULT ReflectedVariable::GetDesc(VariableDesc *out) { return there && out ? std::memcpy(static_cast<void *>(out), &desc, old ? 32 : sizeof desc), S_OK : E_FAIL; }
ReflectedType *ReflectedVariable::GetType() { return type ? type : &Reflection::no_type; }
ReflectedBuffer *ReflectedVariable::GetBuffer() { return buffer ? buffer : &Reflection::no_buffer; }
UINT ReflectedVariable::GetInterfaceSlot(UINT) { return ~0u; }
HRESULT ReflectedBuffer::GetDesc(BufferDesc *out) { return there && out ? *out = desc, S_OK : E_FAIL; }
ReflectedVariable *ReflectedBuffer::GetVariableByIndex(UINT i) { return i < variables.size() ? variables[i] : &Reflection::no_variable; }
ReflectedVariable *ReflectedBuffer::GetVariableByName(const char *name)
{
    for (ReflectedVariable *v : variables) if (name && !std::strcmp(v->desc.name, name)) return v;
    return &Reflection::no_variable;
}

static void know_nothing() // the objects that stand for what is not there
{
    com_register64(*interface64<ReflectedType>(), &Reflection::no_type);
    com_register64(*interface64<ReflectedVariable>(), &Reflection::no_variable);
    com_register64(*interface64<ReflectedBuffer>(), &Reflection::no_buffer);
}
static HRESULT own_D3D10ReflectShader(const void *shader, SIZE_T size, KitReflection10 **out)
{
    if (!out) return E_INVALIDARG;
    const auto chunks = dxbc_chunks(shader, size);
    if (chunks.empty()) return *out = nullptr, E_INVALIDARG;
    return know_nothing(), *out = new Reflection10(chunks), S_OK;
}
// The program asks for these by their identifiers, so the bridge has to find them by those.
static void know_reflections()
{
    static const Interface64 *const plain = interface64<KitReflection>(), *const older = interface64<KitReflection10>();
    static const Interface64 one = {plain->name, &REFLECTION_43, plain->methods, plain->count}, two = {plain->name, &REFLECTION_47, plain->methods, plain->count},
                             three = {older->name, &REFLECTION_10, older->methods, older->count}, four = {plain->name, &REFLECTION_12, plain->methods, plain->count}, *const all[] = {&one, &two, &three, &four};
    static const bool known = (com_interfaces64(all, 4), true);
    static_cast<void>(known);
}
static HRESULT own_D3DReflect(const void *shader, SIZE_T size, REFIID iid, void **out)
{
    know_reflections();
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    const auto chunks = dxbc_chunks(shader, size);
    if (chunks.empty()) return static_cast<HRESULT>(0x887a0001u); // DXGI_ERROR_INVALID_CALL
    if (!same(iid, REFLECTION_47) && !same(iid, REFLECTION_43) && !same(iid, REFLECTION_12)) return E_NOINTERFACE;
    know_nothing();
    KitReflection *reflection = new Reflection(chunks, iid);
    com_seen(reflection);
    return *out = reflection, S_OK;
}

// -- Blobs and the parts of a shader ---------------------------------------------------------------------------------------

static HRESULT own_D3DCreateBlob(SIZE_T size, Kit3DBlob **out) { return give_blob(out, nullptr, size); }
static HRESULT signatures(const void *shader, SIZE_T size, bool input, bool output, bool patch, Kit3DBlob **out)
{
    if (!out) return E_INVALIDARG;
    *out = nullptr;
    const auto chunks = dxbc_chunks(shader, size);
    if (chunks.empty()) return E_INVALIDARG;
    std::vector<std::vector<uint8_t>> kept;
    for (const auto &chunk : chunks) {
        if ((input && dxbc_is(chunk, "ISGN")) || (output && (dxbc_is(chunk, "OSGN") || dxbc_is(chunk, "OSG5"))) || (patch && dxbc_is(chunk, "PCSG"))) kept.push_back(chunk);
    }
    return kept.empty() ? E_FAIL : give_blob(out, dxbc_container(kept));
}
static HRESULT own_D3DGetInputSignatureBlob(const void *shader, SIZE_T size, Kit3DBlob **out) { return signatures(shader, size, true, false, false, out); }
static HRESULT own_D3DGetOutputSignatureBlob(const void *shader, SIZE_T size, Kit3DBlob **out) { return signatures(shader, size, false, true, false, out); }
static HRESULT own_D3DGetInputAndOutputSignatureBlob(const void *shader, SIZE_T size, Kit3DBlob **out) { return signatures(shader, size, true, true, false, out); }
static HRESULT own_D3DGetBlobPart(const void *shader, SIZE_T size, UINT part, UINT, Kit3DBlob **out) // D3D_BLOB_PART
{
    if (part > 4) return out ? *out = nullptr, E_FAIL : E_INVALIDARG; // what helps to find mistakes is not kept
    return signatures(shader, size, part == 0 || part == 2 || part == 4, part == 1 || part == 2 || part == 4, part == 3 || part == 4, out);
}
static HRESULT own_D3DStripShader(const void *shader, SIZE_T size, UINT what, Kit3DBlob **out) // D3DCOMPILER_STRIP_FLAGS: reflection 1, debugging 2, tests 4, private 8
{
    const auto chunks = dxbc_chunks(shader, size);
    if (!out || chunks.empty()) return E_INVALIDARG;
    std::vector<std::vector<uint8_t>> kept;
    for (const auto &chunk : chunks) {
        const bool goes = (what & 1 && (dxbc_is(chunk, "RDEF") || dxbc_is(chunk, "STAT"))) || (what & 2 && (dxbc_is(chunk, "SDBG") || dxbc_is(chunk, "SPDB"))) || (what & 8 && dxbc_is(chunk, "PRIV"));
        if (!goes) kept.push_back(chunk);
    }
    return give_blob(out, dxbc_container(kept));
}
static HRESULT own_D3DReadFileToBlob(const WCHAR *path, Kit3DBlob **out)
{
    std::string text;
    if (!path || !out) return E_INVALIDARG;
    if (!read_host_bytes(narrow64(path), text)) return *out = nullptr, static_cast<HRESULT>(0x80070002u); // the file is not there
    return give_blob(out, text.data(), text.size());
}
static HRESULT own_D3DWriteBlobToFile(Kit3DBlob *blob, const WCHAR *path, BOOL over)
{
    if (!blob || !path) return E_INVALIDARG;
    HANDLE file = CreateFileA(narrow64(path).c_str(), GENERIC_WRITE, 0, nullptr, over ? CREATE_ALWAYS : CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return static_cast<HRESULT>(0x80070000u | (GetLastError() & 0xffff));
    DWORD done = 0;
    const BOOL ok = WriteFile(file, blob->GetBufferPointer(), static_cast<DWORD>(blob->GetBufferSize()), &done, nullptr);
    CloseHandle(file);
    return ok && done == blob->GetBufferSize() ? S_OK : E_FAIL;
}
static HRESULT own_D3DDisassemble(const void *, SIZE_T, UINT, const char *, Kit3DBlob **out)
{
    std::fprintf(stderr, "D3DDisassemble: there is no disassembler here\n");
    return out ? *out = nullptr, E_NOTIMPL : E_INVALIDARG;
}

// -- Compiling ---------------------------------------------------------------------------------------------------------------

static HRESULT compile(const char *call, const std::string &source, const Macro *macros, uint64_t include, const std::string &folder, const char *entry, const char *target, UINT flags,
                       Kit3DBlob **code, Kit3DBlob **errors)
{
    if (code) *code = nullptr;
    if (errors) *errors = nullptr;
    if (!target) return E_INVALIDARG;
    std::string text, error;
    std::vector<uint8_t> shader;
    if (!entry) return E_INVALIDARG;
    if (!expanded(text, source, macros, include, folder, error) || !hlsl_compile_any(text, entry, target, flags, shader, error))
        return refused(errors, call, "error: " + (error.empty() ? "the shader does not compile" : error) + "\n");
    return code ? give_blob(code, shader.data(), shader.size()) : S_OK;
}
// The name is read only when something may be included: Rust gives an address that holds nothing for an empty one.
static HRESULT own_D3DCompile2(const char *source, SIZE_T size, const char *name, const Macro *macros, uint64_t include, const char *entry, const char *target, UINT flags, UINT, UINT,
                               const void *, SIZE_T, Kit3DBlob **code, Kit3DBlob **errors)
    { return source ? compile("D3DCompile", std::string(source, size), macros, include, name && include ? dir_of(name) : "", entry, target, flags, code, errors) : E_INVALIDARG; }
static HRESULT own_D3DCompile(const char *source, SIZE_T size, const char *name, const Macro *macros, uint64_t include, const char *entry, const char *target, UINT one, UINT two,
                              Kit3DBlob **code, Kit3DBlob **errors)
    { return own_D3DCompile2(source, size, name, macros, include, entry, target, one, two, 0, nullptr, 0, code, errors); }
static HRESULT own_D3DCompileFromFile(const WCHAR *path, const Macro *macros, uint64_t include, const char *entry, const char *target, UINT flags, UINT, Kit3DBlob **code, Kit3DBlob **errors)
{
    std::string text;
    if (!path) return E_INVALIDARG;
    const std::string file = narrow64(path);
    if (!read_host_bytes(file, text)) return static_cast<HRESULT>(0x80070002u);
    return compile("D3DCompileFromFile", text, macros, include, dir_of(file), entry, target, flags, code, errors);
}
static HRESULT own_D3D10CompileShader(const char *source, SIZE_T size, const char *name, const Macro *macros, uint64_t include, const char *entry, const char *target, UINT flags,
                                       Kit3DBlob **code, Kit3DBlob **errors)
    { return source ? compile("D3D10CompileShader", std::string(source, size), macros, include, name && include ? dir_of(name) : "", entry, target, flags, code, errors) : E_INVALIDARG; }
static HRESULT own_D3D10DisassembleShader(const void *shader, SIZE_T size, BOOL, const char *comments, Kit3DBlob **out) { return own_D3DDisassemble(shader, size, 0, comments, out); }
static HRESULT own_D3DPreprocess(const char *source, SIZE_T size, const char *name, const Macro *macros, uint64_t include, Kit3DBlob **out, Kit3DBlob **errors)
{
    if (!source || !out) return E_INVALIDARG;
    *out = nullptr;
    if (errors) *errors = nullptr;
    std::string text, error, all;
    if (!expanded(text, std::string(source, size), macros, include, name && include ? dir_of(name) : "", error)) return refused(errors, "D3DPreprocess", "error: " + error + "\n");
    try {
        for (const std::string &token : hlsl::preprocess(text)) all += token + " ";
    } catch (const std::exception &e) { return refused(errors, "D3DPreprocess", std::string("error: ") + e.what() + "\n"); }
    return give_blob(out, all.c_str(), all.size() + 1);
}

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
BRIDGE_TABLE64(guest_compiler64) {
    OWN64(D3DCompile), OWN64(D3DCompile2), OWN64(D3DCompileFromFile), OWN64(D3DPreprocess), OWN64(D3DReflect), OWN64(D3DCreateBlob), OWN64(D3DGetBlobPart),
    OWN64(D3DGetInputSignatureBlob), OWN64(D3DGetOutputSignatureBlob), OWN64(D3DGetInputAndOutputSignatureBlob), OWN64(D3DStripShader), OWN64(D3DReadFileToBlob),
    OWN64(D3DWriteBlobToFile), OWN64(D3DDisassemble),
    // d3d10.dll
    OWN64(D3D10CompileShader), OWN64(D3D10DisassembleShader), OWN64(D3D10ReflectShader), SAME64("D3D10CreateBlob", own_D3DCreateBlob),
    SAME64("D3D10GetInputSignatureBlob", own_D3DGetInputSignatureBlob), SAME64("D3D10GetOutputSignatureBlob", own_D3DGetOutputSignatureBlob),
    SAME64("D3D10GetInputAndOutputSignatureBlob", own_D3DGetInputAndOutputSignatureBlob), {nullptr, nullptr, nullptr},
};
