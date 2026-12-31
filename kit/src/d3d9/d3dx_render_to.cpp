/* D3DX 9: ID3DXRenderToSurface and ID3DXRenderToEnvMap draw into any surface or texture. What the card can draw into is used as it is;
 * for others there is a surface of the object's own, which is copied at the end. Written from Microsoft's reference. */
#include "../d3dx/drawing.h"
#include "../d3dx/effect.h"
#include "d3dx_extra.h"
#include "d3dx_fill.h"
#include "d3dx_pictures.h"

#include <cmath>
#include <new>

extern "C" {
extern const GUID IID_ID3DXRenderToSurface = {0x6985f346, 0x2c3d, 0x43b3, {0xbe, 0x8b, 0xda, 0xae, 0x8a, 0x03, 0xd8, 0x94}};
extern const GUID IID_ID3DXRenderToEnvMap = {0x313f1b4b, 0xc7b0, 0x4fa2, {0x9d, 0x9d, 0x8d, 0x38, 0x0b, 0x64, 0x38, 0x5e}};
}

using namespace d3dx;

namespace {

enum { TARGETS = 4 };

/* Where the device draws, to go back there. A device lets go of its other targets only when it is told to. */
class Target {
public:
    explicit Target(IDirect3DDevice9 *device) : device_(device) {}
    ~Target() { go_back(); }
    HRESULT go(IDirect3DSurface9 *color, IDirect3DSurface9 *depth, const D3DVIEWPORT9 *part)
    {
        if (!kept_) {
            device_->GetViewport(&part_);
            for (DWORD i = 0; i < TARGETS; ++i) {
                IDirect3DSurface9 *now = nullptr;
                colors_[i].take(SUCCEEDED(device_->GetRenderTarget(i, &now)) ? now : nullptr);
            }
            IDirect3DSurface9 *now = nullptr;
            depth_.take(SUCCEEDED(device_->GetDepthStencilSurface(&now)) ? now : nullptr);
            kept_ = true;
        }
        for (DWORD i = 1; i < TARGETS; ++i)
            if (colors_[i].get()) device_->SetRenderTarget(i, nullptr);
        HRESULT hr = device_->SetRenderTarget(0, color);
        if (SUCCEEDED(hr)) hr = device_->SetDepthStencilSurface(depth);
        return SUCCEEDED(hr) && part ? device_->SetViewport(part) : hr; /* the whole target is what SetRenderTarget leaves */
    }
    void go_back()
    {
        if (!kept_) return;
        for (DWORD i = 0; i < TARGETS; ++i) {
            if (colors_[i].get()) device_->SetRenderTarget(i, colors_[i].get());
            colors_[i].take(nullptr);
        }
        device_->SetDepthStencilSurface(depth_.get());
        depth_.take(nullptr);
        device_->SetViewport(&part_);
        kept_ = false;
    }

private:
    IDirect3DDevice9 *device_;
    bool kept_ = false;
    KitKept<IDirect3DSurface9> colors_[TARGETS], depth_;
    D3DVIEWPORT9 part_ = {};
};

bool can_be_drawn_into(const D3DSURFACE_DESC &desc) { return (desc.Usage & D3DUSAGE_RENDERTARGET) && desc.Pool == D3DPOOL_DEFAULT; }

/* From one surface to another of the same size, on the card where that is possible. */
HRESULT copy(IDirect3DDevice9 *device, IDirect3DSurface9 *from, IDirect3DSurface9 *to)
{
    D3DSURFACE_DESC desc;
    if (SUCCEEDED(to->GetDesc(&desc)) && can_be_drawn_into(desc) && SUCCEEDED(device->StretchRect(from, nullptr, to, nullptr, D3DTEXF_NONE))) return D3D_OK;
    return D3DXLoadSurfaceFromSurface(to, nullptr, nullptr, from, nullptr, nullptr, D3DX_FILTER_NONE, 0);
}

/* The smaller levels of what was drawn. Halving with a linear filter is a box of four dots. */
template <class Level> HRESULT smaller_levels(IDirect3DDevice9 *device, UINT first, UINT count, DWORD filter, Level level)
{
    if (filter == D3DX_DEFAULT) filter = D3DX_FILTER_BOX;
    if ((filter & 7) == D3DX_FILTER_NONE) return D3D_OK;
    const D3DTEXTUREFILTERTYPE on_card = (filter & 7) == D3DX_FILTER_POINT ? D3DTEXF_POINT : D3DTEXF_LINEAR;
    KitKept<IDirect3DSurface9> larger, smaller;
    for (UINT i = first; i < count; ++i) {
        IDirect3DSurface9 *surface = nullptr;
        HRESULT hr = level(i, &surface);
        if (FAILED(hr)) return hr;
        smaller.take(surface);
        D3DSURFACE_DESC desc;
        if (i > first && (FAILED(surface->GetDesc(&desc)) || !can_be_drawn_into(desc) || FAILED(device->StretchRect(larger.get(), nullptr, surface, nullptr, on_card)))
            && FAILED(hr = D3DXLoadSurfaceFromSurface(surface, nullptr, nullptr, larger.get(), nullptr, nullptr, filter, 0)))
            return hr;
        larger = smaller;
    }
    return D3D_OK;
}

class RenderToSurface final : public KitD3dxObject<ID3DXRenderToSurface> {
public:
    RenderToSurface(IDirect3DDevice9 *device, const D3DXRTS_DESC &desc) : KitD3dxObject(device, IID_ID3DXRenderToSurface), desc_(desc), target_(device) {}
    HRESULT STDMETHODCALLTYPE GetDesc(D3DXRTS_DESC *desc) override { return desc ? *desc = desc_, D3D_OK : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE BeginScene(LPDIRECT3DSURFACE9 surface, const D3DVIEWPORT9 *viewport) override
    {
        D3DSURFACE_DESC desc;
        if (!surface || surface_.get() || FAILED(surface->GetDesc(&desc)) || desc.Width != desc_.Width || desc.Height != desc_.Height || desc.Format != desc_.Format)
            return D3DERR_INVALIDCALL;
        HRESULT hr = D3D_OK;
        IDirect3DSurface9 *made = nullptr;
        const bool direct = can_be_drawn_into(desc);
        if (!direct && !own_.get()) {
            if (FAILED(hr = device_->CreateRenderTarget(desc_.Width, desc_.Height, desc_.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &made, nullptr))) return hr;
            own_.take(made);
        }
        if (desc_.DepthStencil && (!depth_.get() || kind_ != desc.MultiSampleType || quality_ != desc.MultiSampleQuality)) {
            kind_ = desc.MultiSampleType, quality_ = desc.MultiSampleQuality;
            if (FAILED(hr = device_->CreateDepthStencilSurface(desc_.Width, desc_.Height, desc_.DepthStencilFormat, kind_, quality_, TRUE, &made, nullptr))) return hr;
            depth_.take(made);
        }
        hr = target_.go(direct ? surface : own_.get(), desc_.DepthStencil ? depth_.get() : nullptr, viewport);
        if (SUCCEEDED(hr)) hr = device_->BeginScene();
        if (FAILED(hr)) return target_.go_back(), hr;
        direct_ = direct;
        surface_.keep(surface);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE EndScene(DWORD mip_filter) override
    {
        if (!surface_.get()) return D3DERR_INVALIDCALL;
        HRESULT hr = device_->EndScene();
        target_.go_back();
        if (SUCCEEDED(hr) && !direct_) hr = copy(device_, own_.get(), surface_.get());
        IDirect3DTexture9 *texture = nullptr;
        IDirect3DCubeTexture9 *cube = nullptr;
        if (SUCCEEDED(hr) && SUCCEEDED(surface_.get()->GetContainer(IID_IDirect3DTexture9, reinterpret_cast<void **>(&texture))) && texture) {
            const auto level = [&](UINT i, IDirect3DSurface9 **out) { return texture->GetSurfaceLevel(i, out); };
            hr = smaller_levels(device_, place(texture->GetLevelCount(), level), texture->GetLevelCount(), mip_filter, level);
            texture->Release();
        } else if (SUCCEEDED(hr) && SUCCEEDED(surface_.get()->GetContainer(IID_IDirect3DCubeTexture9, reinterpret_cast<void **>(&cube))) && cube) {
            for (UINT face = 0; face < 6; ++face) {
                const auto level = [&](UINT i, IDirect3DSurface9 **out) { return cube->GetCubeMapSurface(D3DCUBEMAP_FACES(face), i, out); };
                const UINT first = place(cube->GetLevelCount(), level);
                if (first < cube->GetLevelCount()) hr = smaller_levels(device_, first, cube->GetLevelCount(), mip_filter, level);
            }
            cube->Release();
        }
        surface_.take(nullptr);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE OnLostDevice() override
    {
        target_.go_back();
        surface_.take(nullptr), own_.take(nullptr), depth_.take(nullptr);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE OnResetDevice() override { return D3D_OK; } /* its surfaces come back when they are needed */

private:
    template <class Level> UINT place(UINT count, Level level) const /* which level was drawn into; count for none */
    {
        for (UINT i = 0; i < count; ++i) {
            IDirect3DSurface9 *one = nullptr;
            if (FAILED(level(i, &one))) continue;
            const bool same = one == surface_.get();
            one->Release();
            if (same) return i;
        }
        return count;
    }
    const D3DXRTS_DESC desc_;
    Target target_;
    KitKept<IDirect3DSurface9> surface_, own_, depth_;
    D3DMULTISAMPLE_TYPE kind_ = D3DMULTISAMPLE_NONE;
    DWORD quality_ = 0;
    bool direct_ = false;
};

/* -- Environment maps: six faces of a cube, which the other kinds are worked out from ----------------------------------- */

class RenderToEnvMap final : public KitD3dxObject<ID3DXRenderToEnvMap> {
public:
    RenderToEnvMap(IDirect3DDevice9 *device, const D3DXRTE_DESC &desc) : KitD3dxObject(device, IID_ID3DXRenderToEnvMap), desc_(desc), target_(device) {}
    HRESULT STDMETHODCALLTYPE GetDesc(D3DXRTE_DESC *desc) override { return desc ? *desc = desc_, D3D_OK : D3DERR_INVALIDCALL; }
    HRESULT STDMETHODCALLTYPE BeginCube(LPDIRECT3DCUBETEXTURE9 cube) override
    {
        D3DSURFACE_DESC desc;
        if (kind_ != NOTHING || !cube || FAILED(cube->GetLevelDesc(0, &desc)) || !fits(desc)) return D3DERR_INVALIDCALL;
        if (!can_be_drawn_into(desc)) {
            const HRESULT hr = own_cube();
            if (FAILED(hr)) return hr;
            faces_ = own_;
        } else {
            faces_.keep(cube);
        }
        cube_.keep(cube);
        return kind_ = CUBE, D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE BeginSphere(LPDIRECT3DTEXTURE9 texture) override { return begin(SPHERE, texture, nullptr); }
    HRESULT STDMETHODCALLTYPE BeginHemisphere(LPDIRECT3DTEXTURE9 front, LPDIRECT3DTEXTURE9 back) override { return begin(HEMISPHERE, front, back); }
    HRESULT STDMETHODCALLTYPE BeginParabolic(LPDIRECT3DTEXTURE9 front, LPDIRECT3DTEXTURE9 back) override { return begin(PARABOLIC, front, back); }

    HRESULT STDMETHODCALLTYPE Face(D3DCUBEMAP_FACES face, DWORD mip_filter) override
    {
        if (kind_ == NOTHING || UINT(face) > 5) return D3DERR_INVALIDCALL;
        HRESULT hr = end_face(mip_filter);
        if (FAILED(hr)) return hr;
        IDirect3DSurface9 *made = nullptr;
        if (desc_.DepthStencil && !depth_.get()) {
            if (FAILED(hr = device_->CreateDepthStencilSurface(desc_.Size, desc_.Size, desc_.DepthStencilFormat, D3DMULTISAMPLE_NONE, 0, TRUE, &made, nullptr))) return hr;
            depth_.take(made);
        }
        KitKept<IDirect3DSurface9> surface;
        if (FAILED(hr = faces_.get()->GetCubeMapSurface(face, 0, &made))) return hr;
        surface.take(made);
        hr = target_.go(surface.get(), desc_.DepthStencil ? depth_.get() : nullptr, nullptr);
        if (SUCCEEDED(hr)) hr = device_->BeginScene();
        if (FAILED(hr)) return target_.go_back(), hr;
        return face_ = int(face), D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE End(DWORD mip_filter) override
    {
        if (kind_ == NOTHING) return D3DERR_INVALIDCALL;
        HRESULT hr = end_face(mip_filter);
        target_.go_back();
        if (SUCCEEDED(hr) && kind_ != CUBE) hr = compose(mip_filter);
        forget();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE OnLostDevice() override
    {
        target_.go_back();
        face_ = -1;
        own_.take(nullptr), depth_.take(nullptr);
        return forget(), D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE OnResetDevice() override { return D3D_OK; }

private:
    enum Kind { NOTHING, CUBE, SPHERE, HEMISPHERE, PARABOLIC };

    bool fits(const D3DSURFACE_DESC &desc) const { return desc.Width == desc_.Size && desc.Height == desc_.Size && desc.Format == desc_.Format; }
    HRESULT own_cube()
    {
        IDirect3DCubeTexture9 *made = nullptr;
        const HRESULT hr = own_.get() ? D3D_OK : device_->CreateCubeTexture(desc_.Size, 1, D3DUSAGE_RENDERTARGET, desc_.Format, D3DPOOL_DEFAULT, &made, nullptr);
        if (made) own_.take(made);
        return hr;
    }
    HRESULT begin(Kind kind, IDirect3DTexture9 *front, IDirect3DTexture9 *back)
    {
        if (kind_ != NOTHING || !front || (kind != SPHERE && !back)) return D3DERR_INVALIDCALL;
        for (IDirect3DTexture9 *texture : {front, back}) {
            D3DSURFACE_DESC desc;
            if (texture && (FAILED(texture->GetLevelDesc(0, &desc)) || !fits(desc))) return D3DERR_INVALIDCALL;
        }
        const HRESULT hr = own_cube();
        if (FAILED(hr)) return hr;
        faces_ = own_;
        textures_[0].keep(front), textures_[1].keep(back);
        return kind_ = kind, D3D_OK;
    }
    void forget()
    {
        kind_ = NOTHING;
        cube_.take(nullptr), faces_.take(nullptr), textures_[0].take(nullptr), textures_[1].take(nullptr);
    }
    HRESULT end_face(DWORD mip_filter)
    {
        if (face_ < 0) return D3D_OK;
        const D3DCUBEMAP_FACES face = D3DCUBEMAP_FACES(face_);
        face_ = -1;
        HRESULT hr = device_->EndScene();
        if (FAILED(hr) || kind_ != CUBE) return hr;
        if (cube_.get() != faces_.get()) {
            KitKept<IDirect3DSurface9> from, to;
            IDirect3DSurface9 *one = nullptr;
            if (FAILED(hr = faces_.get()->GetCubeMapSurface(face, 0, &one))) return hr;
            from.take(one);
            if (FAILED(hr = cube_.get()->GetCubeMapSurface(face, 0, &one))) return hr;
            to.take(one);
            if (FAILED(hr = copy(device_, from.get(), to.get()))) return hr;
        }
        return smaller_levels(device_, 0, cube_.get()->GetLevelCount(), mip_filter, [&](UINT i, IDirect3DSurface9 **out) { return cube_.get()->GetCubeMapSurface(face, i, out); });
    }

    /* The six faces as pictures, and what is seen in a direction. */
    static Pixel seen(const Picture (&faces)[6], const float (&way)[3])
    {
        const float x = std::fabs(way[0]), y = std::fabs(way[1]), z = std::fabs(way[2]), most = std::max({x, y, z, 1e-20f});
        const UINT face = x >= y && x >= z ? (way[0] >= 0 ? 0 : 1) : y >= z ? (way[1] >= 0 ? 2 : 3) : (way[2] >= 0 ? 4 : 5);
        const float right = (face == 0 ? -way[2] : face == 1 ? way[2] : face == 5 ? -way[0] : way[0]) / most;
        const float down = (face == 2 ? way[2] : face == 3 ? -way[2] : -way[1]) / most;
        const Picture &picture = faces[face];
        const float size = float(picture.width), u = std::clamp((right + 1) / 2 * size - 0.5f, 0.f, size - 1), v = std::clamp((down + 1) / 2 * size - 0.5f, 0.f, size - 1);
        const UINT left = UINT(u), top = UINT(v), next = std::min(left + 1, picture.width - 1), below = std::min(top + 1, picture.height - 1);
        const float a = u - float(left), b = v - float(top);
        const auto dot = [&](UINT px, UINT py) -> const Pixel & { return picture.pixels[size_t(py) * picture.width + px]; };
        const auto mix = [&](float Pixel::*part) {
            return (dot(left, top).*part * (1 - a) + dot(next, top).*part * a) * (1 - b) + (dot(left, below).*part * (1 - a) + dot(next, below).*part * a) * b;
        };
        return {mix(&Pixel::r), mix(&Pixel::g), mix(&Pixel::b), mix(&Pixel::a)};
    }
    /* The direction that a place of the map stands for, right and up from -1 to 1. Outside the circle: that of its rim.
     * A sphere map shows what a ball mirrors to somebody who looks along z, as in "Spherical Environment Mapping". The two maps of the
     * other kinds have the half before (z > 0) and behind; x and y are the direction's own, or these over 1 + |z| for a parabolic map. */
    static void direction(Kind kind, bool back, float right, float up, float (&out)[3])
    {
        const float length = std::sqrt(right * right + up * up);
        if (length > 1) right /= length, up /= length;
        const float square = std::min(right * right + up * up, 1.f);
        if (kind == PARABOLIC) {
            out[0] = 2 * right / (1 + square), out[1] = 2 * up / (1 + square), out[2] = (1 - square) / (1 + square);
        } else {
            const float depth = std::sqrt(1 - square);
            if (kind == HEMISPHERE) out[0] = right, out[1] = up, out[2] = depth;
            else out[0] = 2 * depth * right, out[1] = 2 * depth * up, out[2] = 1 - 2 * depth * depth;
        }
        if (back) out[2] = -out[2];
    }
    HRESULT compose(DWORD mip_filter)
    {
        Picture faces[6];
        HRESULT hr;
        for (UINT i = 0; i < 6; ++i) {
            KitKept<IDirect3DSurface9> surface;
            IDirect3DSurface9 *one = nullptr;
            if (FAILED(hr = faces_.get()->GetCubeMapSurface(D3DCUBEMAP_FACES(i), 0, &one))) return hr;
            surface.take(one);
            Piece piece;
            if (FAILED(hr = take(one, nullptr, nullptr, piece))) return hr;
            faces[i] = piece.slice(0);
        }
        for (int back = 0; back < 2; ++back) {
            IDirect3DTexture9 *texture = textures_[back].get();
            if (!texture) continue;
            const UINT size = desc_.Size;
            Picture map(size, size);
            for (UINT y = 0; y < size; ++y)
                for (UINT x = 0; x < size; ++x) {
                    float way[3];
                    direction(kind_, back != 0, (float(x) + 0.5f) * 2 / float(size) - 1, 1 - (float(y) + 0.5f) * 2 / float(size), way);
                    map.pixels[size_t(y) * size + x] = seen(faces, way);
                }
            KitKept<IDirect3DSurface9> level;
            IDirect3DSurface9 *one = nullptr;
            if (FAILED(hr = texture->GetSurfaceLevel(0, &one))) return hr;
            level.take(one);
            const Memory memory = {D3DFMT_A32B32G32R32F, size, size, size_t(size) * sizeof(Pixel), reinterpret_cast<const BYTE *>(map.pixels.data()), nullptr};
            if (FAILED(hr = load_surface(one, nullptr, memory, nullptr, D3DX_FILTER_NONE, 0, nullptr))) return hr;
            hr = smaller_levels(device_, 0, texture->GetLevelCount(), mip_filter, [&](UINT i, IDirect3DSurface9 **out) { return texture->GetSurfaceLevel(i, out); });
            if (FAILED(hr)) return hr;
        }
        return D3D_OK;
    }

    const D3DXRTE_DESC desc_;
    Target target_;
    Kind kind_ = NOTHING;
    int face_ = -1;
    KitKept<IDirect3DCubeTexture9> cube_, faces_, own_;
    KitKept<IDirect3DTexture9> textures_[2];
    KitKept<IDirect3DSurface9> depth_;
};

template <class Made, class I, class Desc> HRESULT give(IDirect3DDevice9 *device, const Desc &desc, I **out)
{
    *out = new (std::nothrow) Made(device, desc);
    return *out ? D3D_OK : E_OUTOFMEMORY;
}

}

HRESULT WINAPI D3DXCreateRenderToSurface(LPDIRECT3DDEVICE9 device, UINT width, UINT height, D3DFORMAT format, BOOL depth_stencil, D3DFORMAT depth_format,
                                         LPD3DXRENDERTOSURFACE *out)
{
    if (out) *out = nullptr;
    if (!device || !out || !width || !height) return D3DERR_INVALIDCALL;
    return give<RenderToSurface>(device, D3DXRTS_DESC{width, height, format, depth_stencil, depth_format}, out);
}

HRESULT WINAPI D3DXCreateRenderToEnvMap(LPDIRECT3DDEVICE9 device, UINT size, UINT levels, D3DFORMAT format, BOOL depth_stencil, D3DFORMAT depth_format,
                                        LPD3DXRENDERTOENVMAP *out)
{
    if (out) *out = nullptr;
    if (!device || !out || !size) return D3DERR_INVALIDCALL;
    UINT most = 1;
    while (size >> most) ++most;
    return give<RenderToEnvMap>(device, D3DXRTE_DESC{size, levels && levels < most ? levels : most, format, depth_stencil, depth_format}, out);
}
