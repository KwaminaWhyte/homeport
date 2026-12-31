/* ID3DXEffect: techniques and passes. Written for the kit from Microsoft's D3DX reference. A pass sets shaders and settings, and
 * then what its shaders read: constants, some of them worked out by the shader's preshader, and samplers. */
#include "effect.h"
#include "effect_fixed.h"

#include <cstdio>
#include <cstring>

/* Settings go to the program's own object when it gave one. While a state block records them they go to the device. */
#define SEND(call) (manager_ && !recording_states_ ? manager_->call : device_->call)

namespace {

struct Inputs final : KitD3dxRegisters { /* the registers of a preshader */
    explicit Inputs(std::vector<float> &to) : to_(to) {}
    HRESULT set(bool, D3DXREGISTER_SET set, UINT index, const DWORD *words, UINT count) override
    {
        const size_t first = size_t(index) * 4;
        if (set != D3DXRS_FLOAT4) return D3D_OK;
        for (size_t i = 0; i < size_t(count) * 4 && first + i < to_.size(); ++i) memcpy(&to_[first + i], &words[i], 4);
        return D3D_OK;
    }

private:
    std::vector<float> &to_;
};

/* The settings of a pass in the order in which the compiler numbers them. */
const WORD RENDER_STATES[103] = {
    7, 8, 9, 14, 15, 16, 19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 34, 35, 36, 37, 38, 48, 52, 53, 54, 55, 56, 57, 58, 59, 60,
    128, 129, 130, 131, 132, 133, 134, 135, 198, 199, 200, 201, 202, 203, 204, 205,
    136, 137, 139, 140, 141, 142, 143, 145, 146, 147, 148, 151, 152, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 165, 166, 167, 168,
    170, 171, 172, 173, 174, 175, 176, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 206, 207, 208, 209,
};
const BYTE STAGE_STATES[18] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 22, 23, 24, 26, 27, 28, 32};
enum : DWORD { FIRST_STAGE_STATE = 103, SAMPLER_TEXTURE = 164, LAST_SAMPLER_STATE = 177 };

} // namespace

/* -- Reading the file further ---------------------------------------------------------------------------------------- */

/* The parameters that a table of constants names. */
void KitEffect::link(ID3DXConstantTable *table, std::vector<KitEffectProgram::Link> &links, std::vector<KitEffectProgram::Sampler> *samplers) const
{
    D3DXCONSTANTTABLE_DESC all = {};
    table->GetDesc(&all);
    for (UINT i = 0; i < all.Constants; ++i) {
        const D3DXHANDLE handle = table->GetConstant(nullptr, i);
        D3DXCONSTANT_DESC c = {};
        UINT one = 1;
        table->GetConstantDesc(handle, &c, &one);
        for (size_t j = 0; j < file_.parameters; ++j) {
            const D3DXPARAMETER_DESC &d = file_.values[j].desc;
            if (!d.Name || strcmp(d.Name, c.Name)) continue;
            if (c.RegisterSet == D3DXRS_SAMPLER) {
                if (samplers) samplers->push_back({j, c.RegisterIndex, c.RegisterCount});
            } else if (d.Class != D3DXPC_OBJECT) links.push_back({j, handle, c.RegisterIndex, c.RegisterCount / c.Elements, c.RegisterCount});
            break;
        }
    }
}

bool KitEffect::prepare(std::unique_ptr<KitPreshader> &to, std::vector<KitEffectProgram::Link> &links, const void *data, size_t bytes)
{
    to = std::make_unique<KitPreshader>();
    if (!to->read(static_cast<const BYTE *>(data), bytes)) return false;
    if (to->table) link(to->table, links, nullptr);
    return true;
}

/* A shader of the file, which is whole: the reader looked. */
bool KitEffect::program(const BYTE *code, bool vertex)
{
    std::unique_ptr<KitEffectProgram> &p = programs_[code];
    if (p) return p->vertex == vertex;
    p = std::make_unique<KitEffectProgram>();
    p->code = reinterpret_cast<const DWORD *>(code), p->vertex = vertex;
    if (vertex != (*p->code >> 16 == 0xfffe)) return false;
    LPCVOID data = nullptr;
    UINT bytes = 0;
    if (D3DXFindShaderComment(p->code, MAKEFOURCC('C', 'T', 'A', 'B'), &data, &bytes) == S_OK) {
        if (FAILED(kit_d3dx_constant_table(data, bytes, &p->table))) return false;
        link(p->table, p->constants, &p->samplers);
    }
    if (D3DXFindShaderComment(p->code, MAKEFOURCC('P', 'R', 'E', 'S'), &data, &bytes) == S_OK && !prepare(p->before, p->inputs, data, bytes)) return false;
    return true;
}

HRESULT KitEffect::prepare_drawing()
{
    using From = KitEffectFile::From;
    actions_.resize(file_.settings.size());
    for (size_t i = 0; i < file_.settings.size(); ++i) {
        const KitEffectFile::Setting &s = file_.settings[i];
        Action &a = actions_[i];
        const D3DXPARAMETER_TYPE type = file_.values[s.value].desc.Type;
        const bool shader = type == D3DXPT_VERTEXSHADER || type == D3DXPT_PIXELSHADER;
        const char *name = reinterpret_cast<const char *>(s.data);
        size_t used = 0;
        if (s.from == From::VALUE) continue;
        if (s.from == From::CODE && shader) {
            if (s.bytes && !program(s.data, type == D3DXPT_VERTEXSHADER)) return D3DXERR_INVALIDDATA;
            continue;
        }
        if (s.from == From::ELEMENT) { /* the length of the array's name, the name, and what works out the place in it */
            DWORD length = 0;
            if (s.bytes < 8) return D3DXERR_INVALIDDATA;
            memcpy(&length, s.data, 4);
            if (!length || length > s.bytes - 4 || s.data[4 + length - 1]) return D3DXERR_INVALIDDATA;
            name += 4, used = 4 + ((size_t(length) + 3) & ~size_t(3));
        }
        if (s.from != From::CODE) {
            const Value *v = named(nullptr, name);
            if (!v || size_t(v - file_.values.data()) >= top_.size() || (s.from == From::ELEMENT && !v->desc.Elements)) return D3DXERR_INVALIDDATA;
            a.parameter = size_t(v - file_.values.data());
        }
        if (s.from != From::NAME && (used >= s.bytes || !prepare(a.code, a.inputs, s.data + used, s.bytes - used))) return D3DXERR_INVALIDDATA;
    }
    for (const Value &v : file_.values) {
        const bool shader = v.desc.Class == D3DXPC_OBJECT && (v.desc.Type == D3DXPT_VERTEXSHADER || v.desc.Type == D3DXPT_PIXELSHADER);
        if (!shader || v.desc.Elements) continue;
        const KitEffectFile::Data &d = file_.objects[file_.words[v.words]];
        if (d.bytes && !program(d.data, v.desc.Type == D3DXPT_VERTEXSHADER)) return D3DXERR_INVALIDDATA;
    }
    return D3D_OK;
}

/* -- What a setting is now -------------------------------------------------------------------------------------------- */

bool KitEffect::changed(size_t value) const { return stamps_[top_[value]] > sent_; }

bool KitEffect::changed(const std::vector<KitEffectProgram::Link> &links) const
{
    for (const auto &l : links) if (changed(l.parameter)) return true;
    return false;
}

void KitEffect::work_out(KitPreshader &code, const std::vector<KitEffectProgram::Link> &links)
{
    Inputs to(code.inputs);
    for (const auto &l : links) {
        const Value &v = file_.values[l.parameter];
        kit_d3dx_send_constant(code.table, l.constant, &file_.words[v.words], size_t(v.word_count) * 4, to);
    }
    code.run();
}

/* The value that a setting has, itself or by way of a parameter; null when it is an expression, whose numbers go to `numbers`. */
const KitEffect::Value *KitEffect::resolve(size_t setting, DWORD (&numbers)[4], bool all, bool &news)
{
    using From = KitEffectFile::From;
    const KitEffectFile::Setting &s = file_.settings[setting];
    Action &a = actions_[setting];
    const Value *own = &file_.values[s.value];
    news = all || (a.code && changed(a.inputs)) || (s.from != From::VALUE && s.from != From::CODE && changed(a.parameter));
    if (s.from == From::VALUE || !news) return plain(own);
    if (s.from == From::NAME) return plain(&file_.values[a.parameter]);
    if (!a.code) return own; /* a shader */
    work_out(*a.code, a.inputs);
    if (s.from == From::ELEMENT) {
        const Value &array = file_.values[a.parameter];
        const float place = a.code->outputs[0];
        return &file_.values[array.first_element + (place >= 0 && place < float(array.desc.Elements) ? size_t(place) : 0)];
    }
    for (UINT i = 0; i < 4; ++i) {
        const float number = i < a.code->outputs.size() ? a.code->outputs[i] : 0;
        memcpy(&numbers[i], &number, 4);
        numbers[i] = kit_d3dx_converted(numbers[i], D3DXPT_FLOAT, own->desc.Type);
    }
    return nullptr;
}

/* -- Sending ----------------------------------------------------------------------------------------------------------- */

HRESULT KitEffect::Registers::set(bool vertex, D3DXREGISTER_SET set, UINT index, const DWORD *words, UINT count)
{
    if (index < first) {
        if (count <= first - index) return D3D_OK;
        words += size_t(first - index) * (set == D3DXRS_BOOL ? 1 : 4), count -= first - index, index = first;
    }
    if (index >= last) return D3D_OK;
    if (count > last - index) count = last - index;
    return effect.send(vertex, set, index, words, count);
}

HRESULT KitEffect::send(bool vertex, D3DXREGISTER_SET set, UINT index, const DWORD *words, UINT count)
{
    const auto *floats = reinterpret_cast<const float *>(words);
    const auto *ints = reinterpret_cast<const int *>(words);
    switch (set) {
    case D3DXRS_BOOL: return vertex ? SEND(SetVertexShaderConstantB(index, ints, count)) : SEND(SetPixelShaderConstantB(index, ints, count));
    case D3DXRS_INT4: return vertex ? SEND(SetVertexShaderConstantI(index, ints, count)) : SEND(SetPixelShaderConstantI(index, ints, count));
    case D3DXRS_FLOAT4: return vertex ? SEND(SetVertexShaderConstantF(index, floats, count)) : SEND(SetPixelShaderConstantF(index, floats, count));
    default: return D3DERR_INVALIDCALL;
    }
}

void KitEffect::set_constants(KitEffectProgram &p, bool all)
{
    for (const auto &l : p.constants) {
        if (!all && !changed(l.parameter)) continue;
        const Value &v = file_.values[l.parameter];
        const Span span = recording_states_ ? Span{} : spans_[l.parameter]; /* the range may be wider when it draws */
        Registers to = {*this, l.index + (span.start < l.count ? span.start * l.each : l.count), span.stop < l.count ? l.index + span.stop * l.each : UINT(-1)};
        kit_d3dx_send_constant(p.table, l.constant, &file_.words[v.words], size_t(v.word_count) * 4, to);
    }
    if (!p.before || (!all && !changed(p.inputs))) return;
    work_out(*p.before, p.inputs);
    for (const auto &r : p.before->ranges) if (r.count) send(p.vertex, D3DXRS_FLOAT4, r.first, reinterpret_cast<const DWORD *>(&p.before->outputs[size_t(r.first) * 4]), r.count);
}

/* Its texture or a state: one of a sampler's own settings, or one that a pass has for a stage. */
HRESULT KitEffect::set_sampler(DWORD stage, const KitEffectFile::Setting &s, const Value *now, DWORD number)
{
    if (s.operation == SAMPLER_TEXTURE) {
        if (!now || now->desc.Class != D3DXPC_OBJECT || now->desc.Type < D3DXPT_TEXTURE || now->desc.Type > D3DXPT_TEXTURECUBE || !now->word_count) return D3D_OK;
        return SEND(SetTexture(stage, static_cast<IDirect3DBaseTexture9 *>(objects_[file_.words[now->words]].object.get())));
    }
    if (s.operation < SAMPLER_TEXTURE || s.operation > LAST_SAMPLER_STATE || (now && (now->desc.Class >= D3DXPC_OBJECT || !now->word_count))) return D3D_OK;
    if (now) number = kit_d3dx_converted(file_.words[now->words], now->desc.Type, file_.values[s.value].desc.Type);
    return SEND(SetSamplerState(stage, D3DSAMPLERSTATETYPE(s.operation - SAMPLER_TEXTURE), number));
}

void KitEffect::set_samplers(KitEffectProgram &p, bool all)
{
    for (const auto &s : p.samplers) {
        const Value &v = file_.values[s.parameter];
        const bool array = v.desc.Elements != 0;
        for (UINT i = 0; i < s.count && (array ? i < v.desc.Elements : !i); ++i) {
            const Value &one = array ? file_.values[v.first_element + i] : v;
            const DWORD stage = s.index + i + (p.vertex ? DWORD(D3DVERTEXTEXTURESAMPLER0) : 0);
            set_one_sampler(stage, one, all);
        }
    }
}

HRESULT KitEffect::set_one_sampler(DWORD stage, const Value &sampler, bool all)
{
    HRESULT result = D3D_OK;
    for (size_t j = sampler.first_setting; j < sampler.first_setting + sampler.settings; ++j) {
        DWORD numbers[4] = {};
        bool news = false;
        const Value *now = resolve(j, numbers, all, news);
        const HRESULT hr = news ? set_sampler(stage, file_.settings[j], now, numbers[0]) : D3D_OK;
        if (FAILED(hr)) result = hr;
    }
    return result;
}

IUnknown *KitEffect::made_shader(KitEffectProgram &p)
{
    if (p.shader) return p.shader;
    IDirect3DVertexShader9 *vertex = nullptr;
    IDirect3DPixelShader9 *pixel = nullptr;
    const HRESULT hr = p.vertex ? device_->CreateVertexShader(p.code, &vertex) : device_->CreatePixelShader(p.code, &pixel);
    if (SUCCEEDED(hr)) p.shader = vertex ? static_cast<IUnknown *>(vertex) : pixel;
    return p.shader;
}

/* The shader that a pass sets, with what feeds it; one that the program made itself has nothing. */
HRESULT KitEffect::set_shader(size_t setting, bool vertex, bool all, DWORD without)
{
    DWORD numbers[4] = {};
    bool news = false;
    const Value *now = resolve(setting, numbers, all, news);
    if (!news) return D3D_OK;
    const KitEffectFile::Setting &s = file_.settings[setting];
    const BYTE *code = nullptr;
    IUnknown *shader = nullptr;
    if (s.from == KitEffectFile::From::CODE) code = s.bytes ? s.data : nullptr;
    else if (now && now->desc.Class == D3DXPC_OBJECT && now->desc.Type == (vertex ? D3DXPT_VERTEXSHADER : D3DXPT_PIXELSHADER) && now->word_count) {
        const DWORD which = file_.words[now->words];
        if (objects_[which].set) shader = objects_[which].object.get();
        else if (file_.objects[which].bytes) code = file_.objects[which].data;
    }
    const auto found = code ? programs_.find(code) : programs_.end();
    KitEffectProgram *p = found == programs_.end() ? nullptr : found->second.get();
    if (p && !(shader = made_shader(*p))) return std::fprintf(stderr, "D3DX9: the device does not take a shader of an effect\n"), D3DERR_INVALIDCALL;
    using_[vertex ? 0 : 1] = p, fresh_[vertex ? 0 : 1] = true;
    if (without & D3DXFX_DONOTSAVESHADERSTATE) return D3D_OK;
    return vertex ? SEND(SetVertexShader(static_cast<IDirect3DVertexShader9 *>(shader))) : SEND(SetPixelShader(static_cast<IDirect3DPixelShader9 *>(shader)));
}

HRESULT KitEffect::set_state(size_t setting, bool all)
{
    const KitEffectFile::Setting &s = file_.settings[setting];
    DWORD numbers[4] = {};
    bool news = false;
    const Value *now = resolve(setting, numbers, all, news);
    if (news && s.operation >= SAMPLER_TEXTURE && s.operation <= LAST_SAMPLER_STATE) return set_sampler(s.index, s, now, numbers[0]);
    if (!news || (now && (now->desc.Class >= D3DXPC_OBJECT || !now->word_count))) return D3D_OK;
    const DWORD number = now ? kit_d3dx_converted(file_.words[now->words], now->desc.Type, file_.values[s.value].desc.Type) : numbers[0];
    if (s.operation < FIRST_STAGE_STATE) return SEND(SetRenderState(D3DRENDERSTATETYPE(RENDER_STATES[s.operation]), number));
    if (s.operation - FIRST_STAGE_STATE < sizeof STAGE_STATES) return SEND(SetTextureStageState(s.index, D3DTEXTURESTAGESTATETYPE(STAGE_STATES[s.operation - FIRST_STAGE_STATE]), number));
    static bool said[256];
    if (!said[s.operation & 255]) said[s.operation & 255] = true, std::fprintf(stderr, "D3DX9: setting %u of an effect's pass is not implemented by the porting kit\n", unsigned(s.operation));
    return D3D_OK;
}

HRESULT KitEffect::set_pass(const Group &pass, bool all, DWORD without)
{
    HRESULT result = D3D_OK;
    if (all) using_[0] = using_[1] = nullptr;
    fresh_[0] = fresh_[1] = false;
    for (size_t i = pass.first; i < pass.first + pass.count; ++i) {
        const DWORD operation = file_.settings[i].operation;
        const bool shader = operation == VERTEX_SHADER || operation == PIXEL_SHADER;
        const HRESULT hr = shader ? set_shader(i, operation == VERTEX_SHADER, all, without) : operation >= KIT_FX_LIGHT_TYPE ? set_fixed(i, all, without) : set_state(i, all);
        if (FAILED(hr)) result = hr;
    }
    const HRESULT lights = set_lights(pass, all);
    if (FAILED(lights)) result = lights;
    for (int i = 0; i < 2; ++i) {
        if (!using_[i]) continue;
        if (!(without & D3DXFX_DONOTSAVESHADERSTATE)) set_constants(*using_[i], all || fresh_[i]);
        if (!(without & D3DXFX_DONOTSAVESAMPLERSTATE)) set_samplers(*using_[i], all || fresh_[i]);
    }
    if (!recording_states_) sent_ = now_;
    return result;
}

/* -- Techniques and passes ---------------------------------------------------------------------------------------------- */

HRESULT KitEffect::SetTechnique(D3DXHANDLE technique)
{
    const Group *t = technique_of(technique);
    if (!t) return D3DERR_INVALIDCALL;
    technique_ = size_t(t - file_.techniques.data());
    return D3D_OK;
}

D3DXHANDLE KitEffect::GetCurrentTechnique() { return technique_ < file_.techniques.size() ? technique_handle(technique_) : nullptr; }

/* A technique is good when the device takes its shaders. */
HRESULT KitEffect::validate(const Group &t)
{
    for (size_t i = t.first; i < t.first + t.count; ++i)
        for (const DWORD operation : {VERTEX_SHADER, PIXEL_SHADER}) {
            const auto found = programs_.find(shader_code(file_.passes[i], operation));
            if (found != programs_.end() && !made_shader(*found->second)) return D3DERR_INVALIDCALL;
        }
    return D3D_OK;
}

HRESULT KitEffect::ValidateTechnique(D3DXHANDLE technique)
{
    const Group *t = technique_of(technique ? technique : GetCurrentTechnique());
    return t ? validate(*t) : D3DERR_INVALIDCALL;
}

HRESULT KitEffect::FindNextValidTechnique(D3DXHANDLE technique, D3DXHANDLE *next)
{
    const Group *t = technique_of(technique);
    if (!next || (technique && !t)) return D3DERR_INVALIDCALL;
    *next = nullptr;
    for (size_t i = t ? size_t(t - file_.techniques.data()) + 1 : 0; i < file_.techniques.size(); ++i)
        if (SUCCEEDED(validate(file_.techniques[i]))) return *next = technique_handle(i), D3D_OK;
    return D3D_OK;
}

std::vector<KitEffectProgram *> KitEffect::choices(const Group &pass) const
{
    std::vector<KitEffectProgram *> all;
    const auto add = [&](const BYTE *code) {
        const auto found = code ? programs_.find(code) : programs_.end();
        if (found != programs_.end()) all.push_back(found->second.get());
    };
    for (const DWORD operation : {VERTEX_SHADER, PIXEL_SHADER}) add(shader_code(pass, operation));
    for (size_t i = pass.first; i < pass.first + pass.count; ++i) {
        const DWORD operation = file_.settings[i].operation;
        if ((operation != VERTEX_SHADER && operation != PIXEL_SHADER) || file_.settings[i].from != KitEffectFile::From::ELEMENT) continue;
        const Value &array = file_.values[actions_[i].parameter];
        for (UINT k = 0; k < array.desc.Elements; ++k) {
            const Value &one = file_.values[array.first_element + k];
            if (one.desc.Class == D3DXPC_OBJECT && one.word_count) add(file_.objects[file_.words[one.words]].data);
        }
    }
    return all;
}

BOOL KitEffect::IsParameterUsed(D3DXHANDLE parameter, D3DXHANDLE technique)
{
    const Value *v = value_of(parameter);
    const Group *t = technique_of(technique ? technique : GetCurrentTechnique());
    if (!v || !t || size_t(v - file_.values.data()) >= top_.size()) return FALSE;
    const size_t top = top_[size_t(v - file_.values.data())];
    const auto linked = [&](const std::vector<KitEffectProgram::Link> &links) {
        for (const auto &l : links) if (l.parameter == top) return true;
        return false;
    };
    const auto set_by = [&](size_t setting) {
        const Action &a = actions_[setting];
        if (linked(a.inputs) || (a.parameter != KitEffectFile::NONE && top_[a.parameter] == top)) return true;
        if (file_.settings[setting].operation != KIT_FX_SAMPLER || a.parameter == KitEffectFile::NONE) return false;
        const Value &sampler = file_.values[a.parameter]; /* what the sampler reads */
        for (size_t j = sampler.first_setting; j < sampler.first_setting + sampler.settings; ++j)
            if (linked(actions_[j].inputs) || (actions_[j].parameter != KitEffectFile::NONE && top_[actions_[j].parameter] == top)) return true;
        return false;
    };
    for (size_t i = t->first; i < t->first + t->count; ++i) {
        const Group &pass = file_.passes[i];
        for (size_t j = pass.first; j < pass.first + pass.count; ++j) if (set_by(j)) return TRUE;
        for (const KitEffectProgram *p : choices(pass)) {
            if (linked(p->constants) || linked(p->inputs)) return TRUE;
            for (const auto &s : p->samplers) {
                if (s.parameter == top) return TRUE;
                const Value &sampler = file_.values[s.parameter];
                const Value *all = sampler.desc.Elements ? &file_.values[sampler.first_element] : &sampler;
                for (UINT k = 0; k < (sampler.desc.Elements ? sampler.desc.Elements : 1); ++k)
                    for (size_t j = all[k].first_setting; j < all[k].first_setting + all[k].settings; ++j) if (set_by(j)) return TRUE;
            }
        }
    }
    return FALSE;
}

/* The settings that the passes of a technique change, in a state block of the device. It is made once, so it has what each shader
 * sets that an index can choose later. */
IDirect3DStateBlock9 *KitEffect::saved_states(size_t technique, DWORD without)
{
    const auto found = blocks_.find({technique, without});
    if (found != blocks_.end()) return found->second.get();
    IDirect3DStateBlock9 *block = nullptr;
    if (FAILED(device_->BeginStateBlock())) return nullptr; /* the program records one of its own */
    recording_states_ = true;
    const Group &t = file_.techniques[technique];
    for (size_t i = t.first; i < t.first + t.count; ++i) {
        set_pass(file_.passes[i], true, without);
        for (KitEffectProgram *p : choices(file_.passes[i])) {
            if (!(without & D3DXFX_DONOTSAVESHADERSTATE)) set_constants(*p, true);
            if (!(without & D3DXFX_DONOTSAVESAMPLERSTATE)) set_samplers(*p, true);
        }
    }
    recording_states_ = false;
    if (FAILED(device_->EndStateBlock(&block)) || !block) return nullptr;
    blocks_[{technique, without}].take(block);
    return block;
}

HRESULT KitEffect::Begin(UINT *passes, DWORD flags)
{
    if (technique_ >= file_.techniques.size() || active_ != KitEffectFile::NONE) return D3DERR_INVALIDCALL;
    const Group &t = file_.techniques[technique_];
    const HRESULT hr = validate(t);
    if (FAILED(hr)) return hr;
    saved_ = nullptr;
    if (!(flags & D3DXFX_DONOTSAVESTATE) && !manager_) {
        saved_ = saved_states(technique_, flags & (D3DXFX_DONOTSAVESHADERSTATE | D3DXFX_DONOTSAVESAMPLERSTATE));
        know_lights(t);
        if (saved_) saved_->Capture();
    }
    active_ = technique_, pass_ = KitEffectFile::NONE;
    if (passes) *passes = t.count;
    return D3D_OK;
}

HRESULT KitEffect::BeginPass(UINT pass)
{
    if (active_ == KitEffectFile::NONE || pass_ != KitEffectFile::NONE || pass >= file_.techniques[active_].count) return D3DERR_INVALIDCALL;
    pass_ = file_.techniques[active_].first + pass;
    return set_pass(file_.passes[pass_], true, 0);
}

HRESULT KitEffect::CommitChanges() { return pass_ == KitEffectFile::NONE ? D3DERR_INVALIDCALL : now_ == sent_ ? D3D_OK : set_pass(file_.passes[pass_], false, 0); }

HRESULT KitEffect::EndPass()
{
    if (pass_ == KitEffectFile::NONE) return D3DERR_INVALIDCALL;
    pass_ = KitEffectFile::NONE;
    return D3D_OK;
}

HRESULT KitEffect::End()
{
    if (active_ != KitEffectFile::NONE && saved_) saved_->Apply();
    active_ = pass_ = KitEffectFile::NONE, saved_ = nullptr;
    return D3D_OK;
}

HRESULT KitEffect::OnLostDevice() { return blocks_.clear(), saved_ = nullptr, D3D_OK; }
HRESULT KitEffect::OnResetDevice() { return D3D_OK; }

HRESULT KitEffect::SetStateManager(LPD3DXEFFECTSTATEMANAGER manager)
{
    ID3DXEffectStateManager *before = manager_;
    given_manager_ = manager, manager_ = manager && kit_d3dx_manager ? kit_d3dx_manager(manager) : manager;
    if (manager_) manager_->AddRef();
    if (before) before->Release();
    return D3D_OK;
}

HRESULT KitEffect::GetStateManager(LPD3DXEFFECTSTATEMANAGER *manager)
{
    if (!manager) return D3DERR_INVALIDCALL;
    if (manager_) manager_->AddRef();
    *manager = given_manager_;
    return D3D_OK;
}
