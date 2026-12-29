#include "ddraw_kit.h"

#include <algorithm>

std::vector<Surface *> owned_surfaces;

void Surface::lose_memory()
{
    if (dc_) {
        SelectObject(dc_, dc_old_);
        DeleteDC(dc_);
        DeleteObject(dc_bitmap_);
        dc_ = NULL;
    }
    Memory none;
    memory_.swap(none);
    image_ = {NULL, 0, 0, 0, shape_.format.bits};
    locks_.clear();
    free_all_private();
}

/* The last reference went. What belongs to a root goes with it, however many references are left: one that the program still
 * holds has lost its memory, and only remains for the program to let go of. */
void Surface::retire()
{
    if (display.primary == this) {
        display.primary = NULL;
        if (display.exclusive) kit_display_changed(false);
    }
    if (attached_to_) attached_to_->forget(this); /* the program let go once too often */
    belong_to(NULL);
    while (!attached_.empty()) drop_attached(attached_.size() - 1);
    for (Surface *own : own_) {
        while (!own->attached_.empty()) own->drop_attached(own->attached_.size() - 1);
    }
    for (Surface *own : own_) {
        own->root_ = NULL;
        own->lose_memory();
        if (!own->references_) delete own;
    }
    delete this;
}

/* One that belongs to a root lives as long as that does. */
ULONG Surface::release()
{
    ULONG left = references_ ? --references_ : 0;
    if (!left && !root_) retire();
    return left;
}

void Surface::belong_to(DirectDraw *owner)
{
    DirectDraw *before = owner_;
    if (owner_) owned_surfaces.erase(std::find(owned_surfaces.begin(), owned_surfaces.end(), this));
    owner_ = owner;
    if (owner_) owned_surfaces.push_back(this);
    for (Surface *own : own_) own->belong_to(owner);
    if (root_ || version_ < 4) return;
    if (owner) owner->hold();
    if (before) before->let_go();
}

/* Documented as the interface that made the surface. */
HRESULT Surface::get_draw(LPVOID *draw) const
{
    if (!draw) return DDERR_INVALIDPARAMS;
    *draw = owner_ ? owner_->view(version_) : NULL;
    if (!owner_) return DDERR_INVALIDOBJECT;
    owner_->add_ref();
    return DD_OK;
}

const PALETTEENTRY *Surface::palette() const
{
    const Surface *owner = palette_ ? this : root_ && root_->palette_ ? root_ : display.primary;
    return owner && owner->palette_ ? owner->palette_->colors : NULL;
}

HRESULT Surface::get_clipper(LPDIRECTDRAWCLIPPER *clipper) const
{
    if (!clipper) return DDERR_INVALIDPARAMS;
    *clipper = clipper_;
    if (!clipper_) return DDERR_NOCLIPPERATTACHED;
    clipper_->AddRef();
    return DD_OK;
}

HRESULT Surface::set_clipper(LPDIRECTDRAWCLIPPER clipper)
{
    if (!clipper && !clipper_) return DDERR_NOCLIPPERATTACHED;
    if (clipper) clipper->AddRef();
    if (clipper_) clipper_->Release();
    clipper_ = static_cast<Clipper *>(clipper);
    return DD_OK;
}

HRESULT Surface::get_color_key(DWORD flags, LPDDCOLORKEY key) const
{
    int which = flags & DDCKEY_DESTBLT ? 1 : 0;
    if (!key || !(flags & (DDCKEY_SRCBLT | DDCKEY_DESTBLT))) return DDERR_INVALIDPARAMS;
    if (!has_key_[which]) return DDERR_NOCOLORKEY;
    *key = key_[which];
    return DD_OK;
}

HRESULT Surface::set_color_key(DWORD flags, const DDCOLORKEY *key)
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

HRESULT Surface::get_palette(LPDIRECTDRAWPALETTE *palette) const
{
    if (!palette) return DDERR_INVALIDPARAMS;
    *palette = palette_;
    if (!palette_) return DDERR_NOPALETTEATTACHED;
    palette_->AddRef();
    return DD_OK;
}

HRESULT Surface::set_palette(LPDIRECTDRAWPALETTE palette)
{
    if (!has_palette(shape_.format)) return DDERR_INVALIDPIXELFORMAT;
    if (!palette && !palette_) return DDERR_NOPALETTEATTACHED;
    if (palette) palette->AddRef();
    if (palette_) palette_->Release();
    palette_ = static_cast<Palette *>(palette);
    changed(whole());
    return DD_OK;
}

HRESULT Surface::get_pixel_format(LPDDPIXELFORMAT format) const
{
    if (!format) return DDERR_INVALIDPARAMS;
    describe_format(shape_.format, format);
    return DD_OK;
}

void Surface::describe(DDSURFACEDESC2 *out, int version) const
{
    memset(out, 0, sizeof *out);
    out->dwSize = sizeof *out;
    out->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | (shape_.format.fourcc ? DDSD_LINEARSIZE : DDSD_PITCH);
    out->dwWidth = (DWORD)shape_.width;
    out->dwHeight = (DWORD)shape_.height;
    out->lPitch = shape_.format.fourcc ? image_.pitch * ((shape_.height + 3) / 4) : image_.pitch;
    out->ddsCaps = shape_.caps;
    describe_format(shape_.format, &out->ddpfPixelFormat);
    if (shape_.levels) out->dwFlags |= DDSD_MIPMAPCOUNT, out->dwMipMapCount = shape_.levels;
    if (version < 4 && shape_.format.flags & DDPF_ZBUFFER) { /* the later description has no place for it */
        out->dwFlags |= DDSD_ZBUFFERBITDEPTH;
        out->dwMipMapCount = shape_.z_bits ? shape_.z_bits : shape_.format.bits;
    }
    if (shape_.caps.dwCaps & DDSCAPS_FRONTBUFFER && !root_) {
        size_t buffers = flip_chain().size();
        if (buffers) out->dwFlags |= DDSD_BACKBUFFERCOUNT, out->dwBackBufferCount = (DWORD)buffers;
    }
    if (has_key_[0]) out->dwFlags |= DDSD_CKSRCBLT, out->ddckCKSrcBlt = key_[0];
    if (has_key_[1]) out->dwFlags |= DDSD_CKDESTBLT, out->ddckCKDestBlt = key_[1];
}

bool Surface::matches(const DDSURFACEDESC2 &wanted, int version) const
{
    DDSURFACEDESC2 have;
    PixelFormat format;
    describe(&have, version);
    DWORD flags = wanted.dwFlags;
    auto same_key = [](const DDCOLORKEY &a, const DDCOLORKEY &b) {
        return a.dwColorSpaceLowValue == b.dwColorSpaceLowValue && a.dwColorSpaceHighValue == b.dwColorSpaceHighValue;
    };
    if (flags & ~have.dwFlags) return false;
    if (flags & DDSD_CAPS && wanted.ddsCaps.dwCaps & ~have.ddsCaps.dwCaps) return false;
    if (flags & DDSD_CAPS && wanted.ddsCaps.dwCaps2 & ~have.ddsCaps.dwCaps2) return false;
    if (flags & DDSD_WIDTH && wanted.dwWidth != have.dwWidth) return false;
    if (flags & DDSD_HEIGHT && wanted.dwHeight != have.dwHeight) return false;
    if (flags & (DDSD_PITCH | DDSD_LINEARSIZE) && wanted.lPitch != have.lPitch) return false;
    if (flags & DDSD_BACKBUFFERCOUNT && wanted.dwBackBufferCount != have.dwBackBufferCount) return false;
    if (flags & (DDSD_MIPMAPCOUNT | DDSD_ZBUFFERBITDEPTH) && wanted.dwMipMapCount != have.dwMipMapCount) return false;
    if (flags & DDSD_CKSRCBLT && !same_key(wanted.ddckCKSrcBlt, have.ddckCKSrcBlt)) return false;
    if (flags & DDSD_CKDESTBLT && !same_key(wanted.ddckCKDestBlt, have.ddckCKDestBlt)) return false;
    return !(flags & DDSD_PIXELFORMAT) || (format_from(&wanted.ddpfPixelFormat, &format) && same_format(format, shape_.format));
}
