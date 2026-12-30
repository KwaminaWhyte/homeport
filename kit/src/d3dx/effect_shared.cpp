/* ID3DXEffect: what follows a change of a value. Written for the kit from Microsoft's D3DX reference. Pools: a parameter marked
 * shared has one value in all effects of a pool. Parameter blocks: the values that a program sets between BeginParameterBlock and
 * EndParameterBlock are kept, and set when the block is applied. And copies of an effect. */
#include "effect.h"

#include <algorithm>
#include <cstring>
#include <new>

class KitEffectPool final : public ID3DXEffectPool {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (memcmp(&iid, &IID_IUnknown, sizeof iid) && memcmp(&iid, &IID_ID3DXEffectPool, sizeof iid)) return E_NOINTERFACE;
        *out = static_cast<ID3DXEffectPool *>(this);
        ++references_;
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    std::vector<KitEffect *> effects; /* they leave when they end */

private:
    ~KitEffectPool() = default;
    ULONG references_ = 1;
};

HRESULT WINAPI D3DXCreateEffectPool(LPD3DXEFFECTPOOL *pool)
{
    if (!pool) return D3DERR_INVALIDCALL;
    *pool = new (std::nothrow) KitEffectPool;
    return *pool ? D3D_OK : E_OUTOFMEMORY;
}

/* -- Pools -------------------------------------------------------------------------------------------------------------- */

HRESULT KitEffect::GetPool(LPD3DXEFFECTPOOL *pool)
{
    if (!pool) return D3DERR_INVALIDCALL;
    if ((*pool = pool_)) pool_->AddRef();
    return D3D_OK;
}

static bool same_kind(const KitEffectFile::Value &a, const KitEffectFile::Value &b)
{
    return a.desc.Class == b.desc.Class && a.desc.Type == b.desc.Type && a.desc.Rows == b.desc.Rows && a.desc.Columns == b.desc.Columns && a.desc.Elements == b.desc.Elements
        && a.desc.StructMembers == b.desc.StructMembers && a.word_count == b.word_count;
}

/* The same shared parameter in another effect of the pool. */
const KitEffect::Value *KitEffect::twin(const Value &v) const
{
    if (!v.desc.Name) return nullptr;
    for (size_t i = 0; i < file_.parameters; ++i) {
        const Value &other = file_.values[i];
        if (other.desc.Flags & D3DX_PARAMETER_SHARED && other.desc.Name && !strcmp(other.desc.Name, v.desc.Name) && same_kind(v, other)) return &other;
    }
    return nullptr;
}

void KitEffect::join(ID3DXEffectPool *pool)
{
    if (!pool) return;
    pool_ = static_cast<KitEffectPool *>(pool), pool_->AddRef();
    for (size_t i = 0; i < file_.parameters; ++i) {
        const Value &v = file_.values[i];
        if (!(v.desc.Flags & D3DX_PARAMETER_SHARED)) continue;
        for (const KitEffect *other : pool_->effects) {
            const Value *from = other->twin(v);
            if (!from) continue;
            copy_from(*other, *from, v);
            break;
        }
    }
    pool_->effects.push_back(this);
}

void KitEffect::leave()
{
    if (!pool_) return;
    pool_->effects.erase(std::remove(pool_->effects.begin(), pool_->effects.end(), this), pool_->effects.end());
    pool_->Release(), pool_ = nullptr;
}

template <class Visit> void KitEffect::each_object(const Value &v, Visit visit) const
{
    if (v.desc.Elements || v.desc.Class == D3DXPC_STRUCT) {
        const size_t first = v.desc.Elements ? v.first_element : v.first_member;
        for (UINT i = 0; i < (v.desc.Elements ? v.desc.Elements : v.desc.StructMembers); ++i) each_object(file_.values[first + i], visit);
    } else if (v.desc.Class == D3DXPC_OBJECT && v.word_count) visit(file_.words[v.words]);
}

KitEffect::Saved KitEffect::save(const Value &v) const
{
    Saved s;
    s.value = size_t(&v - file_.values.data());
    s.words.assign(file_.words.begin() + ptrdiff_t(v.words), file_.words.begin() + ptrdiff_t(v.words + v.word_count));
    each_object(v, [&](DWORD which) { s.objects.push_back(objects_[which]); });
    return s;
}

void KitEffect::give_back(const Value &v, const Saved &s)
{
    size_t next = 0;
    if (s.objects.empty()) std::copy(s.words.begin(), s.words.end(), file_.words.begin() + ptrdiff_t(v.words));
    else {
        const DWORD *from = s.words.data();
        give_back_numbers(v, from);
    }
    each_object(v, [&](DWORD which) { if (next < s.objects.size()) objects_[which] = s.objects[next++]; });
}

/* The words of an object name its place, which stays; the numbers beside it in a structure are values. */
void KitEffect::give_back_numbers(const Value &v, const DWORD *&from)
{
    if (v.desc.Elements || v.desc.Class == D3DXPC_STRUCT) {
        const size_t first = v.desc.Elements ? v.first_element : v.first_member;
        for (UINT i = 0; i < (v.desc.Elements ? v.desc.Elements : v.desc.StructMembers); ++i) give_back_numbers(file_.values[first + i], from);
        return;
    }
    if (v.desc.Class != D3DXPC_OBJECT) std::copy(from, from + v.word_count, file_.words.begin() + ptrdiff_t(v.words));
    from += v.word_count;
}

void KitEffect::copy_from(const KitEffect &other, const Value &from, const Value &to)
{
    give_back(to, other.save(from));
    const size_t top = top_[size_t(&to - file_.values.data())];
    if (top != KitEffectFile::NONE) stamps_[top] = ++now_;
}

/* -- Before and after a change ------------------------------------------------------------------------------------------- */

KitEffect::Change::Change(KitEffect &of, const Value &v) : effect(of), value(v)
{
    const size_t place = size_t(&v - of.file_.values.data());
    if (!of.recording_ || of.top_[place] == KitEffectFile::NONE) return;
    for (const Saved &s : of.before_) if (s.value == place) return;
    of.before_.push_back(of.save(v));
}

KitEffect::Change::~Change()
{
    const size_t top = effect.top_[size_t(&value - effect.file_.values.data())];
    if (top == KitEffectFile::NONE || effect.recording_) return;
    effect.stamps_[top] = ++effect.now_;
    const Value &whole = effect.file_.values[top];
    if (!effect.pool_ || !(whole.desc.Flags & D3DX_PARAMETER_SHARED)) return;
    for (KitEffect *other : effect.pool_->effects) {
        const Value *to = other == &effect ? nullptr : other->twin(whole);
        if (to) other->copy_from(effect, whole, *to);
    }
}

/* -- Parameter blocks ---------------------------------------------------------------------------------------------------- */

HRESULT KitEffect::BeginParameterBlock()
{
    if (recording_) return D3DERR_INVALIDCALL;
    recording_ = true, before_.clear();
    return D3D_OK;
}

D3DXHANDLE KitEffect::EndParameterBlock()
{
    if (!recording_) return nullptr;
    auto block = std::make_unique<Block>();
    if (!block->handle.data()) return nullptr;
    *block->handle.data() = 0;
    for (const Saved &s : before_) block->values.push_back(save(file_.values[s.value]));
    for (size_t i = before_.size(); i--;) give_back(file_.values[before_[i].value], before_[i]); /* the last first: one may be a part of another */
    recording_ = false, before_.clear();
    parameter_blocks_.push_back(std::move(block));
    return reinterpret_cast<D3DXHANDLE>(parameter_blocks_.back()->handle.data());
}

std::vector<std::unique_ptr<KitEffect::Block>>::iterator KitEffect::block_of(D3DXHANDLE handle)
{
    return std::find_if(parameter_blocks_.begin(), parameter_blocks_.end(), [&](const auto &b) { return reinterpret_cast<D3DXHANDLE>(b->handle.data()) == handle; });
}

HRESULT KitEffect::ApplyParameterBlock(D3DXHANDLE handle)
{
    const auto found = block_of(handle);
    if (!handle || found == parameter_blocks_.end()) return D3DERR_INVALIDCALL;
    for (const Saved &s : (*found)->values) {
        const Change change(*this, file_.values[s.value]);
        give_back(file_.values[s.value], s);
    }
    return D3D_OK;
}

HRESULT KitEffect::DeleteParameterBlock(D3DXHANDLE handle)
{
    const auto found = block_of(handle);
    if (!handle || found == parameter_blocks_.end()) return D3DERR_INVALIDCALL;
    parameter_blocks_.erase(found);
    return D3D_OK;
}

/* -- Copies --------------------------------------------------------------------------------------------------------------- */

HRESULT KitEffect::CloneEffect(LPDIRECT3DDEVICE9 device, ID3DXEffect **effect)
{
    if (!effect) return D3DERR_INVALIDCALL;
    *effect = nullptr;
    if (!device || flags_ & D3DXFX_NOT_CLONEABLE) return D3DERR_INVALIDCALL;
    KitEffect *made = new (std::nothrow) KitEffect(device, flags_);
    if (!made) return E_OUTOFMEMORY;
    const HRESULT hr = made->fill(file_.block->data(), file_.bytes, nullptr);
    if (FAILED(hr)) return made->Release(), hr;
    if (device == device_) for (size_t i = 0; i < top_.size(); ++i) if (top_[i] == i) made->copy_from(*this, file_.values[i], made->file_.values[i]);
    made->join(pool_), made->technique_ = technique_;
    *effect = made;
    return D3D_OK;
}
