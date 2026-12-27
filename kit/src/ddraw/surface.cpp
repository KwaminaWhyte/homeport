#include "ddraw_kit.h"

#include <algorithm>
#include <stdlib.h>

std::vector<Surface *> owned_surfaces;

Surface::Surface(LONG width, LONG height, const PixelFormat &format, DWORD caps) : format_(format), caps_(caps)
{
    LONG pitch = (width * (LONG)(format.bits / 8) + 7) & ~7;
    memory_ = (BYTE *)calloc((size_t)height, (size_t)pitch);
    image_ = {memory_, pitch, width, height, format.bits};
}

Surface::~Surface()
{
    belong_to(NULL);
    for (Surface *buffer : back_) delete buffer;
    if (display.primary == this) {
        display.primary = NULL;
        if (display.exclusive) kit_display_changed(false);
    }
    if (dc_) {
        SelectObject(dc_, dc_old_);
        DeleteDC(dc_);
        DeleteObject(dc_bitmap_);
    }
    if (palette_) palette_->Release();
    if (clipper_) clipper_->Release();
    free(memory_);
}

/* A back buffer belongs to its front buffer and goes with it, however many references are left. */
ULONG STDMETHODCALLTYPE Surface::Release()
{
    if (!front_) return Counted::Release();
    return references_ ? --references_ : 0;
}

void Surface::last_release() { delete this; }

void Surface::add_back_buffer(Surface *buffer)
{
    buffer->front_ = this;
    buffer->references_ = 0;
    back_.push_back(buffer);
}

void Surface::belong_to(IDirectDraw *owner)
{
    if (owner_) owned_surfaces.erase(std::find(owned_surfaces.begin(), owned_surfaces.end(), this));
    owner_ = owner;
    if (owner_) owned_surfaces.push_back(this);
    for (Surface *buffer : back_) buffer->belong_to(owner);
}

/* For IDirectDrawSurface2::GetDDInterface, which the converter offers. NULL once the DirectDraw object is gone. */
extern "C" IDirectDraw *kit_surface_owner(IDirectDrawSurface *surface);
IDirectDraw *kit_surface_owner(IDirectDrawSurface *surface) { return static_cast<Surface *>(surface)->owner(); }

const PALETTEENTRY *Surface::palette() const
{
    const Surface *owner = palette_ ? this : front_ && front_->palette_ ? front_ : display.primary;
    return owner && owner->palette_ ? owner->palette_->colors : NULL;
}

void Surface::changed(const RECT &rect)
{
    if (display.primary == this) display_changed(rect);
}

bool Surface::contains(const RECT &rect) const
{
    return rect.left >= 0 && rect.top >= 0 && rect.left < rect.right && rect.top < rect.bottom &&
           rect.right <= image_.width && rect.bottom <= image_.height;
}

HRESULT Surface::draw(const RECT &dest, const Surface *source, const RECT &src, const ColorKeys &keys, DWORD color,
                      bool mirror_x, bool mirror_y)
{
    if (source) copy_image(part_of(image_, dest), part_of(source->image_, src), keys, mirror_x, mirror_y);
    else fill_image(part_of(image_, dest), color);
    changed(dest);
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::Blt(LPRECT dest, LPDIRECTDRAWSURFACE source, LPRECT src, DWORD flags, LPDDBLTFX fx)
{
    const DWORD known = DDBLT_WAIT | DDBLT_ASYNC | DDBLT_COLORFILL | DDBLT_KEYSRC | DDBLT_KEYDEST | DDBLT_KEYSRCOVERRIDE |
                        DDBLT_KEYDESTOVERRIDE | DDBLT_ROP | DDBLT_DDFX;
    if (flags & ~known) return DDERR_UNSUPPORTED;
    if ((flags & (DDBLT_COLORFILL | DDBLT_KEYSRCOVERRIDE | DDBLT_KEYDESTOVERRIDE | DDBLT_ROP | DDBLT_DDFX)) && !fx)
        return DDERR_INVALIDPARAMS;
    Surface *from = static_cast<Surface *>(source);
    if (busy() || (from && from->busy())) return DDERR_SURFACEBUSY;

    DWORD color = flags & DDBLT_COLORFILL ? fx->dwFillColor : 0;
    bool fill = (flags & DDBLT_COLORFILL) != 0;
    if (flags & DDBLT_ROP) {
        if (fx->dwROP == BLACKNESS) fill = true, color = 0;
        else if (fx->dwROP == WHITENESS) fill = true, color = 0xffffffff;
        else if (fx->dwROP != SRCCOPY) return DDERR_NORASTEROPHW;
    }
    if (fill) from = NULL;
    else if (!from) return DDERR_INVALIDPARAMS;
    if (from && !same_format(from->format_, format_)) return DDERR_UNSUPPORTED;

    RECT to = dest ? *dest : RECT{0, 0, image_.width, image_.height};
    RECT in = !from ? RECT{0, 0, 0, 0} : src ? *src : RECT{0, 0, from->image_.width, from->image_.height};
    if (from && !from->contains(in)) return DDERR_INVALIDRECT;
    if (to.left >= to.right || to.top >= to.bottom) return DDERR_INVALIDRECT;
    if (!clipper_ && !contains(to)) return DDERR_INVALIDRECT;

    ColorKeys keys = {NULL, NULL};
    if (from && (flags & DDBLT_KEYSRCOVERRIDE)) keys.source = &fx->ddckSrcColorkey;
    else if (from && (flags & DDBLT_KEYSRC)) keys.source = from->has_key_[0] ? &from->key_[0] : NULL;
    if (from && (flags & DDBLT_KEYDESTOVERRIDE)) keys.destination = &fx->ddckDestColorkey;
    else if (from && (flags & DDBLT_KEYDEST)) keys.destination = has_key_[1] ? &key_[1] : NULL;
    if (((flags & DDBLT_KEYSRC) && !keys.source) || ((flags & DDBLT_KEYDEST) && !keys.destination)) return DDERR_NOCOLORKEY;
    DWORD effects = flags & DDBLT_DDFX ? fx->dwDDFX : 0;
    if (effects & ~(DWORD)(DDBLTFX_MIRRORLEFTRIGHT | DDBLTFX_MIRRORUPDOWN | DDBLTFX_NOTEARING)) return DDERR_NOROTATIONHW;
    bool mirror_x = effects & DDBLTFX_MIRRORLEFTRIGHT, mirror_y = effects & DDBLTFX_MIRRORUPDOWN;
    if (!clipper_) return draw(to, from, in, keys, color, mirror_x, mirror_y);

    std::vector<RECT> allowed;
    if (!clipper_->rects(&allowed)) return DDERR_NOCLIPLIST;
    RECT whole = {0, 0, image_.width, image_.height};
    for (const RECT &area : allowed) {
        RECT part;
        if (!IntersectRect(&part, &area, &whole) || !IntersectRect(&part, &part, &to)) continue;
        RECT cut = in;
        LONG width = to.right - to.left, height = to.bottom - to.top;
        if (from && in.right - in.left == width && in.bottom - in.top == height && !mirror_x && !mirror_y) {
            cut = {in.left + part.left - to.left, in.top + part.top - to.top, in.left + part.right - to.left,
                   in.top + part.bottom - to.top};
        } else if (from && !EqualRect(&part, &to)) {
            /* Stretch the whole picture aside, so that a clipped piece holds the same pixels as an unclipped one. */
            Surface aside(width, height, format_, 0);
            if (!aside.ready()) return DDERR_OUTOFMEMORY;
            copy_image(aside.image_, part_of(from->image_, in), {NULL, NULL}, mirror_x, mirror_y);
            RECT piece = {part.left - to.left, part.top - to.top, part.right - to.left, part.bottom - to.top};
            draw(part, &aside, piece, keys, color, false, false);
            continue;
        }
        draw(part, from, cut, keys, color, mirror_x, mirror_y);
    }
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::BltBatch(LPDDBLTBATCH batch, DWORD count, DWORD)
{
    if (!batch) return DDERR_INVALIDPARAMS;
    HRESULT result = DD_OK;
    for (DWORD i = 0; i < count && result == DD_OK; ++i)
        result = Blt(batch[i].lprDest, batch[i].lpDDSSrc, batch[i].lprSrc, batch[i].dwFlags, batch[i].lpDDBltFx);
    return result;
}

HRESULT STDMETHODCALLTYPE Surface::BltFast(DWORD x, DWORD y, LPDIRECTDRAWSURFACE source, LPRECT src, DWORD flags)
{
    Surface *from = static_cast<Surface *>(source);
    if (!from) return DDERR_INVALIDPARAMS;
    if (clipper_) return DDERR_BLTFASTCANTCLIP;
    if (busy() || from->busy()) return DDERR_SURFACEBUSY;
    if (!same_format(from->format_, format_)) return DDERR_UNSUPPORTED;
    RECT in = src ? *src : RECT{0, 0, from->image_.width, from->image_.height};
    if (!from->contains(in)) return DDERR_INVALIDRECT;
    int64_t right = (int64_t)(LONG)x + in.right - in.left, bottom = (int64_t)(LONG)y + in.bottom - in.top;
    if ((LONG)x < 0 || (LONG)y < 0 || right > image_.width || bottom > image_.height) return DDERR_INVALIDRECT;
    ColorKeys keys = {NULL, NULL};
    if ((flags & DDBLTFAST_SRCCOLORKEY) && from->has_key_[0]) keys.source = &from->key_[0];
    if ((flags & DDBLTFAST_DESTCOLORKEY) && has_key_[1]) keys.destination = &key_[1];
    if (((flags & DDBLTFAST_SRCCOLORKEY) && !keys.source) || ((flags & DDBLTFAST_DESTCOLORKEY) && !keys.destination))
        return DDERR_NOCOLORKEY;
    return draw({(LONG)x, (LONG)y, (LONG)right, (LONG)bottom}, from, in, keys, 0, false, false);
}

HRESULT STDMETHODCALLTYPE Surface::EnumAttachedSurfaces(LPVOID context, LPDDENUMSURFACESCALLBACK callback)
{
    if (!callback) return DDERR_INVALIDPARAMS;
    for (Surface *buffer : back_) {
        DDSURFACEDESC desc;
        buffer->describe(&desc);
        buffer->AddRef();
        if (callback(buffer, &desc, context) == DDENUMRET_CANCEL) break;
    }
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::Flip(LPDIRECTDRAWSURFACE target, DWORD)
{
    if (back_.empty()) return DDERR_NOTFLIPPABLE;
    if (display.primary == this && !display.exclusive) return DDERR_NOEXCLUSIVEMODE;
    size_t chosen = 0;
    while (target && chosen < back_.size() && back_[chosen] != target) ++chosen;
    if (chosen == back_.size()) return DDERR_INVALIDPARAMS;
    if (busy()) return DDERR_SURFACEBUSY;
    for (Surface *buffer : back_) {
        if (buffer->busy()) return DDERR_SURFACEBUSY;
    }
    auto swap = [](Surface *a, Surface *b) {
        std::swap(a->memory_, b->memory_);
        std::swap(a->image_, b->image_);
    };
    if (target) {
        swap(this, back_[chosen]);
    } else {
        Surface *before = this;
        for (Surface *buffer : back_) {
            swap(before, buffer);
            before = buffer;
        }
    }
    if (display.primary != this) return DD_OK;
    /* The new picture appears at the next frame, and drawing waits for that. Games keep time by it. */
    display_wait_frame();
    kit_display_changed(true);
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::GetAttachedSurface(LPDDSCAPS caps, LPDIRECTDRAWSURFACE *attached)
{
    if (!caps || !attached) return DDERR_INVALIDPARAMS;
    *attached = NULL;
    for (Surface *buffer : back_) {
        if ((buffer->caps_ & caps->dwCaps) != caps->dwCaps) continue;
        buffer->AddRef();
        *attached = buffer;
        return DD_OK;
    }
    return DDERR_NOTFOUND;
}

HRESULT STDMETHODCALLTYPE Surface::GetCaps(LPDDSCAPS caps)
{
    if (!caps) return DDERR_INVALIDPARAMS;
    caps->dwCaps = caps_;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::GetClipper(LPDIRECTDRAWCLIPPER *clipper)
{
    if (!clipper) return DDERR_INVALIDPARAMS;
    *clipper = clipper_;
    if (!clipper_) return DDERR_NOCLIPPERATTACHED;
    clipper_->AddRef();
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::SetClipper(LPDIRECTDRAWCLIPPER clipper)
{
    if (!clipper && !clipper_) return DDERR_NOCLIPPERATTACHED;
    if (clipper) clipper->AddRef();
    if (clipper_) clipper_->Release();
    clipper_ = static_cast<Clipper *>(clipper);
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::GetColorKey(DWORD flags, LPDDCOLORKEY key)
{
    int which = flags & DDCKEY_DESTBLT ? 1 : 0;
    if (!key || !(flags & (DDCKEY_SRCBLT | DDCKEY_DESTBLT))) return DDERR_INVALIDPARAMS;
    if (!has_key_[which]) return DDERR_NOCOLORKEY;
    *key = key_[which];
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::SetColorKey(DWORD flags, LPDDCOLORKEY key)
{
    if (flags & (DDCKEY_SRCOVERLAY | DDCKEY_DESTOVERLAY)) return DDERR_NOOVERLAYHW;
    if (!(flags & (DDCKEY_SRCBLT | DDCKEY_DESTBLT))) return DDERR_INVALIDPARAMS;
    int which = flags & DDCKEY_DESTBLT ? 1 : 0;
    has_key_[which] = key != NULL;
    if (!key) return DD_OK;
    key_[which] = *key;
    /* Without this flag the key is one colour and the high value is not looked at. */
    if (!(flags & DDCKEY_COLORSPACE)) key_[which].dwColorSpaceHighValue = key->dwColorSpaceLowValue;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::GetPalette(LPDIRECTDRAWPALETTE *palette)
{
    if (!palette) return DDERR_INVALIDPARAMS;
    *palette = palette_;
    if (!palette_) return DDERR_NOPALETTEATTACHED;
    palette_->AddRef();
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::SetPalette(LPDIRECTDRAWPALETTE palette)
{
    if (format_.bits != 8) return DDERR_INVALIDPIXELFORMAT;
    if (!palette && !palette_) return DDERR_NOPALETTEATTACHED;
    if (palette) palette->AddRef();
    if (palette_) palette_->Release();
    palette_ = static_cast<Palette *>(palette);
    changed({0, 0, image_.width, image_.height});
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::GetPixelFormat(LPDDPIXELFORMAT format)
{
    if (!format) return DDERR_INVALIDPARAMS;
    describe_format(format_, format);
    return DD_OK;
}

void Surface::describe(DDSURFACEDESC *out) const
{
    memset(out, 0, sizeof *out);
    out->dwSize = sizeof *out;
    out->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_PITCH;
    out->dwWidth = (DWORD)image_.width;
    out->dwHeight = (DWORD)image_.height;
    out->lPitch = image_.pitch;
    out->ddsCaps.dwCaps = caps_;
    describe_format(format_, &out->ddpfPixelFormat);
    if (!back_.empty()) out->dwFlags |= DDSD_BACKBUFFERCOUNT, out->dwBackBufferCount = (DWORD)back_.size();
    if (has_key_[0]) out->dwFlags |= DDSD_CKSRCBLT, out->ddckCKSrcBlt = key_[0];
    if (has_key_[1]) out->dwFlags |= DDSD_CKDESTBLT, out->ddckCKDestBlt = key_[1];
}

bool Surface::matches(const DDSURFACEDESC &wanted) const
{
    DDSURFACEDESC have;
    PixelFormat format;
    describe(&have);
    DWORD flags = wanted.dwFlags;
    auto same_key = [](const DDCOLORKEY &a, const DDCOLORKEY &b) {
        return a.dwColorSpaceLowValue == b.dwColorSpaceLowValue && a.dwColorSpaceHighValue == b.dwColorSpaceHighValue;
    };
    if (flags & ~have.dwFlags) return false;
    if (flags & DDSD_CAPS && wanted.ddsCaps.dwCaps & ~have.ddsCaps.dwCaps) return false;
    if (flags & DDSD_WIDTH && wanted.dwWidth != have.dwWidth) return false;
    if (flags & DDSD_HEIGHT && wanted.dwHeight != have.dwHeight) return false;
    if (flags & DDSD_PITCH && wanted.lPitch != have.lPitch) return false;
    if (flags & DDSD_BACKBUFFERCOUNT && wanted.dwBackBufferCount != have.dwBackBufferCount) return false;
    if (flags & DDSD_CKSRCBLT && !same_key(wanted.ddckCKSrcBlt, have.ddckCKSrcBlt)) return false;
    if (flags & DDSD_CKDESTBLT && !same_key(wanted.ddckCKDestBlt, have.ddckCKDestBlt)) return false;
    return !(flags & DDSD_PIXELFORMAT) || (format_from(&wanted.ddpfPixelFormat, &format) && same_format(format, format_));
}

HRESULT STDMETHODCALLTYPE Surface::GetSurfaceDesc(LPDDSURFACEDESC desc)
{
    if (!desc || desc->dwSize != sizeof *desc) return DDERR_INVALIDPARAMS;
    describe(desc);
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::Lock(LPRECT rect, LPDDSURFACEDESC desc, DWORD, HANDLE)
{
    if (!desc || desc->dwSize != sizeof *desc) return DDERR_INVALIDPARAMS;
    if (rect && !contains(*rect)) return DDERR_INVALIDRECT;
    if (busy()) return DDERR_SURFACEBUSY;
    describe(desc);
    desc->dwFlags |= DDSD_LPSURFACE;
    desc->lpSurface = rect ? part_of(image_, *rect).pixels : image_.pixels;
    locked_ = true;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::Unlock(LPVOID)
{
    if (!locked_) return DDERR_NOTLOCKED;
    locked_ = false;
    changed({0, 0, image_.width, image_.height});
    return DD_OK;
}

/* GDI here draws on 32-bit bitmaps, so a surface is lent as one and what was drawn comes back in its own format. */
HRESULT STDMETHODCALLTYPE Surface::GetDC(HDC *dc)
{
    if (!dc) return DDERR_INVALIDPARAMS;
    if (dc_) return DDERR_DCALREADYCREATED;
    if (locked_) return DDERR_SURFACEBUSY;
    uint32_t *pixels;
    int width, height, stride;
    HBITMAP bitmap = kit_create_bitmap32(image_.width, image_.height);
    HDC made = bitmap ? CreateCompatibleDC(NULL) : NULL;
    if (!made || !kit_bitmap_pixels(bitmap, &pixels, &width, &height, &stride)) {
        if (made) DeleteDC(made);
        if (bitmap) DeleteObject(bitmap);
        return DDERR_CANTCREATEDC;
    }
    image_to_rgb(image_, format_, palette(), pixels, stride);
    dc_before_.resize((size_t)width * (size_t)height);
    for (int y = 0; y < height; ++y) memcpy(&dc_before_[(size_t)y * (size_t)width], pixels + (ptrdiff_t)y * stride, (size_t)width * 4);
    dc_old_ = SelectObject(made, bitmap);
    dc_bitmap_ = bitmap;
    *dc = dc_ = made;
    return DD_OK;
}

HRESULT STDMETHODCALLTYPE Surface::ReleaseDC(HDC dc)
{
    if (!dc_ || dc != dc_) return DDERR_NODC;
    uint32_t *pixels;
    int width, height, stride;
    if (kit_bitmap_pixels(dc_bitmap_, &pixels, &width, &height, &stride)) {
        std::vector<uint32_t> after((size_t)width * (size_t)height);
        for (int y = 0; y < height; ++y) memcpy(&after[(size_t)y * (size_t)width], pixels + (ptrdiff_t)y * stride, (size_t)width * 4);
        image_from_rgb(image_, format_, palette(), after.data(), dc_before_.data(), width);
    }
    SelectObject(dc_, dc_old_);
    DeleteDC(dc_);
    DeleteObject(dc_bitmap_);
    dc_before_.clear();
    dc_ = NULL, dc_bitmap_ = NULL, dc_old_ = NULL;
    changed({0, 0, image_.width, image_.height});
    return DD_OK;
}
