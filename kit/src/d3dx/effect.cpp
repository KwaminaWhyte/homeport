/* ID3DXEffect: making one from a compiled file, and what its parameters, techniques and passes are called. Written for the kit
 * from Microsoft's D3DX reference. */
#include "effect.h"
#include "effect_text.h"

#include <cstdio>
#include <cstring>
#include <new>

extern "C" {
extern const GUID IID_ID3DXEffectPool = {0x9537ab04, 0x3250, 0x412e, {0x82, 0x13, 0xfc, 0xd2, 0xf8, 0x67, 0x79, 0x33}};
extern const GUID IID_ID3DXBaseEffect = {0x017c18ac, 0x103f, 0x4417, {0x8c, 0x51, 0x6b, 0xf6, 0xef, 0x1e, 0x56, 0xbe}};
extern const GUID IID_ID3DXEffectStateManager = {0x79aab587, 0x6dbc, 0x4fa7, {0x82, 0xde, 0x37, 0xfa, 0x17, 0x81, 0xc5, 0xce}};
extern const GUID IID_ID3DXEffect = {0xf6ceb4b3, 0x4e4c, 0x40dd, {0xb8, 0x83, 0x8d, 0x8d, 0xe5, 0xea, 0x0c, 0xd5}};
}

ID3DXEffectStateManager *(*kit_d3dx_manager)(ID3DXEffectStateManager *);

/* -- The object ------------------------------------------------------------------------------------------------------ */

HRESULT KitEffect::fill(const void *data, size_t bytes, ID3DXEffectPool *pool)
{
    HRESULT hr = file_.read(data, bytes);
    if (FAILED(hr)) return hr;
    const size_t handles = file_.values.size() + file_.techniques.size() + file_.passes.size();
    static const char CREATOR[] = "Porting kit";
    handles_ = std::make_unique<KitD3dxBlock>(handles + 1 + sizeof CREATOR);
    if (!handles_->data()) return E_OUTOFMEMORY;
    memset(handles_->data(), 0, handles + 1);
    creator_ = reinterpret_cast<LPCSTR>(memcpy(handles_->data() + handles + 1, CREATOR, sizeof CREATOR));
    objects_ = std::vector<Object>(file_.objects.size());
    top_.assign(file_.values.size(), KitEffectFile::NONE);
    std::vector<size_t> parts;
    for (size_t i = 0; i < file_.parameters; ++i) {
        for (parts.assign(1, i); !parts.empty();) {
            const size_t one = parts.back();
            const Value &v = file_.values[one];
            parts.pop_back(), top_[one] = i;
            for (UINT j = 0; j < v.desc.Elements; ++j) parts.push_back(v.first_element + j);
            for (UINT j = 0; !v.desc.Elements && j < v.desc.StructMembers; ++j) parts.push_back(v.first_member + j);
        }
    }
    stamps_.assign(file_.parameters, now_), spans_.resize(file_.parameters);
    hr = prepare_drawing();
    if (SUCCEEDED(hr)) join(pool);
    return hr;
}

KitEffect::~KitEffect()
{
    leave(), SetStateManager(nullptr), blocks_.clear(), before_.clear(), parameter_blocks_.clear(), objects_.clear(), programs_.clear();
    device_->Release();
}

HRESULT KitEffect::QueryInterface(REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = nullptr;
    if (memcmp(&iid, &IID_IUnknown, sizeof iid) && memcmp(&iid, &IID_ID3DXBaseEffect, sizeof iid) && memcmp(&iid, &IID_ID3DXEffect, sizeof iid)) return E_NOINTERFACE;
    *out = static_cast<ID3DXEffect *>(this);
    ++references_;
    return S_OK;
}

ULONG KitEffect::Release()
{
    const ULONG left = --references_;
    if (!left) delete this;
    return left;
}

HRESULT KitEffect::GetDevice(LPDIRECT3DDEVICE9 *device)
{
    if (!device) return D3DERR_INVALIDCALL;
    device_->AddRef();
    *device = device_;
    return D3D_OK;
}

/* -- Finding --------------------------------------------------------------------------------------------------------- */

size_t KitEffect::place_of(D3DXHANDLE handle) const
{
    const size_t place = size_t(reinterpret_cast<uintptr_t>(handle) - reinterpret_cast<uintptr_t>(handles_->data()));
    return handle && place < file_.values.size() + file_.techniques.size() + file_.passes.size() ? place : size_t(KitEffectFile::NONE);
}

const KitEffect::Value *KitEffect::value_of(D3DXHANDLE handle) const
{
    if (!handle) return nullptr;
    const size_t place = place_of(handle);
    if (place == KitEffectFile::NONE) return named(nullptr, handle);
    return place < file_.values.size() ? &file_.values[place] : nullptr;
}

const KitEffect::Value *KitEffect::element(const Value *v, UINT index) const
{
    return index < v->desc.Elements ? &file_.values[v->first_element + index] : nullptr;
}

/* "name", "name[2]", "name.member" and longer ones; "name@note" is an annotation. */
const KitEffect::Value *KitEffect::named(const Value *parent, LPCSTR name) const
{
    const size_t first = parent ? parent->first_member : 0, count = parent ? parent->desc.StructMembers : file_.parameters;
    const size_t length = strcspn(name, ".[@");
    if (!length) return nullptr;
    for (size_t i = first; i < first + count; ++i) {
        const Value *found = &file_.values[i];
        if (!found->desc.Name || strncmp(found->desc.Name, name, length) || found->desc.Name[length]) continue;
        for (LPCSTR rest = name + length; found;) {
            if (!*rest) return found;
            if (*rest == '.') return named(found, rest + 1);
            if (*rest == '@') {
                for (size_t j = found->first_annotation; j < found->first_annotation + found->desc.Annotations; ++j)
                    if (file_.values[j].desc.Name && !strcmp(file_.values[j].desc.Name, rest + 1)) return &file_.values[j];
                return nullptr;
            }
            if (*rest != '[') return nullptr;
            UINT index = 0;
            LPCSTR digit = ++rest;
            for (; *rest >= '0' && *rest <= '9' && index < KitEffectFile::TOO_MANY; ++rest) index = index * 10 + UINT(*rest - '0');
            if (rest == digit || *rest++ != ']') return nullptr;
            found = element(found, index);
        }
        return nullptr;
    }
    return nullptr;
}

const KitEffect::Group *KitEffect::technique_of(D3DXHANDLE handle) const
{
    if (!handle) return nullptr;
    const size_t place = place_of(handle);
    if (place != KitEffectFile::NONE) return place >= file_.values.size() && place - file_.values.size() < file_.techniques.size() ? &file_.techniques[place - file_.values.size()] : nullptr;
    for (const Group &t : file_.techniques) if (t.name && !strcmp(t.name, handle)) return &t;
    return nullptr;
}

const KitEffect::Group *KitEffect::pass_of(D3DXHANDLE handle) const /* a pass has no name of its own outside its technique */
{
    const size_t place = place_of(handle), first = file_.values.size() + file_.techniques.size();
    return place != KitEffectFile::NONE && place >= first ? &file_.passes[place - first] : nullptr;
}

D3DXHANDLE KitEffect::GetParameter(D3DXHANDLE parent, UINT index)
{
    if (!parent) return index < file_.parameters ? handle_of(index) : nullptr;
    const Value *v = value_of(parent);
    return v && index < v->desc.StructMembers ? handle_of(v->first_member + index) : nullptr;
}

D3DXHANDLE KitEffect::GetParameterByName(D3DXHANDLE parent, LPCSTR name)
{
    const Value *v = value_of(parent);
    return name && (v || !parent) ? value_handle(named(v, name)) : nullptr;
}

D3DXHANDLE KitEffect::GetParameterBySemantic(D3DXHANDLE parent, LPCSTR semantic)
{
    const Value *v = value_of(parent);
    if (!semantic || (parent && !v)) return nullptr;
    const size_t first = v ? v->first_member : 0, count = v ? v->desc.StructMembers : file_.parameters;
    for (size_t i = first; i < first + count; ++i)
        if (file_.values[i].desc.Semantic && !_stricmp(file_.values[i].desc.Semantic, semantic)) return handle_of(i);
    return nullptr;
}

D3DXHANDLE KitEffect::GetParameterElement(D3DXHANDLE parent, UINT index)
{
    const Value *v = value_of(parent);
    return v ? value_handle(element(v, index)) : nullptr;
}

D3DXHANDLE KitEffect::GetTechnique(UINT index) { return index < file_.techniques.size() ? technique_handle(index) : nullptr; }

D3DXHANDLE KitEffect::GetTechniqueByName(LPCSTR name)
{
    const Group *t = name && place_of(name) == KitEffectFile::NONE ? technique_of(name) : nullptr;
    return t ? technique_handle(size_t(t - file_.techniques.data())) : nullptr;
}

D3DXHANDLE KitEffect::GetPass(D3DXHANDLE technique, UINT index)
{
    const Group *t = technique_of(technique);
    return t && index < t->count ? pass_handle(t->first + index) : nullptr;
}

D3DXHANDLE KitEffect::GetPassByName(D3DXHANDLE technique, LPCSTR name)
{
    const Group *t = technique_of(technique);
    if (!t || !name) return nullptr;
    for (size_t i = t->first; i < t->first + t->count; ++i) if (file_.passes[i].name && !strcmp(file_.passes[i].name, name)) return pass_handle(i);
    return nullptr;
}

bool KitEffect::noted(D3DXHANDLE object, size_t &first, UINT &many) const
{
    const Group *g = pass_of(object);
    const Value *v = g ? nullptr : value_of(object);
    if (!g && !v) g = technique_of(object);
    if (!g && !v) return false;
    first = g ? g->first_annotation : v->first_annotation, many = g ? g->annotations : v->desc.Annotations;
    return true;
}

D3DXHANDLE KitEffect::GetAnnotation(D3DXHANDLE object, UINT index)
{
    size_t first = 0;
    UINT many = 0;
    return noted(object, first, many) && index < many ? handle_of(first + index) : nullptr;
}

D3DXHANDLE KitEffect::GetAnnotationByName(D3DXHANDLE object, LPCSTR name)
{
    size_t first = 0;
    UINT many = 0;
    if (!name || !noted(object, first, many)) return nullptr;
    for (size_t i = first; i < first + many; ++i) if (file_.values[i].desc.Name && !strcmp(file_.values[i].desc.Name, name)) return handle_of(i);
    return nullptr;
}

/* -- Describing ------------------------------------------------------------------------------------------------------ */

HRESULT KitEffect::GetDesc(D3DXEFFECT_DESC *desc)
{
    if (!desc) return D3DERR_INVALIDCALL;
    *desc = {creator_, file_.parameters, UINT(file_.techniques.size()), 0};
    return D3D_OK;
}

HRESULT KitEffect::GetParameterDesc(D3DXHANDLE parameter, D3DXPARAMETER_DESC *desc)
{
    const Value *v = value_of(parameter);
    if (!v || !desc) return D3DERR_INVALIDCALL;
    *desc = v->desc;
    return D3D_OK;
}

HRESULT KitEffect::GetTechniqueDesc(D3DXHANDLE technique, D3DXTECHNIQUE_DESC *desc)
{
    const Group *t = technique_of(technique);
    if (!t || !desc) return D3DERR_INVALIDCALL;
    *desc = {t->name, t->count, t->annotations};
    return D3D_OK;
}

/* The code that a pass sets as its vertex or pixel shader: its own, or that of a parameter. */
const BYTE *KitEffect::shader_code(const Group &pass, DWORD operation) const
{
    for (size_t i = pass.first; i < pass.first + pass.count; ++i) {
        const KitEffectFile::Setting &s = file_.settings[i];
        if (s.operation != operation) continue;
        if (s.from == KitEffectFile::From::CODE) return s.bytes ? s.data : nullptr;
        const Value *v = s.from == KitEffectFile::From::VALUE ? &file_.values[s.value] : nullptr;
        if (s.from == KitEffectFile::From::NAME) v = named(nullptr, reinterpret_cast<LPCSTR>(s.data));
        if (v) v = plain(v);
        if (!v || v->desc.Class != D3DXPC_OBJECT || !v->word_count) return nullptr;
        const KitEffectFile::Data &d = file_.objects[file_.words[v->words]];
        return d.bytes ? d.data : nullptr;
    }
    return nullptr;
}

HRESULT KitEffect::GetPassDesc(D3DXHANDLE pass, D3DXPASS_DESC *desc)
{
    const Group *p = pass_of(pass);
    if (!p || !desc) return D3DERR_INVALIDCALL;
    *desc = {p->name, p->annotations, nullptr, nullptr};
    if (flags_ & D3DXFX_NOT_CLONEABLE) return D3D_OK;
    desc->pVertexShaderFunction = reinterpret_cast<const DWORD *>(shader_code(*p, VERTEX_SHADER));
    desc->pPixelShaderFunction = reinterpret_cast<const DWORD *>(shader_code(*p, PIXEL_SHADER));
    return D3D_OK;
}

/* -- Creating -------------------------------------------------------------------------------------------------------- */

namespace {

HRESULT complain(HRESULT hr, const char *text, LPD3DXBUFFER *errors)
{
    std::fprintf(stderr, "D3DX9: %s\n", text);
    if (errors) kit_d3dx_buffer(text, strlen(text) + 1, errors);
    return hr;
}

} // namespace

bool (*kit_d3dx_effect_text)(const char *, size_t, const D3DXMACRO *, LPD3DXINCLUDE, const char *, std::vector<uint32_t> &, std::string &) = nullptr;

namespace {

HRESULT create(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT bytes, const char *folder, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
               LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    std::vector<uint32_t> compiled;
    DWORD first = 0;
    memcpy(&first, data, bytes < 4 ? bytes : 4);
    if (first >> 16 != 0xfeff && first >> 16 != 0xfffe && first >> 16 != 0xffff) {
        std::string error;
        if (!kit_d3dx_effect_text) return complain(E_NOTIMPL, "effects as text are not implemented by the porting kit for native games; compiled ones are", errors);
        if (!kit_d3dx_effect_text(static_cast<const char *>(data), bytes, defines, include, folder, compiled, error)) return complain(D3DXERR_INVALIDDATA, error.c_str(), errors);
        data = compiled.data(), bytes = UINT(compiled.size() * 4);
    }
    if (!effect) return D3D_OK;
    KitEffect *made = new (std::nothrow) KitEffect(device, flags);
    if (!made) return E_OUTOFMEMORY;
    const HRESULT hr = made->fill(data, bytes, pool);
    if (FAILED(hr)) return made->Release(), hr;
    *effect = made;
    return D3D_OK;
}

HRESULT create(HANDLE file, std::string folder, LPDIRECT3DDEVICE9 device, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
               LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    if (!file || file == INVALID_HANDLE_VALUE) return D3DXERR_INVALIDDATA;
    std::vector<BYTE> bytes;
    const DWORD size = GetFileSize(file, nullptr);
    DWORD done = 0;
    bool good = size != INVALID_FILE_SIZE && size < 0x10000000;
    if (good) bytes.resize(size), good = !size || (ReadFile(file, bytes.data(), size, &done, nullptr) && done == size);
    CloseHandle(file);
    if (!good) return D3DXERR_INVALIDDATA;
    if (!size) return D3DERR_INVALIDCALL;
    const size_t slash = folder.find_last_of("\\/");
    folder.resize(slash == std::string::npos ? 0 : slash + 1);
    return create(device, bytes.data(), size, folder.c_str(), defines, include, flags, pool, effect, errors);
}

} // namespace

HRESULT WINAPI D3DXCreateEffectEx(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT bytes, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR, DWORD flags,
                                  LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    if (errors) *errors = nullptr;
    if (effect) *effect = nullptr;
    if (!device || !data || !bytes) return D3DERR_INVALIDCALL;
    return create(device, data, bytes, "", defines, include, flags, pool, effect, errors);
}

HRESULT WINAPI D3DXCreateEffect(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT bytes, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    return D3DXCreateEffectEx(device, data, bytes, defines, include, nullptr, flags, pool, effect, errors);
}

HRESULT WINAPI D3DXCreateEffectFromFileExA(LPDIRECT3DDEVICE9 device, LPCSTR file, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR, DWORD flags,
                                           LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    if (errors) *errors = nullptr;
    if (effect) *effect = nullptr;
    if (!device || !file) return D3DERR_INVALIDCALL;
    return create(CreateFileA(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr), file, device, defines, include, flags, pool, effect, errors);
}

HRESULT WINAPI D3DXCreateEffectFromFileExW(LPDIRECT3DDEVICE9 device, LPCWSTR file, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR, DWORD flags,
                                           LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    if (errors) *errors = nullptr;
    if (effect) *effect = nullptr;
    if (!device || !file) return D3DERR_INVALIDCALL;
    char narrow[1024] = "";
    WideCharToMultiByte(CP_ACP, 0, file, -1, narrow, sizeof narrow, nullptr, nullptr);
    return create(CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr), narrow, device, defines, include, flags, pool, effect, errors);
}

HRESULT WINAPI D3DXCreateEffectFromFileA(LPDIRECT3DDEVICE9 device, LPCSTR file, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                         LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    return D3DXCreateEffectFromFileExA(device, file, defines, include, nullptr, flags, pool, effect, errors);
}

HRESULT WINAPI D3DXCreateEffectFromFileW(LPDIRECT3DDEVICE9 device, LPCWSTR file, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                         LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    return D3DXCreateEffectFromFileExW(device, file, defines, include, nullptr, flags, pool, effect, errors);
}

namespace {

HRESULT create(HMODULE module, HRSRC found, LPDIRECT3DDEVICE9 device, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags, LPD3DXEFFECTPOOL pool,
               LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    const HGLOBAL loaded = found ? LoadResource(module, found) : nullptr;
    const void *data = loaded ? LockResource(loaded) : nullptr;
    const DWORD bytes = data ? SizeofResource(module, found) : 0;
    return bytes ? create(device, data, bytes, "", defines, include, flags, pool, effect, errors) : D3DXERR_INVALIDDATA;
}

} // namespace

#define KIT_RC_DATA 10

HRESULT WINAPI D3DXCreateEffectFromResourceExA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR, DWORD flags,
                                               LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    if (errors) *errors = nullptr;
    if (effect) *effect = nullptr;
    if (!device || !name) return D3DERR_INVALIDCALL;
    return create(module, FindResourceA(module, name, MAKEINTRESOURCEA(KIT_RC_DATA)), device, defines, include, flags, pool, effect, errors);
}

HRESULT WINAPI D3DXCreateEffectFromResourceExW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, const D3DXMACRO *defines, LPD3DXINCLUDE include, LPCSTR, DWORD flags,
                                               LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    if (errors) *errors = nullptr;
    if (effect) *effect = nullptr;
    if (!device || !name) return D3DERR_INVALIDCALL;
    return create(module, FindResourceW(module, name, MAKEINTRESOURCEW(KIT_RC_DATA)), device, defines, include, flags, pool, effect, errors);
}

HRESULT WINAPI D3DXCreateEffectFromResourceA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                             LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    return D3DXCreateEffectFromResourceExA(device, module, name, defines, include, nullptr, flags, pool, effect, errors);
}

HRESULT WINAPI D3DXCreateEffectFromResourceW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, const D3DXMACRO *defines, LPD3DXINCLUDE include, DWORD flags,
                                             LPD3DXEFFECTPOOL pool, LPD3DXEFFECT *effect, LPD3DXBUFFER *errors)
{
    return D3DXCreateEffectFromResourceExW(device, module, name, defines, include, nullptr, flags, pool, effect, errors);
}
