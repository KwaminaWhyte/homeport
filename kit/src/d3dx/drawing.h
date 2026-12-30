/* What sprites, lines and fonts share: a device that is kept, and its settings while they draw. */
#ifndef KIT_D3DX_DRAWING_H
#define KIT_D3DX_DRAWING_H

#include "../../include_d3d9/d3dx9.h"
#include "../../include_d3d9/d3dx9draw.h"
#include "../d3d9/d3dx_math.h"

#include <cstring>

/* The settings that Microsoft lists for ID3DXSprite::Begin, for pictures; for lines the colour alone counts. */
void kit_d3dx_draw_states(IDirect3DDevice9 *device, bool blend, bool textured);

/* An object with a count of its own that keeps its device. */
template <class Interface> class KitD3dxObject : public Interface {
public:
    KitD3dxObject(IDirect3DDevice9 *device, const GUID &iid) : device_(device), iid_(iid) { device_->AddRef(); }
    KitD3dxObject(const KitD3dxObject &) = delete;
    KitD3dxObject &operator=(const KitD3dxObject &) = delete;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (std::memcmp(&iid, &IID_IUnknown, sizeof iid) && std::memcmp(&iid, &iid_, sizeof iid)) return E_NOINTERFACE;
        *out = static_cast<Interface *>(this);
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
    HRESULT STDMETHODCALLTYPE GetDevice(LPDIRECT3DDEVICE9 *device) override
    {
        if (!device) return D3DERR_INVALIDCALL;
        device_->AddRef();
        *device = device_;
        return D3D_OK;
    }

protected:
    virtual ~KitD3dxObject() { device_->Release(); }
    IDirect3DDevice9 *device_;

private:
    const GUID &iid_;
    ULONG references_ = 1;
};

/* All settings of a device, given back at the end. */
class KitD3dxStates {
public:
    ~KitD3dxStates() { drop(); }
    HRESULT keep(IDirect3DDevice9 *device) { return drop(), device->CreateStateBlock(D3DSBT_ALL, &block_); }
    void give_back() { if (block_) block_->Apply(); drop(); }
    void drop() { if (block_) block_->Release(); block_ = nullptr; } /* it keeps textures alive */

private:
    IDirect3DStateBlock9 *block_ = nullptr;
};

#endif
