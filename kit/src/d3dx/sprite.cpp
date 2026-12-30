/* ID3DXSprite: pictures in the pixels of the screen or in the space of a scene, gathered and drawn together. Written for the
 * kit from Microsoft's D3DX reference. */
#include "drawing.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <vector>

extern "C" {
extern const GUID IID_ID3DXSprite = {0xba0b762d, 0x7d28, 0x43ec, {0xb9, 0xdc, 0x2f, 0x84, 0x44, 0x3b, 0x06, 0x14}};
}

void kit_d3dx_draw_states(IDirect3DDevice9 *device, bool blend, bool textured)
{
    D3DCAPS9 caps = {};
    device->GetDeviceCaps(&caps);
    const struct { D3DRENDERSTATETYPE state; DWORD value; } states[] = {
        {D3DRS_ALPHABLENDENABLE, blend}, {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
        {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, blend && caps.AlphaCmpCaps}, {D3DRS_ALPHAFUNC, D3DCMP_GREATER}, {D3DRS_ALPHAREF, 0},
        {D3DRS_CLIPPING, TRUE}, {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_COLORWRITEENABLE, 15}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1},
        {D3DRS_ENABLEADAPTIVETESSELLATION, FALSE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_FOGENABLE, FALSE}, {D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE},
        {D3DRS_LIGHTING, FALSE}, {D3DRS_RANGEFOGENABLE, FALSE}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD}, {D3DRS_SPECULARENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE},
        {D3DRS_STENCILENABLE, FALSE}, {D3DRS_VERTEXBLEND, D3DVBF_DISABLE}, {D3DRS_WRAP0, 0},
    };
    for (const auto &s : states) device->SetRenderState(s.state, s.value);
    const DWORD how = textured ? D3DTOP_MODULATE : D3DTOP_SELECTARG2;
    const struct { DWORD stage; D3DTEXTURESTAGESTATETYPE type; DWORD value; } stages[] = {
        {0, D3DTSS_COLOROP, how}, {0, D3DTSS_COLORARG1, D3DTA_TEXTURE}, {0, D3DTSS_COLORARG2, D3DTA_DIFFUSE},
        {0, D3DTSS_ALPHAOP, how}, {0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE}, {0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE},
        {0, D3DTSS_TEXCOORDINDEX, 0}, {0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE}, {1, D3DTSS_COLOROP, D3DTOP_DISABLE}, {1, D3DTSS_ALPHAOP, D3DTOP_DISABLE},
    };
    for (const auto &s : stages) device->SetTextureStageState(s.stage, s.type, s.value);
    const DWORD larger = caps.TextureFilterCaps & D3DPTFILTERCAPS_MAGFANISOTROPIC ? D3DTEXF_ANISOTROPIC : D3DTEXF_LINEAR;
    const DWORD smaller = caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC ? D3DTEXF_ANISOTROPIC : D3DTEXF_LINEAR;
    const struct { D3DSAMPLERSTATETYPE type; DWORD value; } samplers[] = {
        {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_MAGFILTER, larger}, {D3DSAMP_MINFILTER, smaller},
        {D3DSAMP_MIPFILTER, caps.TextureFilterCaps & D3DPTFILTERCAPS_MIPFLINEAR ? D3DTEXF_LINEAR : D3DTEXF_POINT}, {D3DSAMP_MAXANISOTROPY, caps.MaxAnisotropy},
        {D3DSAMP_MAXMIPLEVEL, 0}, {D3DSAMP_MIPMAPLODBIAS, 0}, {D3DSAMP_SRGBTEXTURE, 0},
    };
    for (const auto &s : samplers) device->SetSamplerState(0, s.type, s.value);
    device->SetVertexShader(nullptr), device->SetPixelShader(nullptr), device->SetNPatchMode(0);
}

namespace {

struct Corner {
    float x, y, z;
    D3DCOLOR color;
    float u, v;
    enum { FVF = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 };
};
struct Picture {
    IDirect3DTexture9 *texture;
    float depth; /* grows away from the viewer */
    Corner corners[4];
};

const D3DXMATRIX IDENTITY = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
const D3DMATRIX *plain(const D3DXMATRIX &m) { return reinterpret_cast<const D3DMATRIX *>(&m); }

D3DXVECTOR3 turned(const D3DXVECTOR3 &v, const D3DXMATRIX &m, bool moved)
{
    D3DXVECTOR3 out = {v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0], v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1], v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2]};
    if (moved) out.x += m.m[3][0], out.y += m.m[3][1], out.z += m.m[3][2];
    return out;
}

class Sprite final : public KitD3dxObject<ID3DXSprite> {
public:
    explicit Sprite(IDirect3DDevice9 *device) : KitD3dxObject(device, IID_ID3DXSprite) {}

    HRESULT STDMETHODCALLTYPE GetTransform(D3DXMATRIX *transform) override
    {
        if (!transform) return D3DERR_INVALIDCALL;
        *transform = transform_;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE SetTransform(const D3DXMATRIX *transform) override
    {
        if (!transform) return D3DERR_INVALIDCALL;
        transform_ = *transform;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE SetWorldViewRH(const D3DXMATRIX *world, const D3DXMATRIX *view) override { return set_view(world, view, -1); }
    HRESULT STDMETHODCALLTYPE SetWorldViewLH(const D3DXMATRIX *world, const D3DXMATRIX *view) override { return set_view(world, view, 1); }

    HRESULT STDMETHODCALLTYPE Begin(DWORD flags) override
    {
        if (begun_) return D3DERR_INVALIDCALL;
        if (!(flags & D3DXSPRITE_DONOTSAVESTATE)) {
            const HRESULT hr = states_.keep(device_);
            if (FAILED(hr)) return hr;
        }
        flags_ = flags, begun_ = true;
        if (!(flags & D3DXSPRITE_DONOTMODIFY_RENDERSTATE)) kit_d3dx_draw_states(device_, flags & D3DXSPRITE_ALPHABLEND, true);
        if (!(flags & D3DXSPRITE_OBJECTSPACE)) {
            /* Place 0 is the edge of the first pixel, half a pixel before the middle that Direct3D 9 calls 0. */
            D3DVIEWPORT9 view = {};
            device_->GetViewport(&view);
            const float left = float(view.X) + .5f, top = float(view.Y) + .5f;
            D3DXMATRIX screen;
            D3DXMatrixOrthoOffCenterLH(&screen, left, left + float(view.Width), top + float(view.Height), top, 0, 1);
            device_->SetTransform(D3DTS_WORLD, plain(IDENTITY)), device_->SetTransform(D3DTS_VIEW, plain(IDENTITY)), device_->SetTransform(D3DTS_PROJECTION, plain(screen));
        }
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Draw(LPDIRECT3DTEXTURE9 texture, const RECT *source, const D3DXVECTOR3 *center, const D3DXVECTOR3 *position, D3DCOLOR color) override
    {
        D3DSURFACE_DESC desc;
        if (!begun_ || !texture) return D3DERR_INVALIDCALL;
        const HRESULT hr = texture->GetLevelDesc(0, &desc);
        if (FAILED(hr)) return hr;
        const RECT all = {0, 0, LONG(desc.Width), LONG(desc.Height)}, from = source ? *source : all;
        const D3DXVECTOR3 zero = {0, 0, 0}, middle = center ? *center : zero, place = position ? *position : zero;
        const float width = float(from.right) - float(from.left), height = float(from.bottom) - float(from.top);
        const bool facing = flags_ & D3DXSPRITE_BILLBOARD && viewed_;
        const D3DXVECTOR3 base = turned(place, transform_, true);
        Picture picture = {texture, 0, {}};
        for (int i = 0; i < 4; ++i) {
            const float right = float(i & 1), down = float(i >> 1);
            D3DXVECTOR3 off = turned({right * width - middle.x, down * height - middle.y, -middle.z}, transform_, false);
            if (facing) off = turned(off, facing_, false);
            picture.corners[i] = {base.x + off.x, base.y + off.y, base.z + off.z, color,
                                  (float(from.left) + right * width) / float(desc.Width), (float(from.top) + down * height) / float(desc.Height)};
        }
        picture.depth = viewed_ ? turned(base, view_, true).z * away_ : base.z;
        try {
            pictures_.push_back(picture);
        } catch (const std::bad_alloc &) {
            return E_OUTOFMEMORY;
        }
        if (!(flags_ & D3DXSPRITE_DO_NOT_ADDREF_TEXTURE)) texture->AddRef();
        return D3D_OK;
    }

    HRESULT STDMETHODCALLTYPE Flush() override
    {
        if (!begun_) return D3DERR_INVALIDCALL;
        const bool near_first = flags_ & D3DXSPRITE_SORT_DEPTH_FRONTTOBACK, far_first = flags_ & D3DXSPRITE_SORT_DEPTH_BACKTOFRONT, by_texture = flags_ & D3DXSPRITE_SORT_TEXTURE;
        if (near_first || far_first || by_texture) {
            std::stable_sort(pictures_.begin(), pictures_.end(), [=](const Picture &a, const Picture &b) {
                if ((near_first || far_first) && a.depth != b.depth) return near_first ? a.depth < b.depth : a.depth > b.depth;
                return by_texture && std::less<IDirect3DTexture9 *>()(a.texture, b.texture);
            });
        }
        HRESULT result = D3D_OK;
        if (!pictures_.empty()) device_->SetFVF(Corner::FVF);
        for (size_t first = 0, next; first < pictures_.size(); first = next) {
            for (next = first; next < pictures_.size() && next - first < 4096 && pictures_[next].texture == pictures_[first].texture; ++next) {
                for (int i : {0, 1, 2, 2, 1, 3}) corners_.push_back(pictures_[next].corners[i]);
            }
            device_->SetTexture(0, pictures_[first].texture);
            const HRESULT hr = device_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(corners_.size() / 3), corners_.data(), sizeof(Corner));
            if (FAILED(hr)) result = hr;
            corners_.clear();
        }
        let_go();
        return result;
    }

    HRESULT STDMETHODCALLTYPE End() override
    {
        const HRESULT hr = Flush();
        if (!begun_) return hr;
        device_->SetTexture(0, nullptr); /* the texture is the program's again */
        states_.give_back();
        begun_ = false;
        return hr;
    }

    HRESULT STDMETHODCALLTYPE OnLostDevice() override { return let_go(), states_.drop(), begun_ = false, D3D_OK; }
    HRESULT STDMETHODCALLTYPE OnResetDevice() override { return D3D_OK; }

private:
    ~Sprite() override { let_go(); }
    void let_go()
    {
        if (!(flags_ & D3DXSPRITE_DO_NOT_ADDREF_TEXTURE)) for (const Picture &p : pictures_) p.texture->Release();
        pictures_.clear();
    }
    HRESULT set_view(const D3DXMATRIX *world, const D3DXMATRIX *view, float away)
    {
        D3DXMatrixMultiply(&view_, world ? world : &IDENTITY, view ? view : &IDENTITY);
        away_ = away, viewed_ = true;
        /* Backwards through the turn of the view alone, so that a flat picture faces the viewer. */
        facing_ = IDENTITY;
        for (int row = 0; row < 3; ++row) {
            const float *r = view_.m[row], length = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
            for (int column = 0; column < 3; ++column) facing_.m[column][row] = length > 0 ? r[column] / length : 0;
        }
        return D3D_OK;
    }

    D3DXMATRIX transform_ = IDENTITY, view_ = IDENTITY, facing_ = IDENTITY;
    float away_ = 1;
    bool viewed_ = false, begun_ = false;
    DWORD flags_ = 0;
    std::vector<Picture> pictures_;
    std::vector<Corner> corners_;
    KitD3dxStates states_;
};

} // namespace

HRESULT WINAPI D3DXCreateSprite(LPDIRECT3DDEVICE9 device, LPD3DXSPRITE *sprite)
{
    if (sprite) *sprite = nullptr;
    if (!device || !sprite) return D3DERR_INVALIDCALL;
    *sprite = new (std::nothrow) Sprite(device);
    return *sprite ? D3D_OK : E_OUTOFMEMORY;
}
