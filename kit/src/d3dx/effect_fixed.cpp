/* ID3DXEffect: what a pass says about lights, materials, transforms and constants. Written for the kit from Microsoft's page
 * "Effect States (Direct3D 9)". Direct3D takes a light or a material only as a whole, so the members that a pass names are put
 * together; the page says that the others get a default. */
#include "effect.h"
#include "effect_fixed.h"

#include <algorithm>
#include <cstring>

#define SEND(call) (manager_ && !recording_states_ ? manager_->call : device_->call)

namespace {

struct Member { DWORD operation; size_t offset; UINT count; };
#define OF(type, member) offsetof(type, member), UINT(sizeof(type::member) / 4)
const Member LIGHT[] = {{KIT_FX_LIGHT_TYPE, OF(D3DLIGHT9, Type)}, {KIT_FX_LIGHT_DIFFUSE, OF(D3DLIGHT9, Diffuse)}, {KIT_FX_LIGHT_SPECULAR, OF(D3DLIGHT9, Specular)},
    {KIT_FX_LIGHT_AMBIENT, OF(D3DLIGHT9, Ambient)}, {KIT_FX_LIGHT_POSITION, OF(D3DLIGHT9, Position)}, {KIT_FX_LIGHT_DIRECTION, OF(D3DLIGHT9, Direction)},
    {KIT_FX_LIGHT_RANGE, OF(D3DLIGHT9, Range)}, {KIT_FX_LIGHT_FALLOFF, OF(D3DLIGHT9, Falloff)}, {KIT_FX_LIGHT_ATTENUATION0, OF(D3DLIGHT9, Attenuation0)},
    {KIT_FX_LIGHT_ATTENUATION1, OF(D3DLIGHT9, Attenuation1)}, {KIT_FX_LIGHT_ATTENUATION2, OF(D3DLIGHT9, Attenuation2)}, {KIT_FX_LIGHT_THETA, OF(D3DLIGHT9, Theta)},
    {KIT_FX_LIGHT_PHI, OF(D3DLIGHT9, Phi)}};
const Member MATERIAL[] = {{KIT_FX_MATERIAL_DIFFUSE, OF(D3DMATERIAL9, Diffuse)}, {KIT_FX_MATERIAL_AMBIENT, OF(D3DMATERIAL9, Ambient)},
    {KIT_FX_MATERIAL_SPECULAR, OF(D3DMATERIAL9, Specular)}, {KIT_FX_MATERIAL_EMISSIVE, OF(D3DMATERIAL9, Emissive)}, {KIT_FX_MATERIAL_POWER, OF(D3DMATERIAL9, Power)}};
#undef OF

enum : DWORD { MOST_LIGHTS = 0xffff }; /* a damaged file may ask for the four billionth, and DXVK keeps a list */
bool of_light(DWORD operation) { return operation >= KIT_FX_LIGHT_TYPE && operation <= KIT_FX_LIGHT_PHI; }
bool of_material(DWORD operation) { return operation >= KIT_FX_MATERIAL_DIFFUSE && operation <= KIT_FX_MATERIAL_POWER; }

} // namespace

/* The value of such a setting: its own, or that of the parameter that it names, with all elements. */
const KitEffect::Value *KitEffect::fixed_value(size_t setting) const
{
    const KitEffectFile::Setting &s = file_.settings[setting];
    if (s.from != KitEffectFile::From::VALUE && s.from != KitEffectFile::From::NAME) return nullptr; /* the kit's compiler makes no others */
    return &file_.values[s.from == KitEffectFile::From::NAME ? actions_[setting].parameter : s.value];
}

/* One light or the material, from everything that the pass says about it. */
template <size_t N, class Whole> void KitEffect::gather(const Group &pass, const void *members, Whole &to, DWORD index) const
{
    const Member (&all)[N] = *static_cast<const Member (*)[N]>(members);
    for (size_t i = pass.first; i < pass.first + pass.count; ++i) {
        const KitEffectFile::Setting &s = file_.settings[i];
        for (const Member &m : all) {
            const Value *v = m.operation == s.operation && s.index == index ? fixed_value(i) : nullptr;
            if (!v || v->desc.Class >= D3DXPC_OBJECT) continue;
            const D3DXPARAMETER_TYPE type = m.operation == KIT_FX_LIGHT_TYPE ? D3DXPT_INT : D3DXPT_FLOAT;
            for (UINT k = 0; k < std::min(m.count, v->word_count); ++k) {
                const DWORD word = kit_d3dx_converted(file_.words[v->words + k], v->desc.Type, type);
                memcpy(reinterpret_cast<BYTE *>(&to) + m.offset + k * 4, &word, 4);
            }
        }
    }
}

/* The lights and the material that a pass names, when one of their members is news. */
HRESULT KitEffect::set_lights(const Group &pass, bool all)
{
    HRESULT result = D3D_OK;
    std::vector<DWORD> lights;
    bool material = false;
    for (size_t i = pass.first; i < pass.first + pass.count; ++i) {
        const KitEffectFile::Setting &s = file_.settings[i];
        if ((!of_light(s.operation) || s.index > MOST_LIGHTS) && !of_material(s.operation)) continue;
        if (!all && (s.from != KitEffectFile::From::NAME || !changed(actions_[i].parameter))) continue;
        if (of_material(s.operation)) material = true;
        else if (std::find(lights.begin(), lights.end(), s.index) == lights.end()) lights.push_back(s.index);
    }
    for (const DWORD index : lights) {
        D3DLIGHT9 light = {}; /* the one that Direct3D itself has for a light that nobody set */
        light.Type = D3DLIGHT_DIRECTIONAL, light.Diffuse.r = light.Diffuse.g = light.Diffuse.b = 1, light.Direction.z = 1;
        gather<sizeof LIGHT / sizeof *LIGHT>(pass, &LIGHT, light, index);
        const HRESULT hr = SEND(SetLight(index, &light));
        if (FAILED(hr)) result = hr;
    }
    if (!material) return result;
    D3DMATERIAL9 whole = {};
    gather<sizeof MATERIAL / sizeof *MATERIAL>(pass, &MATERIAL, whole, 0);
    const HRESULT hr = SEND(SetMaterial(&whole));
    return FAILED(hr) ? hr : result;
}

/* A state block of DXVK keeps the "on" that it recorded for a light that the device has never heard of, and End would leave it burning. */
void KitEffect::know_lights(const Group &technique)
{
    for (size_t i = technique.first; i < technique.first + technique.count; ++i)
        for (size_t j = file_.passes[i].first; j < file_.passes[i].first + file_.passes[i].count; ++j) {
            const KitEffectFile::Setting &s = file_.settings[j];
            BOOL on;
            if (s.operation == KIT_FX_LIGHT_ENABLE && s.index <= MOST_LIGHTS && FAILED(device_->GetLightEnable(s.index, &on))) device_->LightEnable(s.index, FALSE);
        }
}

/* Constants: a row of numbers fills one register after the other, a vector has one of its own, and a matrix one for each column. */
HRESULT KitEffect::set_registers(const KitEffectFile::Setting &s, const Value &v)
{
    const bool vertex = s.operation <= KIT_FX_VERTEX_BOOLS;
    const DWORD kind = s.operation - (vertex ? KIT_FX_VERTEX_FLOATS : KIT_FX_PIXEL_FLOATS);
    const D3DXREGISTER_SET set = kind == 0 ? D3DXRS_FLOAT4 : kind == 1 ? D3DXRS_INT4 : D3DXRS_BOOL;
    const D3DXPARAMETER_TYPE type = kind == 0 ? D3DXPT_FLOAT : kind == 1 ? D3DXPT_INT : D3DXPT_BOOL;
    const UINT room = kind ? 16 : 256;
    std::vector<DWORD> words;
    const UINT rows = v.desc.Rows, columns = v.desc.Columns;
    if (v.desc.Class >= D3DXPC_OBJECT || !rows || !columns || s.index >= room) return D3D_OK;
    const auto put = [&](size_t at) { words.push_back(kit_d3dx_converted(file_.words[v.words + at], v.desc.Type, type)); };
    if (kind == 2 || v.desc.Class == D3DXPC_SCALAR) for (size_t i = 0; i < v.word_count; ++i) put(i);
    else {
        const bool matrix = v.desc.Class != D3DXPC_VECTOR;
        for (size_t one = 0; one + size_t(rows) * columns <= v.word_count; one += size_t(rows) * columns)
            for (UINT i = 0; i < (matrix ? columns : 1); ++i) {
                for (UINT k = 0; k < (matrix ? rows : columns); ++k) put(one + (matrix ? size_t(k) * columns + i : k));
                words.resize((words.size() + 3) & ~size_t(3));
            }
    }
    if (kind != 2) words.resize((words.size() + 3) & ~size_t(3));
    const UINT count = std::min(UINT(words.size() / (kind == 2 ? 1 : 4)), room - s.index);
    return count ? send(vertex, set, s.index, words.data(), count) : D3D_OK;
}

/* One of these settings but for the members of lights and materials, which set_lights has. */
HRESULT KitEffect::set_fixed(size_t setting, bool all, DWORD without)
{
    const KitEffectFile::Setting &s = file_.settings[setting];
    const Value *v = fixed_value(setting);
    if (!v || s.operation >= KIT_FX_END) return D3D_OK;
    if (s.operation == KIT_FX_SAMPLER) {
        if (v->desc.Elements) v = &file_.values[v->first_element];
        return v->desc.Class == D3DXPC_OBJECT && !(without & D3DXFX_DONOTSAVESAMPLERSTATE) ? set_one_sampler(s.index, *v, all) : D3D_OK;
    }
    if (!all && (s.from != KitEffectFile::From::NAME || !changed(actions_[setting].parameter))) return D3D_OK;
    if (s.operation >= KIT_FX_VERTEX_FLOATS) return without & D3DXFX_DONOTSAVESHADERSTATE ? D3D_OK : set_registers(s, *v);
    if (v->desc.Class >= D3DXPC_OBJECT || !v->word_count) return D3D_OK;
    const auto number = [&](size_t at, D3DXPARAMETER_TYPE type) { return kit_d3dx_converted(file_.words[v->words + at], v->desc.Type, type); };
    if (s.operation == KIT_FX_LIGHT_ENABLE) return s.index > MOST_LIGHTS ? D3D_OK : SEND(LightEnable(s.index, BOOL(number(0, D3DXPT_BOOL))));
    if (s.operation == KIT_FX_PATCH_SEGMENTS) {
        const DWORD word = number(0, D3DXPT_FLOAT);
        float segments;
        memcpy(&segments, &word, 4);
        return SEND(SetNPatchMode(segments));
    }
    if (s.operation < KIT_FX_WORLD || s.operation > KIT_FX_TEXTURE_TRANSFORM) return D3D_OK;
    if (s.index >= (s.operation == KIT_FX_WORLD ? 256u : 8u)) return D3D_OK;
    D3DMATRIX m = {};
    for (UINT row = 0; row < 4; ++row)
        for (UINT column = 0; column < 4; ++column) {
            const size_t at = size_t(row) * v->desc.Columns + column;
            m.m[row][column] = row == column;
            if (row >= v->desc.Rows || column >= v->desc.Columns || at >= v->word_count) continue;
            const DWORD word = number(at, D3DXPT_FLOAT);
            memcpy(&m.m[row][column], &word, 4);
        }
    const DWORD which = s.operation == KIT_FX_WORLD ? DWORD(D3DTS_WORLDMATRIX(s.index)) : s.operation == KIT_FX_VIEW ? DWORD(D3DTS_VIEW)
        : s.operation == KIT_FX_PROJECTION ? DWORD(D3DTS_PROJECTION) : DWORD(D3DTS_TEXTURE0) + s.index;
    return SEND(SetTransform(D3DTRANSFORMSTATETYPE(which), &m));
}
