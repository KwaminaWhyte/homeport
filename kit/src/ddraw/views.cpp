/* The two objects as the program sees them: every version of the interfaces, and how the objects come and go. */
#include "versions.h"
#include "../../include_d3d7/d3d.h"

#include <algorithm>

/* Not among the ids of every program, only of those with Direct3D. */
static const GUID texture_id = {0x2cdcd9e0, 0x25a0, 0x11cf, {0xa3, 0x1a, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56}};
static const GUID texture2_id = {0x93281502, 0x8cf8, 0x11d0, {0x89, 0xab, 0x00, 0xa0, 0xc9, 0x05, 0x41, 0x29}};

/* A texture as Direct3D 3 and 5 see it. The handle is for a device to give, and devices are Direct3D's. */
template <class Interface, class Device> class TextureView final : public View<Interface, Surface> {
  public:
    explicit TextureView(Surface *surface) : View<Interface, Surface>(surface) {}
    STDMETHODIMP Initialize(LPDIRECT3DDEVICE, LPDIRECTDRAWSURFACE) { return DDERR_ALREADYINITIALIZED; }
    STDMETHODIMP GetHandle(Device *, LPD3DTEXTUREHANDLE) { return DDERR_UNSUPPORTED; }
    STDMETHODIMP PaletteChanged(DWORD, DWORD) { return DD_OK; }
    STDMETHODIMP Load(Interface *source) { return source ? this->of->load(surface_of(source)) : DDERR_INVALIDPARAMS; }
    STDMETHODIMP Unload() { return DD_OK; }
};

HRESULT STDMETHODCALLTYPE GammaView::GetGammaRamp(DWORD, LPDDGAMMARAMP ramp) { return of->get_ramp(ramp); }
HRESULT STDMETHODCALLTYPE GammaView::SetGammaRamp(DWORD, LPDDGAMMARAMP ramp) { return of->set_ramp(ramp); }

struct Surface::Views {
    explicit Views(Surface *of) : v1(of), v2(of), v3(of), v4(of), v7(of), gamma(of), texture(of), texture2(of) {}
    SurfaceView<1> v1;
    SurfaceView<2> v2;
    SurfaceView<3> v3;
    SurfaceView<4> v4;
    SurfaceView<7> v7;
    GammaView gamma;
    TextureView<IDirect3DTexture, IDirect3DDevice> texture;
    TextureView<IDirect3DTexture2, IDirect3DDevice2> texture2;
};

static LONG pitch_of(const PixelFormat &format, LONG width)
{
    const Block block = block_of(format);
    LONG row = (width + block.width - 1) / block.width * block.bytes;
    return is_dxt(format) ? row : (row + 7) & ~7; /* a DXT surface is its blocks and nothing between them */
}

Surface::Surface(const Shape &shape, int version) : views_(new Views(this)), version_(version), shape_(shape)
{
    LONG pitch = shape.memory && shape.pitch ? shape.pitch : pitch_of(shape.format, shape.width), tall = block_of(shape.format).height;
    if (shape.memory) {
        memory_ = std::make_shared<Memory>(shape.memory);
    } else {
        memory_ = std::make_shared<Memory>(is_planar(shape.format.fourcc) ? planar_size(pitch, shape.height) : (size_t)pitch * (size_t)((shape.height + tall - 1) / tall));
    }
    image_ = {memory_->at(), pitch, shape.width, shape.height, shape.format.bits};
}

Surface::~Surface()
{
    lose_memory();
    if (palette_) palette_->Release();
    if (clipper_) clipper_->Release();
    delete views_;
}

IUnknown *Surface::view(int version) const
{
    switch (version) {
    case 2: return &views_->v2;
    case 3: return &views_->v3;
    case 4: return &views_->v4;
    case 7: return &views_->v7;
    default: return &views_->v1;
    }
}

HRESULT Surface::query(REFIID iid, void **out)
{
    if (!out) return DDERR_INVALIDPARAMS;
    *out = NULL;
    if (iid == IID_IUnknown || iid == IID_IDirectDrawSurface) *out = &views_->v1;
    else if (iid == IID_IDirectDrawSurface2) *out = &views_->v2;
    else if (iid == IID_IDirectDrawSurface3) *out = &views_->v3;
    else if (iid == IID_IDirectDrawSurface4) *out = &views_->v4;
    else if (iid == IID_IDirectDrawSurface7) *out = &views_->v7;
    else if (iid == IID_IDirectDrawGammaControl) *out = &views_->gamma;
    else if (kit_ddraw_wrap && shape_.caps.dwCaps & DDSCAPS_TEXTURE && iid == texture_id) *out = &views_->texture;
    else if (kit_ddraw_wrap && shape_.caps.dwCaps & DDSCAPS_TEXTURE && iid == texture2_id) *out = &views_->texture2;
    if (!*out) return E_NOINTERFACE;
    add_ref();
    return DD_OK;
}

/* All versions have the same layout, the table and then the object, so the version does not matter here. */
Surface *surface_of_any(const void *any)
{
    struct Seen {
        const void *table;
        Surface *of;
    };
    return any ? static_cast<const Seen *>(any)->of : NULL;
}

struct DirectDraw::Views {
    explicit Views(DirectDraw *of) : v1(of), v2(of), v4(of), v7(of) {}
    DrawView<1> v1;
    DrawView<2> v2;
    DrawView<4> v4;
    DrawView<7> v7;
};

DirectDraw::DirectDraw() : views_(new Views(this)) {}

DirectDraw::~DirectDraw()
{
    const std::vector<Surface *> all = owned_surfaces;
    for (Surface *surface : all) {
        if (surface->owner() != this) continue;
        if (display.primary == surface) display.primary = NULL; /* a surface the program still holds stays valid */
    }
    for (Surface *surface : all) {
        if (surface->owner() == this && !surface->belongs()) surface->belong_to(NULL);
    }
    if (display.user == this) { /* another object may have the screen by now */
        restore_mode();
        if (display.exclusive) kit_display_close();
        display.exclusive = false;
        display.hwnd = NULL;
        display.user = NULL;
    }
    delete views_;
}

ULONG DirectDraw::release()
{
    ULONG left = references_ ? --references_ : 0;
    if (!left && !held_) delete this;
    return left;
}

void DirectDraw::let_go()
{
    if (!--held_ && !references_) delete this;
}

IUnknown *DirectDraw::view(int version) const
{
    switch (version) {
    case 2: return &views_->v2;
    case 4: return &views_->v4;
    case 7: return &views_->v7;
    default: return &views_->v1;
    }
}

HRESULT DirectDraw::query(REFIID iid, void **out)
{
    if (!out) return DDERR_INVALIDPARAMS;
    *out = NULL;
    if (iid == IID_IUnknown || iid == IID_IDirectDraw) *out = &views_->v1;
    else if (iid == IID_IDirectDraw2) *out = &views_->v2;
    else if (iid == IID_IDirectDraw4) *out = &views_->v4;
    else if (iid == IID_IDirectDraw7) *out = &views_->v7;
    if (!*out) return E_NOINTERFACE;
    add_ref();
    return DD_OK;
}
