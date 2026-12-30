/* ID3DXEffect: the values of its parameters. Written for the kit from Microsoft's D3DX reference. Numbers are kept as the type
 * of the parameter has them, a matrix row by row whatever its class, and are converted when a call asks for another type. */
#include "effect.h"

#include <climits>
#include <cstring>

namespace {

DWORD bits_of(const void *from)
{
    DWORD bits;
    memcpy(&bits, from, 4);
    return bits;
}

bool holds(const D3DXPARAMETER_DESC &d, D3DXPARAMETER_TYPE first, D3DXPARAMETER_TYPE last) { return d.Class == D3DXPC_OBJECT && d.Type >= first && d.Type <= last; }

} // namespace

DWORD kit_d3dx_converted(DWORD bits, D3DXPARAMETER_TYPE from, D3DXPARAMETER_TYPE to)
{
    float number;
    if (to == D3DXPT_BOOL) return from == D3DXPT_FLOAT ? (memcpy(&number, &bits, 4), number != 0) : bits != 0;
    if (from == to) return bits;
    if (from == D3DXPT_BOOL) bits = bits != 0;
    if (to == D3DXPT_FLOAT) return number = float(INT(bits)), bits_of(&number);
    if (from == D3DXPT_BOOL) return bits;
    memcpy(&number, &bits, 4);
    return DWORD(number >= 2147483648.f ? INT_MAX : number > -2147483648.f ? INT(number) : INT_MIN);
}

/* -- Numbers --------------------------------------------------------------------------------------------------------- */

const KitEffect::Value *KitEffect::numbers(D3DXHANDLE handle) const
{
    const Value *v = value_of(handle);
    return v && v->desc.Class <= D3DXPC_MATRIX_COLUMNS ? v : nullptr;
}

HRESULT KitEffect::set_one(D3DXHANDLE h, D3DXPARAMETER_TYPE type, const void *value)
{
    const Value *v = numbers(h);
    if (!v || v->word_count != 1) return D3DERR_INVALIDCALL;
    const Change change(*this, *v);
    file_.words[v->words] = kit_d3dx_converted(bits_of(value), type, v->desc.Type);
    return D3D_OK;
}

HRESULT KitEffect::get_one(D3DXHANDLE h, D3DXPARAMETER_TYPE type, void *value) const
{
    const Value *v = numbers(h);
    if (!v || v->word_count != 1 || !value) return D3DERR_INVALIDCALL;
    const DWORD bits = kit_d3dx_converted(file_.words[v->words], v->desc.Type, type);
    memcpy(value, &bits, 4);
    return D3D_OK;
}

/* As many as the parameter has room for; what the program does not name stays. */
HRESULT KitEffect::set_row(D3DXHANDLE h, D3DXPARAMETER_TYPE type, const void *values, UINT count)
{
    const Value *v = numbers(h);
    if (!v || !values) return D3DERR_INVALIDCALL;
    const Change change(*this, *v);
    for (UINT i = 0; i < count && i < v->word_count; ++i) file_.words[v->words + i] = kit_d3dx_converted(bits_of(static_cast<const DWORD *>(values) + i), type, v->desc.Type);
    return D3D_OK;
}

HRESULT KitEffect::get_row(D3DXHANDLE h, D3DXPARAMETER_TYPE type, void *values, UINT count) const
{
    const Value *v = numbers(h);
    if (!v || !values) return D3DERR_INVALIDCALL;
    for (UINT i = 0; i < count && i < v->word_count; ++i) static_cast<DWORD *>(values)[i] = kit_d3dx_converted(file_.words[v->words + i], v->desc.Type, type);
    return D3D_OK;
}

HRESULT KitEffect::set_vectors(D3DXHANDLE h, const D3DXVECTOR4 *vectors, UINT count, bool array)
{
    const Value *v = numbers(h);
    if (!v || !vectors || v->desc.Class > D3DXPC_VECTOR || (array && !v->desc.Elements)) return D3DERR_INVALIDCALL;
    const Change change(*this, *v);
    const UINT width = v->desc.Columns;
    for (UINT i = 0; i < count && (i + 1) * width <= v->word_count; ++i)
        for (UINT j = 0; j < width; ++j) file_.words[v->words + i * width + j] = kit_d3dx_converted(bits_of(&vectors[i].x + j), D3DXPT_FLOAT, v->desc.Type);
    return D3D_OK;
}

HRESULT KitEffect::get_vectors(D3DXHANDLE h, D3DXVECTOR4 *vectors, UINT count, bool array) const
{
    const Value *v = numbers(h);
    if (!v || !vectors || v->desc.Class > D3DXPC_VECTOR || (array && !v->desc.Elements)) return D3DERR_INVALIDCALL;
    const UINT width = v->desc.Columns;
    for (UINT i = 0; i < count && (i + 1) * width <= v->word_count; ++i)
        for (UINT j = 0; j < 4; ++j) {
            const DWORD bits = j < width ? kit_d3dx_converted(file_.words[v->words + i * width + j], v->desc.Type, D3DXPT_FLOAT) : 0;
            memcpy(&vectors[i].x + j, &bits, 4);
        }
    return D3D_OK;
}

HRESULT KitEffect::set_matrices(D3DXHANDLE h, const D3DXMATRIX *m, const D3DXMATRIX **list, UINT count, bool array, bool turned)
{
    const Value *v = numbers(h);
    if (!v || (!m && !list) || v->desc.Class < D3DXPC_MATRIX_ROWS || (array && !v->desc.Elements)) return D3DERR_INVALIDCALL;
    const Change change(*this, *v);
    const UINT rows = v->desc.Rows, columns = v->desc.Columns;
    for (UINT i = 0; i < count && (i + 1) * rows * columns <= v->word_count; ++i) {
        const D3DXMATRIX *one = list ? list[i] : m + i;
        if (!one) return D3DERR_INVALIDCALL;
        DWORD *to = &file_.words[v->words + i * rows * columns];
        for (UINT r = 0; r < rows; ++r)
            for (UINT c = 0; c < columns; ++c) *to++ = kit_d3dx_converted(bits_of(turned ? &one->m[c][r] : &one->m[r][c]), D3DXPT_FLOAT, v->desc.Type);
    }
    return D3D_OK;
}

HRESULT KitEffect::get_matrices(D3DXHANDLE h, D3DXMATRIX *m, D3DXMATRIX **list, UINT count, bool array, bool turned) const
{
    const Value *v = numbers(h);
    if (!v || (!m && !list) || v->desc.Class < D3DXPC_MATRIX_ROWS || (array && !v->desc.Elements)) return D3DERR_INVALIDCALL;
    const UINT rows = v->desc.Rows, columns = v->desc.Columns;
    for (UINT i = 0; i < count && (i + 1) * rows * columns <= v->word_count; ++i) {
        D3DXMATRIX *one = list ? list[i] : m + i;
        if (!one) return D3DERR_INVALIDCALL;
        memset(one, 0, sizeof *one);
        const DWORD *from = &file_.words[v->words + i * rows * columns];
        for (UINT r = 0; r < rows; ++r)
            for (UINT c = 0; c < columns; ++c) {
                const DWORD bits = kit_d3dx_converted(*from++, v->desc.Type, D3DXPT_FLOAT);
                memcpy(turned ? &one->m[c][r] : &one->m[r][c], &bits, 4);
            }
    }
    return D3D_OK;
}

/* -- Texts, textures and shaders ------------------------------------------------------------------------------------- */

const KitEffect::Value *KitEffect::object_of(D3DXHANDLE handle, D3DXPARAMETER_TYPE first, D3DXPARAMETER_TYPE last) const
{
    const Value *v = value_of(handle);
    if (v) v = plain(v);
    return v && holds(v->desc, first, last) && v->word_count ? v : nullptr;
}

HRESULT KitEffect::set_text(const Value &v, LPCSTR text)
{
    const Change change(*this, v);
    Object &object = objects_[file_.words[v.words]];
    std::shared_ptr<KitD3dxBlock> copy;
    if (text) {
        copy = std::make_shared<KitD3dxBlock>(strlen(text) + 1);
        if (!copy->data()) return E_OUTOFMEMORY;
        memcpy(copy->data(), text, strlen(text) + 1);
    }
    object.text = std::move(copy), object.set = true;
    return D3D_OK;
}

LPCSTR KitEffect::text_of(const Value &v) const
{
    const DWORD which = file_.words[v.words];
    const Object &o = objects_[which];
    if (o.set) return o.text ? reinterpret_cast<LPCSTR>(o.text->data()) : nullptr;
    return file_.objects[which].bytes ? reinterpret_cast<LPCSTR>(file_.objects[which].data) : nullptr;
}

void KitEffect::set_object(const Value &v, IUnknown *to)
{
    const Change change(*this, v);
    Object &object = objects_[file_.words[v.words]];
    object.object.keep(to), object.set = true;
}

HRESULT KitEffect::shader_object(const Value &v, IUnknown **out)
{
    const DWORD which = file_.words[v.words];
    const Object &o = objects_[which];
    *out = o.object.get();
    if (o.set || !file_.objects[which].bytes) return D3D_OK;
    const auto found = programs_.find(file_.objects[which].data);
    *out = found != programs_.end() ? made_shader(*found->second) : nullptr;
    return *out ? D3D_OK : D3DERR_INVALIDCALL;
}

template <class Shader> HRESULT KitEffect::shader(D3DXHANDLE h, D3DXPARAMETER_TYPE type, Shader **out)
{
    if (out) *out = nullptr;
    const Value *v = object_of(h, type, type);
    if (!v || !out) return D3DERR_INVALIDCALL;
    IUnknown *made = nullptr;
    const HRESULT hr = shader_object(*v, &made);
    if (FAILED(hr) || !made) return hr;
    made->AddRef();
    *out = static_cast<Shader *>(made);
    return D3D_OK;
}

HRESULT KitEffect::GetPixelShader(D3DXHANDLE h, LPDIRECT3DPIXELSHADER9 *out) { return shader(h, D3DXPT_PIXELSHADER, out); }
HRESULT KitEffect::GetVertexShader(D3DXHANDLE h, LPDIRECT3DVERTEXSHADER9 *out) { return shader(h, D3DXPT_VERTEXSHADER, out); }

HRESULT KitEffect::SetString(D3DXHANDLE h, LPCSTR text)
{
    const Value *v = object_of(h, D3DXPT_STRING, D3DXPT_STRING);
    return v ? set_text(*v, text) : D3DERR_INVALIDCALL;
}

HRESULT KitEffect::GetString(D3DXHANDLE h, LPCSTR *text)
{
    const Value *v = object_of(h, D3DXPT_STRING, D3DXPT_STRING);
    if (!v || !text) return D3DERR_INVALIDCALL;
    *text = text_of(*v);
    return D3D_OK;
}

HRESULT KitEffect::SetTexture(D3DXHANDLE h, LPDIRECT3DBASETEXTURE9 texture)
{
    const Value *v = object_of(h, D3DXPT_TEXTURE, D3DXPT_TEXTURECUBE);
    if (!v) return D3DERR_INVALIDCALL;
    set_object(*v, texture);
    return D3D_OK;
}

HRESULT KitEffect::GetTexture(D3DXHANDLE h, LPDIRECT3DBASETEXTURE9 *texture)
{
    const Value *v = object_of(h, D3DXPT_TEXTURE, D3DXPT_TEXTURECUBE);
    if (!v || !texture) return D3DERR_INVALIDCALL;
    *texture = static_cast<LPDIRECT3DBASETEXTURE9>(objects_[file_.words[v->words]].object.get());
    if (*texture) (*texture)->AddRef();
    return D3D_OK;
}

/* -- Any value ------------------------------------------------------------------------------------------------------- */

HRESULT KitEffect::copy_out(const Value &v, BYTE *&to)
{
    const D3DXPARAMETER_DESC &d = v.desc;
    const size_t first = d.Elements ? v.first_element : v.first_member;
    const UINT parts = d.Elements ? d.Elements : d.StructMembers;
    if (d.Class <= D3DXPC_MATRIX_COLUMNS) {
        for (UINT i = 0; i < v.word_count; ++i, to += 4) memcpy(to, &file_.words[v.words + i], 4);
    } else if (d.Elements || d.Class == D3DXPC_STRUCT) {
        for (UINT i = 0; i < parts; ++i) {
            const HRESULT hr = copy_out(file_.values[first + i], to);
            if (FAILED(hr)) return hr;
        }
    } else {
        const void *pointer = nullptr;
        if (holds(d, D3DXPT_STRING, D3DXPT_STRING)) pointer = text_of(v);
        else if (holds(d, D3DXPT_TEXTURE, D3DXPT_TEXTURECUBE) || holds(d, D3DXPT_PIXELSHADER, D3DXPT_VERTEXSHADER)) {
            IUnknown *object = objects_[file_.words[v.words]].object.get();
            if (d.Type >= D3DXPT_PIXELSHADER) {
                const HRESULT hr = shader_object(v, &object);
                if (FAILED(hr)) return hr;
            }
            if (object) object->AddRef(); /* as GetTexture gives it */
            pointer = object;
        } else return D3DERR_INVALIDCALL;
        memcpy(to, &pointer, sizeof pointer), to += sizeof pointer;
    }
    return D3D_OK;
}

HRESULT KitEffect::copy_in(const Value &v, const BYTE *&from)
{
    const D3DXPARAMETER_DESC &d = v.desc;
    const size_t first = d.Elements ? v.first_element : v.first_member;
    const UINT parts = d.Elements ? d.Elements : d.StructMembers;
    if (d.Class <= D3DXPC_MATRIX_COLUMNS) {
        for (UINT i = 0; i < v.word_count; ++i, from += 4) file_.words[v.words + i] = kit_d3dx_converted(bits_of(from), d.Type, d.Type);
    } else if (d.Elements || d.Class == D3DXPC_STRUCT) {
        for (UINT i = 0; i < parts; ++i) {
            const HRESULT hr = copy_in(file_.values[first + i], from);
            if (FAILED(hr)) return hr;
        }
    } else {
        void *pointer = nullptr;
        memcpy(&pointer, from, sizeof pointer), from += sizeof pointer;
        if (holds(d, D3DXPT_STRING, D3DXPT_STRING)) return set_text(v, static_cast<LPCSTR>(pointer));
        if (!holds(d, D3DXPT_TEXTURE, D3DXPT_TEXTURECUBE) && !holds(d, D3DXPT_PIXELSHADER, D3DXPT_VERTEXSHADER)) return D3DERR_INVALIDCALL;
        set_object(v, static_cast<IUnknown *>(pointer));
    }
    return D3D_OK;
}

HRESULT KitEffect::GetValue(D3DXHANDLE h, LPVOID data, UINT bytes)
{
    const Value *v = value_of(h);
    if (!v || !data || bytes < v->desc.Bytes) return D3DERR_INVALIDCALL; /* D3DX_DEFAULT is the largest number */
    BYTE *to = static_cast<BYTE *>(data);
    return copy_out(*v, to);
}

HRESULT KitEffect::SetValue(D3DXHANDLE h, LPCVOID data, UINT bytes)
{
    const Value *v = value_of(h);
    if (!v || !data || bytes < v->desc.Bytes) return D3DERR_INVALIDCALL;
    const Change change(*this, *v);
    const BYTE *from = static_cast<const BYTE *>(data);
    return copy_in(*v, from);
}

/* -- As registers ---------------------------------------------------------------------------------------------------- */

/* The numbers of a value in the order of a shader's registers: four to a register, a matrix column by column. */
static void in_registers(const KitEffectFile &file, const KitEffectFile::Value &v, std::vector<size_t> &places)
{
    const D3DXPARAMETER_DESC &d = v.desc;
    if (d.Elements || d.Class == D3DXPC_STRUCT) {
        const size_t first = d.Elements ? v.first_element : v.first_member;
        for (UINT i = 0; i < (d.Elements ? d.Elements : d.StructMembers); ++i) in_registers(file, file.values[first + i], places);
        return;
    }
    if (d.Class == D3DXPC_OBJECT) return;
    const bool matrix = d.Class >= D3DXPC_MATRIX_ROWS;
    const UINT lines = matrix ? d.Columns : d.Rows, width = matrix ? d.Rows : d.Columns;
    for (UINT line = 0; line < lines; ++line)
        for (UINT i = 0; i < 4; ++i) places.push_back(i >= width ? size_t(KitEffectFile::NONE) : v.words + (matrix ? i * d.Columns + line : line * d.Columns + i));
}

HRESULT KitEffect::SetRawValue(D3DXHANDLE h, LPCVOID data, UINT offset, UINT bytes)
{
    const Value *v = value_of(h);
    if (!v || !data || offset % 4 || bytes % 4 || v->desc.Class == D3DXPC_OBJECT) return D3DERR_INVALIDCALL;
    std::vector<size_t> places;
    in_registers(file_, *v, places);
    if (offset / 4 > places.size() || bytes / 4 > places.size() - offset / 4) return D3DERR_INVALIDCALL;
    const Change change(*this, *v);
    for (UINT i = 0; i < bytes / 4; ++i) {
        const size_t place = places[offset / 4 + i];
        if (place != KitEffectFile::NONE) file_.words[place] = bits_of(static_cast<const BYTE *>(data) + size_t(i) * 4);
    }
    return D3D_OK;
}

HRESULT KitEffect::SetArrayRange(D3DXHANDLE h, UINT start, UINT stop)
{
    const Value *v = value_of(h);
    const size_t place = v ? size_t(v - file_.values.data()) : file_.values.size();
    if (!v || !v->desc.Elements || place >= file_.parameters || start > stop || stop > v->desc.Elements) return D3DERR_INVALIDCALL;
    const Change change(*this, *v);
    spans_[place].start = start, spans_[place].stop = stop;
    return D3D_OK;
}
