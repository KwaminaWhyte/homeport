/* Objects of D3DX that belong to no device: their count, and one that is kept by another. */
#ifndef KIT_D3DX_COUNTED_H
#define KIT_D3DX_COUNTED_H

#include "../../include_d3d9/d3dx9.h"

#include <cstring>

namespace kit_x {

template <class I> struct Counted : I {
    explicit Counted(const GUID &iid) : iid(iid) {}
    virtual ~Counted() = default;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID wanted, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (std::memcmp(&wanted, &IID_IUnknown, sizeof wanted) && std::memcmp(&wanted, &iid, sizeof wanted)) return E_NOINTERFACE;
        return *out = static_cast<I *>(this), ++references, S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    const GUID &iid;
    ULONG references = 1;
};
template <class T> class Kept {
public:
    explicit Kept(T *object) : object_(object) { if (object_) object_->AddRef(); }
    ~Kept() { if (object_) object_->Release(); }
    Kept(const Kept &) = delete;
    Kept &operator=(const Kept &) = delete;
    T *operator->() const { return object_; }
    T *get() const { return object_; }
    template <class I> HRESULT give(I **out) const
    {
        if (!out) return D3DXFERR_BADVALUE;
        return *out = object_, object_ ? (object_->AddRef(), S_OK) : D3DXFERR_BADOBJECT;
    }

private:
    T *object_;
};

} // namespace kit_x

#endif
