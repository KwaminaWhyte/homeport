// D3DReflect and D3D10ReflectShader for converted games: reads DXBC shader reflection chunks and serves them to the game.
#include "bridge_d3d11.h"
#include "dxbc.h"

#include <memory>
#include <string>
#include <vector>

namespace {

uint32_t read32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
uint16_t read16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }

std::string cstring_at(const std::vector<uint8_t> &data, size_t offset)
{
    std::string out;
    for (size_t i = offset; i < data.size() && data[i]; i++) out += (char)data[i];
    return out;
}

uint32_t guest_string(const std::string &text)
{
    uint32_t address = guest_alloc((uint32_t)text.size() + 1);
    if (address) memcpy(&M8(address), text.c_str(), text.size() + 1);
    return address;
}

struct TypeInfo {
    uint16_t cls = 0, type = 0, rows = 0, columns = 0, elements = 0, members = 0;
    uint32_t offset = 0, name_guest = 0; // where it is in the struct that it is a member of
    struct Member;
    std::vector<Member> list;
};
struct TypeInfo::Member { std::string name; uint32_t name_guest; TypeInfo type; };

struct VarInfo {
    std::string name;
    uint32_t name_guest = 0;
    uint32_t start = 0, size = 0, flags = 0;
    uint32_t default_guest = 0, start_texture = 0, texture_size = 0, start_sampler = 0, sampler_size = 0;
    TypeInfo type;
};

struct CBInfo {
    std::string name;
    uint32_t name_guest = 0;
    uint32_t type = 0, size = 0, flags = 0;
    std::vector<VarInfo> vars;
};

struct BindInfo {
    std::string name;
    uint32_t name_guest = 0;
    uint32_t type = 0, bind_point = 0, bind_count = 0, flags = 0, return_type = 0, dimension = 0, samples = 0, space = 0, id = 0;
};

struct SigInfo {
    std::string name;
    uint32_t name_guest = 0;
    uint32_t semantic_index = 0, system_value = 0, component_type = 0, reg = 0;
    uint8_t mask = 0, readwrite = 0;
};

struct ShaderData {
    bool ten = false; // asked for by Direct3D 10, whose descriptions are the start of Direct3D 11's
    bool twelve = false; // Direct3D 12 tells the space and the id of registers too
    std::vector<uint8_t> bytes;
    uint32_t version = 0, flags = 0;
    uint32_t creator_guest = 0;
    std::vector<CBInfo> cbs;
    std::vector<BindInfo> bindings;
    std::vector<SigInfo> inputs, outputs, patch;
    uint32_t instruction_count = 0, temp_registers = 0, float_count = 0, int_count = 0, uint_count = 0;
    uint32_t texture_normal = 0, texture_load = 0, texture_comp = 0, texture_bias = 0, texture_grad = 0;
    uint32_t mov_count = 0, movc_count = 0, conversion_count = 0;
};

uint32_t find_chunk(const std::vector<uint8_t> &dxbc, const char tag[4], uint32_t *size)
{
    if (dxbc.size() < 32 || memcmp(dxbc.data(), "DXBC", 4)) return 0;
    uint32_t count = read32(dxbc.data() + 28);
    if (count > 64 || 32 + count * 4 > dxbc.size()) return 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t at = read32(dxbc.data() + 32 + i * 4);
        if (at + 8 > dxbc.size()) continue;
        if (!memcmp(dxbc.data() + at, tag, 4)) {
            uint32_t length = read32(dxbc.data() + at + 4);
            if (at + 8 + length > dxbc.size()) return 0;
            *size = length;
            return at + 8;
        }
    }
    return 0;
}

// A type of a variable, or of a member of one, with its own members. Model 5 has longer ones, with a name.
TypeInfo type_at(const std::vector<uint8_t> &chunk, uint32_t size, uint32_t at, uint32_t offset, bool five, int depth)
{
    TypeInfo type;
    if (uint64_t{at} + (five ? 36 : 16) > size || depth > 16) return type;
    const uint8_t *t = chunk.data() + at;
    type.cls = read16(t), type.type = read16(t + 2), type.rows = read16(t + 4), type.columns = read16(t + 6), type.elements = read16(t + 8), type.members = read16(t + 10);
    type.offset = offset;
    if (five && read32(t + 32) && read32(t + 32) < size) type.name_guest = guest_string(cstring_at(chunk, read32(t + 32)));
    const uint32_t list = read32(t + 12);
    for (uint32_t i = 0; i < type.members && uint64_t{list} + (uint64_t{i} + 1) * 12 <= size; ++i) {
        const uint8_t *m = chunk.data() + list + i * 12;
        const std::string name = read32(m) < size ? cstring_at(chunk, read32(m)) : "";
        type.list.push_back({name, guest_string(name), type_at(chunk, size, read32(m + 4), read32(m + 8), five, depth + 1)});
    }
    return type;
}

void parse_rdef(const std::vector<uint8_t> &dxbc, ShaderData &sh)
{
    uint32_t size = 0, at = find_chunk(dxbc, "RDEF", &size);
    if (!at) return;
    const uint8_t *r = dxbc.data() + at;
    std::vector<uint8_t> chunk(r, r + size);
    if (size < 28) return;
    uint32_t cb_count = read32(r), cb_offset = read32(r + 4);
    uint32_t bind_count = read32(r + 8), bind_offset = read32(r + 12);
    sh.version = read32(r + 16);
    sh.flags = read32(r + 20);
    uint32_t creator_offset = read32(r + 24);
    if (creator_offset < size) sh.creator_guest = guest_string(cstring_at(chunk, creator_offset));
    bool sm5 = size >= 60 && !memcmp(r + 28, "RD11", 4);
    uint32_t cb_size = sm5 ? read32(r + 36) : 24;
    uint32_t bind_size = sm5 ? read32(r + 40) : 32;
    uint32_t var_size = sm5 ? read32(r + 44) : 24;
    if (cb_size < 24) cb_size = 24;
    if (bind_size < 32) bind_size = 32;
    if (var_size < 24) var_size = 24;
    for (uint32_t i = 0; i < cb_count && cb_offset + (i + 1) * cb_size <= size; i++) {
        const uint8_t *c = r + cb_offset + i * cb_size;
        CBInfo cb;
        uint32_t name_off = read32(c);
        cb.name = name_off < size ? cstring_at(chunk, name_off) : "";
        cb.name_guest = guest_string(cb.name);
        uint32_t var_count = read32(c + 4), var_off = read32(c + 8);
        cb.size = read32(c + 12);
        cb.flags = read32(c + 16);
        cb.type = read32(c + 20);
        for (uint32_t j = 0; j < var_count && var_off + (j + 1) * var_size <= size; j++) {
            const uint8_t *v = r + var_off + j * var_size;
            VarInfo var;
            uint32_t vname = read32(v);
            var.name = vname < size ? cstring_at(chunk, vname) : "";
            var.name_guest = guest_string(var.name);
            var.start = read32(v + 4);
            var.size = read32(v + 8);
            var.flags = read32(v + 12);
            uint32_t type_off = read32(v + 16), def_off = read32(v + 20);
            var.type = type_at(chunk, size, type_off, 0, sm5, 0);
            if (def_off && def_off + var.size <= size) {
                uint32_t g = guest_alloc(var.size);
                if (g) memcpy(&M8(g), r + def_off, var.size);
                var.default_guest = g;
            }
            if (sm5 && var_size >= 40) {
                var.start_texture = read32(v + 24); var.texture_size = read32(v + 28);
                var.start_sampler = read32(v + 32); var.sampler_size = read32(v + 36);
            }
            cb.vars.push_back(var);
        }
        sh.cbs.push_back(std::move(cb));
    }
    for (uint32_t i = 0; i < bind_count && bind_offset + (i + 1) * bind_size <= size; i++) {
        const uint8_t *b = r + bind_offset + i * bind_size;
        BindInfo info;
        uint32_t name_off = read32(b);
        info.name = name_off < size ? cstring_at(chunk, name_off) : "";
        info.name_guest = guest_string(info.name);
        info.type = read32(b + 4);
        info.return_type = read32(b + 8);
        info.dimension = read32(b + 12);
        info.samples = read32(b + 16);
        info.bind_point = read32(b + 20);
        info.bind_count = read32(b + 24);
        info.flags = read32(b + 28);
        if (sm5 && bind_size >= 40) info.space = read32(b + 32), info.id = read32(b + 36); // model 5.1
        sh.bindings.push_back(info);
    }
}

void parse_signature(const std::vector<uint8_t> &dxbc, const char tag[4], std::vector<SigInfo> &out)
{
    uint32_t size = 0, at = find_chunk(dxbc, tag, &size);
    if (!at || size < 8) return;
    const uint8_t *sig = dxbc.data() + at;
    std::vector<uint8_t> chunk(sig, sig + size);
    uint32_t count = read32(sig), offset = read32(sig + 4);
    if (offset < 8) offset = 8;
    for (uint32_t i = 0; i < count && offset + (i + 1) * 24 <= size; i++) {
        const uint8_t *e = sig + offset + i * 24;
        SigInfo info;
        uint32_t name_off = read32(e);
        info.name = name_off < size ? cstring_at(chunk, name_off) : "";
        info.name_guest = guest_string(info.name);
        info.semantic_index = read32(e + 4);
        info.system_value = dxbc_system_value(info.name.c_str(), read32(e + 8));
        info.component_type = read32(e + 12);
        info.reg = read32(e + 16);
        info.mask = e[20];
        info.readwrite = e[21];
        out.push_back(info);
    }
}

void parse_stat(const std::vector<uint8_t> &dxbc, ShaderData &sh)
{
    uint32_t size = 0, at = find_chunk(dxbc, "STAT", &size);
    if (!at || size < 29 * 4) return;
    const uint8_t *s = dxbc.data() + at;
    sh.instruction_count = read32(s + 0);
    sh.temp_registers = read32(s + 4);
    sh.float_count = read32(s + 16);
    sh.int_count = read32(s + 20);
    sh.uint_count = read32(s + 24);
    sh.texture_normal = read32(s + 56);
    sh.texture_load = read32(s + 60);
    sh.texture_comp = read32(s + 64);
    sh.texture_bias = read32(s + 68);
    sh.texture_grad = read32(s + 72);
    sh.mov_count = read32(s + 76);
    sh.movc_count = read32(s + 80);
    sh.conversion_count = read32(s + 84);
}

std::shared_ptr<ShaderData> parse_shader(const void *bytecode, uint32_t length)
{
    auto sh = std::make_shared<ShaderData>();
    if (!bytecode || length < 32) return sh;
    const uint8_t *data = static_cast<const uint8_t *>(bytecode);
    sh->bytes.assign(data, data + length);
    if (memcmp(sh->bytes.data(), "DXBC", 4)) return sh;
    parse_rdef(sh->bytes, *sh);
    for (const char *name : {"SHDR", "SHEX"}) { // the definitions write the version in another way: 0xfffe0500 for vs_5_0
        uint32_t size = 0;
        const uint32_t at = find_chunk(sh->bytes, name, &size);
        if (at && size >= 4) sh->version = read32(sh->bytes.data() + at);
    }
    parse_signature(sh->bytes, "ISGN", sh->inputs);
    parse_signature(sh->bytes, "OSGN", sh->outputs);
    parse_signature(sh->bytes, "PCSG", sh->patch);
    parse_stat(sh->bytes, *sh);
    return sh;
}

struct Reflector : public IUnknown {
    std::shared_ptr<ShaderData> shader;
    ULONG refs = 1;
    explicit Reflector(std::shared_ptr<ShaderData> s) : shader(std::move(s)) {}
    const char *own() const { return shader->ten ? "ID3D10ShaderReflection1" : "ID3D11ShaderReflection"; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override
    {
        const char *type = com_iid_is_iunknown(riid) ? own() : com_iid_type(riid);
        if (!type || strcmp(type, own())) {
            if (out) *out = nullptr;
            return E_NOINTERFACE;
        }
        if (out) *out = static_cast<IUnknown *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = --refs;
        if (!left) delete this;
        return left;
    }
};

struct ConstBufferObj {
    std::shared_ptr<ShaderData> shader;
    uint32_t index;
};

struct VariableObj {
    std::shared_ptr<ShaderData> shader;
    uint32_t cb_index, var_index;
};

struct TypeObj {
    std::shared_ptr<ShaderData> shader;
    TypeInfo type;
};

uint32_t wrap_child(void *object, const char *type);
uint32_t wrap_child(void *object, const char *type) { return com_number(reinterpret_cast<IUnknown *>(object), type); }

uint32_t make_cb(const std::shared_ptr<ShaderData> &shader, uint32_t index)
{
    if (index >= shader->cbs.size()) return 0;
    return wrap_child(new ConstBufferObj{shader, index}, shader->ten ? "ID3D10ShaderReflectionConstantBuffer" : "ID3D11ShaderReflectionConstantBuffer");
}

uint32_t make_var(const std::shared_ptr<ShaderData> &shader, uint32_t cb, uint32_t var)
{
    if (cb >= shader->cbs.size() || var >= shader->cbs[cb].vars.size()) return 0;
    return wrap_child(new VariableObj{shader, cb, var}, shader->ten ? "ID3D10ShaderReflectionVariable" : "ID3D11ShaderReflectionVariable");
}

void write_sig_desc(uint32_t out, const SigInfo &s, bool ten)
{
    if (!out) return;
    uint8_t *g = reinterpret_cast<uint8_t *>(pointer<uint8_t>(out));
    memset(g, 0, ten ? 24 : 32);
    auto put = [&](size_t o, uint32_t v) { memcpy(g + o, &v, 4); };
    put(0, s.name_guest); put(4, s.semantic_index); put(8, s.reg); put(12, s.system_value); put(16, s.component_type);
    g[20] = s.mask; g[21] = s.readwrite;
}

void bridge_Reflect_GetDesc(Cpu *c)
{
    auto *self = static_cast<Reflector *>(com_object(argument(c, 0)));
    uint32_t out = argument(c, 1);
    if (out) {
        const ShaderData &s = *self->shader;
        uint8_t *g = reinterpret_cast<uint8_t *>(pointer<uint8_t>(out));
        memset(g, 0, s.ten ? 112 : 152);
        auto put = [&](size_t o, uint32_t v) { memcpy(g + o, &v, 4); };
        put(0, s.version); put(4, s.creator_guest); put(8, s.flags);
        put(12, (uint32_t)s.cbs.size()); put(16, (uint32_t)s.bindings.size());
        put(20, (uint32_t)s.inputs.size()); put(24, (uint32_t)s.outputs.size());
        put(28, s.instruction_count); put(32, s.temp_registers);
        put(48, s.texture_normal); put(52, s.texture_load); put(56, s.texture_comp); put(60, s.texture_bias);
        put(64, s.texture_grad); put(68, s.float_count); put(72, s.int_count); put(76, s.uint_count);
        if (!s.ten) put(116, (uint32_t)s.patch.size());
    }
    finish_method(c, 0, 1);
}

void bridge_Reflect_GetConstantBufferByIndex(Cpu *c)
{
    auto *self = static_cast<Reflector *>(com_object(argument(c, 0)));
    finish_method(c, make_cb(self->shader, argument(c, 1)), 1);
}

void bridge_Reflect_GetConstantBufferByName(Cpu *c)
{
    auto *self = static_cast<Reflector *>(com_object(argument(c, 0)));
    const char *name = pointer<const char>(argument(c, 1));
    uint32_t found = 0;
    if (name) {
        for (uint32_t i = 0; i < self->shader->cbs.size(); i++)
            if (self->shader->cbs[i].name == name) { found = make_cb(self->shader, i); break; }
    }
    finish_method(c, found, 1);
}

bool find_binding(const ShaderData &s, const char *name, uint32_t *index)
{
    if (!name) return false;
    for (uint32_t i = 0; i < s.bindings.size(); i++)
        if (s.bindings[i].name == name) { *index = i; return true; }
    return false;
}

void bridge_Reflect_BindingDesc(Cpu *c, bool by_name)
{
    auto *self = static_cast<Reflector *>(com_object(argument(c, 0)));
    const ShaderData &s = *self->shader;
    uint32_t index = 0;
    if (by_name) {
        if (!find_binding(s, pointer<const char>(argument(c, 1)), &index)) {
            finish_method(c, E_FAIL, 2);
            return;
        }
    } else index = argument(c, 1);
    uint32_t out = argument(c, 2);
    if (index >= s.bindings.size()) {
        finish_method(c, E_INVALIDARG, 2);
        return;
    }
    const BindInfo &b = s.bindings[index];
    if (out) {
        uint8_t *g = reinterpret_cast<uint8_t *>(pointer<uint8_t>(out));
        auto put = [&](size_t o, uint32_t v) { memcpy(g + o, &v, 4); };
        put(0, b.name_guest); put(4, b.type); put(8, b.bind_point); put(12, b.bind_count);
        put(16, b.flags); put(20, b.return_type); put(24, b.dimension); put(28, b.samples);
        if (s.twelve) put(32, b.space), put(36, b.id);
    }
    finish_method(c, 0, 2);
}
void bridge_Reflect_GetResourceBindingDesc(Cpu *c) { bridge_Reflect_BindingDesc(c, false); }
void bridge_Reflect_GetResourceBindingDescByName(Cpu *c) { bridge_Reflect_BindingDesc(c, true); }

void bridge_Reflect_ParameterDesc(Cpu *c, int which)
{
    auto *self = static_cast<Reflector *>(com_object(argument(c, 0)));
    const std::vector<SigInfo> *list = &self->shader->inputs;
    if (which == 1) list = &self->shader->outputs;
    else if (which == 2) list = &self->shader->patch;
    uint32_t index = argument(c, 1), out = argument(c, 2);
    if (index >= list->size()) { finish_method(c, E_INVALIDARG, 2); return; }
    write_sig_desc(out, (*list)[index], self->shader->ten);
    finish_method(c, 0, 2);
}
void bridge_Reflect_GetInputParameterDesc(Cpu *c) { bridge_Reflect_ParameterDesc(c, 0); }
void bridge_Reflect_GetOutputParameterDesc(Cpu *c) { bridge_Reflect_ParameterDesc(c, 1); }
void bridge_Reflect_GetPatchConstantParameterDesc(Cpu *c) { bridge_Reflect_ParameterDesc(c, 2); }

void bridge_Reflect_GetVariableByName(Cpu *c)
{
    auto *self = static_cast<Reflector *>(com_object(argument(c, 0)));
    const char *name = pointer<const char>(argument(c, 1));
    uint32_t found = 0;
    for (uint32_t i = 0; i < self->shader->cbs.size() && !found; i++)
        for (uint32_t j = 0; j < self->shader->cbs[i].vars.size(); j++)
            if (name && self->shader->cbs[i].vars[j].name == name) { found = make_var(self->shader, i, j); break; }
    finish_method(c, found, 1);
}

uint32_t reflect_count(Cpu *c, int which)
{
    auto *self = static_cast<Reflector *>(com_object(argument(c, 0)));
    const ShaderData &s = *self->shader;
    uint32_t v = 0;
    if (which == 0) v = s.mov_count;
    else if (which == 1) v = s.movc_count;
    else if (which == 2) v = s.conversion_count;
    return v;
}
void bridge_Reflect_MovCount(Cpu *c) { finish_method(c, reflect_count(c, 0), 0); }
void bridge_Reflect_MovcCount(Cpu *c) { finish_method(c, reflect_count(c, 1), 0); }
void bridge_Reflect_ConversionCount(Cpu *c) { finish_method(c, reflect_count(c, 2), 0); }
void bridge_Reflect_Zero(Cpu *c) { finish_method(c, 0, 0); }
void bridge_Reflect_BitwiseCount(Cpu *c) { finish_method(c, 0, 0); }
void bridge_Reflect_GetMinFeatureLevel(Cpu *c)
{
    uint32_t out = argument(c, 1);
    if (out) M32(out) = 0xb000; // D3D_FEATURE_LEVEL_11_0
    finish_method(c, 0, 1);
}
void bridge_Reflect_GetThreadGroupSize(Cpu *c)
{
    finish_method(c, 1, 3);
}

void bridge_CB_GetDesc(Cpu *c)
{
    auto *self = reinterpret_cast<ConstBufferObj *>(com_object(argument(c, 0)));
    uint32_t out = argument(c, 1);
    const CBInfo &cb = self->shader->cbs[self->index];
    if (out) {
        uint8_t *g = reinterpret_cast<uint8_t *>(pointer<uint8_t>(out));
        auto put = [&](size_t o, uint32_t v) { memcpy(g + o, &v, 4); };
        put(0, cb.name_guest); put(4, cb.type); put(8, (uint32_t)cb.vars.size()); put(12, cb.size); put(16, cb.flags);
    }
    finish_method(c, 0, 1);
}

void bridge_CB_GetVariableByIndex(Cpu *c)
{
    auto *self = reinterpret_cast<ConstBufferObj *>(com_object(argument(c, 0)));
    finish_method(c, make_var(self->shader, self->index, argument(c, 1)), 1);
}

void bridge_CB_GetVariableByName(Cpu *c)
{
    auto *self = reinterpret_cast<ConstBufferObj *>(com_object(argument(c, 0)));
    const char *name = pointer<const char>(argument(c, 1));
    uint32_t found = 0;
    const CBInfo &cb = self->shader->cbs[self->index];
    for (uint32_t i = 0; i < cb.vars.size(); i++)
        if (name && cb.vars[i].name == name) { found = make_var(self->shader, self->index, i); break; }
    finish_method(c, found, 1);
}

void bridge_Var_GetDesc(Cpu *c)
{
    auto *self = reinterpret_cast<VariableObj *>(com_object(argument(c, 0)));
    uint32_t out = argument(c, 1);
    const VarInfo &v = self->shader->cbs[self->cb_index].vars[self->var_index];
    if (out) {
        uint8_t *g = reinterpret_cast<uint8_t *>(pointer<uint8_t>(out));
        auto put = [&](size_t o, uint32_t val) { memcpy(g + o, &val, 4); };
        put(0, v.name_guest); put(4, v.start); put(8, v.size); put(12, v.flags); put(16, v.default_guest);
        if (!self->shader->ten) put(20, v.start_texture), put(24, v.texture_size), put(28, v.start_sampler), put(32, v.sampler_size);
    }
    finish_method(c, 0, 1);
}

void bridge_Var_GetType(Cpu *c)
{
    auto *self = reinterpret_cast<VariableObj *>(com_object(argument(c, 0)));
    const VarInfo &v = self->shader->cbs[self->cb_index].vars[self->var_index];
    uint32_t wrapped = wrap_child(new TypeObj{self->shader, v.type}, self->shader->ten ? "ID3D10ShaderReflectionType" : "ID3D11ShaderReflectionType");
    finish_method(c, wrapped, 0);
}

void bridge_Var_GetBuffer(Cpu *c)
{
    auto *self = reinterpret_cast<VariableObj *>(com_object(argument(c, 0)));
    finish_method(c, make_cb(self->shader, self->cb_index), 0);
}

void bridge_Var_GetInterfaceSlot(Cpu *c) { finish_method(c, 0xffffffffu, 1); }

void bridge_Type_GetDesc(Cpu *c)
{
    auto *self = reinterpret_cast<TypeObj *>(com_object(argument(c, 0)));
    uint32_t out = argument(c, 1);
    if (out) {
        uint8_t *g = reinterpret_cast<uint8_t *>(pointer<uint8_t>(out));
        uint32_t vals[8] = {self->type.cls, self->type.type, self->type.rows, self->type.columns,
                            self->type.elements, self->type.members, self->type.offset, self->type.name_guest};
        memcpy(g, vals, self->shader->ten ? 28 : 32);
    }
    finish_method(c, 0, 1);
}
void finish_member(Cpu *c, const TypeInfo::Member *found)
{
    auto *self = reinterpret_cast<TypeObj *>(com_object(argument(c, 0)));
    finish_method(c, found ? wrap_child(new TypeObj{self->shader, found->type}, self->shader->ten ? "ID3D10ShaderReflectionType" : "ID3D11ShaderReflectionType") : 0, 1);
}
const TypeInfo::Member *member_at(Cpu *c)
{
    const std::vector<TypeInfo::Member> &all = reinterpret_cast<TypeObj *>(com_object(argument(c, 0)))->type.list;
    return argument(c, 1) < all.size() ? &all[argument(c, 1)] : nullptr;
}
void bridge_Type_GetMemberTypeByIndex(Cpu *c) { finish_member(c, member_at(c)); }
void bridge_Type_GetMemberTypeByName(Cpu *c)
{
    const char *name = pointer<const char>(argument(c, 1));
    const TypeInfo::Member *found = nullptr;
    for (const TypeInfo::Member &m : reinterpret_cast<TypeObj *>(com_object(argument(c, 0)))->type.list) if (name && !found && m.name == name) found = &m;
    finish_member(c, found);
}
void bridge_Type_GetMemberTypeName(Cpu *c) { finish_method(c, member_at(c) ? member_at(c)->name_guest : 0, 1); }
bool same_type(const TypeInfo &a, const TypeInfo &b)
{
    bool same = a.cls == b.cls && a.type == b.type && a.rows == b.rows && a.columns == b.columns && a.elements == b.elements && a.list.size() == b.list.size();
    for (size_t i = 0; same && i < a.list.size(); ++i) same = a.list[i].name == b.list[i].name && same_type(a.list[i].type, b.list[i].type);
    return same;
}
void bridge_Type_IsEqual(Cpu *c)
{
    const auto *self = reinterpret_cast<TypeObj *>(com_object(argument(c, 0))), *other = argument(c, 1) ? reinterpret_cast<TypeObj *>(com_object(argument(c, 1))) : nullptr;
    finish_method(c, static_cast<uint32_t>(!other ? E_FAIL : same_type(self->type, other->type) ? S_OK : S_FALSE), 1);
}
void bridge_Type_ImplementsInterface(Cpu *c) { finish_method(c, S_FALSE, 1); } // nor are there interfaces
void bridge_Type_GetInterfaceByIndex(Cpu *c) { finish_method(c, 0, 1); }
void bridge_Type_Zero(Cpu *c) { finish_method(c, 0, 0); }

void bridge_D3DReflect(Cpu *c)
{
    const void *bytecode = pointer<const void>(argument(c, 0));
    uint32_t length = argument(c, 1);
    const GUID *iid = pointer<const GUID>(argument(c, 2));
    uint32_t out = argument(c, 3);
    if (!bytecode || !iid || !com_iid_type(*iid)) {
        if (out) M32(out) = 0;
        finish(c, (uint32_t)E_INVALIDARG, 4);
        return;
    }
    auto data = parse_shader(bytecode, length);
    data->ten = !strncmp(com_iid_type(*iid), "ID3D10", 6);
    data->twelve = iid->Data1 == 0x5a58797d;
    auto *reflector = new Reflector(data);
    uint32_t wrapped = com_number(reflector, reflector->own());
    if (out) M32(out) = wrapped;
    finish(c, (uint32_t)S_OK, 4);
}

void bridge_D3D10ReflectShader(Cpu *c)
{
    uint32_t from = argument(c, 0), length = argument(c, 1), out = argument(c, 2);
    if (out) M32(out) = 0;
    if (!from || !out || length < 32 || memcmp(pointer<const char>(from), "DXBC", 4)) {
        finish(c, (uint32_t)E_INVALIDARG, 3);
        return;
    }
    auto data = parse_shader(pointer<const void>(from), length);
    data->ten = true;
    auto *reflector = new Reflector(data);
    M32(out) = com_number(reflector, reflector->own());
    finish(c, (uint32_t)S_OK, 3);
}

// Direct3D 10.1 puts these numbers where the program says, and Direct3D 11 answers with them.
void ten_number(Cpu *c, uint32_t value)
{
    if (argument(c, 1)) M32(argument(c, 1)) = value;
    finish_method(c, (uint32_t)(argument(c, 1) ? S_OK : E_INVALIDARG), 1);
}
void bridge_Reflect10_MovCount(Cpu *c) { ten_number(c, reflect_count(c, 0)); }
void bridge_Reflect10_MovcCount(Cpu *c) { ten_number(c, reflect_count(c, 1)); }
void bridge_Reflect10_ConversionCount(Cpu *c) { ten_number(c, reflect_count(c, 2)); }
void bridge_Reflect10_Zero(Cpu *c) { ten_number(c, 0); }

} // anonymous namespace

BRIDGE_TABLE(guest_bridge_d3d11_reflect) {
    {"D3DReflect", bridge_D3DReflect},
    {"D3D10ReflectShader", bridge_D3D10ReflectShader},
    {"ID3D10ShaderReflection1::QueryInterface", com_query}, {"ID3D10ShaderReflection1::AddRef", com_addref},
    {"ID3D10ShaderReflection1::Release", com_release}, {"ID3D10ShaderReflection1::GetDesc", bridge_Reflect_GetDesc},
    {"ID3D10ShaderReflection1::GetConstantBufferByIndex", bridge_Reflect_GetConstantBufferByIndex},
    {"ID3D10ShaderReflection1::GetConstantBufferByName", bridge_Reflect_GetConstantBufferByName},
    {"ID3D10ShaderReflection1::GetResourceBindingDesc", bridge_Reflect_GetResourceBindingDesc},
    {"ID3D10ShaderReflection1::GetInputParameterDesc", bridge_Reflect_GetInputParameterDesc},
    {"ID3D10ShaderReflection1::GetOutputParameterDesc", bridge_Reflect_GetOutputParameterDesc},
    {"ID3D10ShaderReflection1::GetVariableByName", bridge_Reflect_GetVariableByName},
    {"ID3D10ShaderReflection1::GetResourceBindingDescByName", bridge_Reflect_GetResourceBindingDescByName},
    {"ID3D10ShaderReflection1::GetMovInstructionCount", bridge_Reflect10_MovCount},
    {"ID3D10ShaderReflection1::GetMovcInstructionCount", bridge_Reflect10_MovcCount},
    {"ID3D10ShaderReflection1::GetConversionInstructionCount", bridge_Reflect10_ConversionCount},
    {"ID3D10ShaderReflection1::GetBitwiseInstructionCount", bridge_Reflect10_Zero},
    {"ID3D10ShaderReflection1::GetGSInputPrimitive", bridge_Reflect10_Zero},
    {"ID3D10ShaderReflection1::IsLevel9Shader", bridge_Reflect10_Zero},
    {"ID3D10ShaderReflection1::IsSampleFrequencyShader", bridge_Reflect10_Zero},
    {"ID3D10ShaderReflectionConstantBuffer::GetDesc", bridge_CB_GetDesc},
    {"ID3D10ShaderReflectionConstantBuffer::GetVariableByIndex", bridge_CB_GetVariableByIndex},
    {"ID3D10ShaderReflectionConstantBuffer::GetVariableByName", bridge_CB_GetVariableByName},
    {"ID3D10ShaderReflectionVariable::GetDesc", bridge_Var_GetDesc},
    {"ID3D10ShaderReflectionVariable::GetType", bridge_Var_GetType},
    {"ID3D10ShaderReflectionType::GetDesc", bridge_Type_GetDesc},
    {"ID3D10ShaderReflectionType::GetMemberTypeByIndex", bridge_Type_GetMemberTypeByIndex},
    {"ID3D10ShaderReflectionType::GetMemberTypeByName", bridge_Type_GetMemberTypeByName},
    {"ID3D10ShaderReflectionType::GetMemberTypeName", bridge_Type_GetMemberTypeName},
    {"ID3D11ShaderReflection::QueryInterface", com_query}, {"ID3D11ShaderReflection::AddRef", com_addref},
    {"ID3D11ShaderReflection::Release", com_release}, {"ID3D11ShaderReflection::GetDesc", bridge_Reflect_GetDesc},
    {"ID3D11ShaderReflection::GetConstantBufferByIndex", bridge_Reflect_GetConstantBufferByIndex},
    {"ID3D11ShaderReflection::GetConstantBufferByName", bridge_Reflect_GetConstantBufferByName},
    {"ID3D11ShaderReflection::GetResourceBindingDesc", bridge_Reflect_GetResourceBindingDesc},
    {"ID3D11ShaderReflection::GetInputParameterDesc", bridge_Reflect_GetInputParameterDesc},
    {"ID3D11ShaderReflection::GetOutputParameterDesc", bridge_Reflect_GetOutputParameterDesc},
    {"ID3D11ShaderReflection::GetPatchConstantParameterDesc", bridge_Reflect_GetPatchConstantParameterDesc},
    {"ID3D11ShaderReflection::GetVariableByName", bridge_Reflect_GetVariableByName},
    {"ID3D11ShaderReflection::GetResourceBindingDescByName", bridge_Reflect_GetResourceBindingDescByName},
    {"ID3D11ShaderReflection::GetMovInstructionCount", bridge_Reflect_MovCount},
    {"ID3D11ShaderReflection::GetMovcInstructionCount", bridge_Reflect_MovcCount},
    {"ID3D11ShaderReflection::GetConversionInstructionCount", bridge_Reflect_ConversionCount},
    {"ID3D11ShaderReflection::GetBitwiseInstructionCount", bridge_Reflect_BitwiseCount},
    {"ID3D11ShaderReflection::GetGSInputPrimitive", bridge_Reflect_Zero},
    {"ID3D11ShaderReflection::IsSampleFrequencyShader", bridge_Reflect_Zero},
    {"ID3D11ShaderReflection::GetNumInterfaceSlots", bridge_Reflect_Zero},
    {"ID3D11ShaderReflection::GetMinFeatureLevel", bridge_Reflect_GetMinFeatureLevel},
    {"ID3D11ShaderReflection::GetThreadGroupSize", bridge_Reflect_GetThreadGroupSize},
    {"ID3D11ShaderReflection::GetRequiresFlags", bridge_Reflect_Zero},
    {"ID3D11ShaderReflectionConstantBuffer::GetDesc", bridge_CB_GetDesc},
    {"ID3D11ShaderReflectionConstantBuffer::GetVariableByIndex", bridge_CB_GetVariableByIndex},
    {"ID3D11ShaderReflectionConstantBuffer::GetVariableByName", bridge_CB_GetVariableByName},
    {"ID3D11ShaderReflectionVariable::GetDesc", bridge_Var_GetDesc},
    {"ID3D11ShaderReflectionVariable::GetType", bridge_Var_GetType},
    {"ID3D11ShaderReflectionVariable::GetBuffer", bridge_Var_GetBuffer},
    {"ID3D11ShaderReflectionVariable::GetInterfaceSlot", bridge_Var_GetInterfaceSlot},
    {"ID3D11ShaderReflectionType::GetDesc", bridge_Type_GetDesc},
    {"ID3D11ShaderReflectionType::GetMemberTypeByIndex", bridge_Type_GetMemberTypeByIndex},
    {"ID3D11ShaderReflectionType::GetMemberTypeByName", bridge_Type_GetMemberTypeByName},
    {"ID3D11ShaderReflectionType::GetMemberTypeName", bridge_Type_GetMemberTypeName},
    {"ID3D11ShaderReflectionType::IsEqual", bridge_Type_IsEqual},
    {"ID3D11ShaderReflectionType::GetSubType", bridge_Type_Zero},
    {"ID3D11ShaderReflectionType::GetBaseClass", bridge_Type_Zero},
    {"ID3D11ShaderReflectionType::GetNumInterfaces", bridge_Type_Zero},
    {"ID3D11ShaderReflectionType::GetInterfaceByIndex", bridge_Type_GetInterfaceByIndex},
    {"ID3D11ShaderReflectionType::IsOfType", bridge_Type_IsEqual},
    {"ID3D11ShaderReflectionType::ImplementsInterface", bridge_Type_ImplementsInterface},
    {nullptr, nullptr}
};
