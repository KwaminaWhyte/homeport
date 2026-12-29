/* Drawing on surfaces: copies and fills, locks, and GDI. */
#include "../compat/gdi_native.h"
#include "ddraw_kit.h"

void Surface::changed(const RECT &rect)
{
    touch();
    if (display.primary == this) display_changed(rect);
}

bool Surface::contains(const RECT &rect) const
{
    return rect.left >= 0 && rect.top >= 0 && rect.left < rect.right && rect.top < rect.bottom &&
           rect.right <= image_.width && rect.bottom <= image_.height;
}

/* Without a source it fills with the colour. */
void Surface::draw(const RECT &dest, const Image *source, const RECT &src, const ColorKeys &keys, DWORD color, bool mirror_x, bool mirror_y)
{
    if (source) copy_image(part_of(image_, dest), part_of(*source, src), keys, mirror_x, mirror_y);
    else fill_image(part_of(image_, dest), color);
    changed(dest);
}

/* Pixels that share bytes, as in DXT, are copied as they are, in whole blocks. */
HRESULT Surface::blt_blocks(const RECT &to, const Surface *from, const RECT &in)
{
    const Block block = block_of(shape_.format);
    if (to.right - to.left != in.right - in.left || to.bottom - to.top != in.bottom - in.top) return DDERR_UNSUPPORTED;
    auto even = [&](const RECT &rect, const Image &image) {
        return !(rect.left % block.width || rect.top % block.height || (rect.right % block.width && rect.right != image.width) ||
                 (rect.bottom % block.height && rect.bottom != image.height));
    };
    if (!even(to, image_) || !even(in, from->image_)) return DDERR_INVALIDRECT;
    size_t bytes = (size_t)((to.right - to.left + block.width - 1) / block.width) * (size_t)block.bytes;
    for (LONG y = 0; y < to.bottom - to.top; y += block.height) {
        BYTE *out = image_.pixels + (ptrdiff_t)((to.top + y) / block.height) * image_.pitch + to.left / block.width * block.bytes;
        const BYTE *row = from->image_.pixels + (ptrdiff_t)((in.top + y) / block.height) * from->image_.pitch + in.left / block.width * block.bytes;
        memmove(out, row, bytes);
    }
    changed(to);
    return DD_OK;
}

HRESULT Surface::blt(const RECT *dest, Surface *from, const RECT *src, DWORD flags, const DDBLTFX *fx)
{
    const DWORD known = DDBLT_WAIT | DDBLT_DONOTWAIT | DDBLT_ASYNC | DDBLT_COLORFILL | DDBLT_DEPTHFILL | DDBLT_KEYSRC | DDBLT_KEYDEST |
                        DDBLT_KEYSRCOVERRIDE | DDBLT_KEYDESTOVERRIDE | DDBLT_ROP | DDBLT_DDFX;
    if (flags & ~known) return DDERR_UNSUPPORTED;
    if ((flags & (DDBLT_COLORFILL | DDBLT_DEPTHFILL | DDBLT_KEYSRCOVERRIDE | DDBLT_KEYDESTOVERRIDE | DDBLT_ROP | DDBLT_DDFX)) && !fx)
        return DDERR_INVALIDPARAMS;
    if (!ready() || (from && !from->ready())) return DDERR_SURFACELOST;
    if (busy() || (from && from->busy())) return DDERR_SURFACEBUSY;

    DWORD color = flags & DDBLT_COLORFILL ? fx->dwFillColor : 0;
    bool fill = (flags & DDBLT_COLORFILL) != 0;
    if (flags & DDBLT_ROP) {
        if (fx->dwROP == BLACKNESS) fill = true, color = 0;
        else if (fx->dwROP == WHITENESS) fill = true, color = 0xffffffff;
        else if (fx->dwROP != SRCCOPY) return DDERR_NORASTEROPHW;
    }
    const PixelFormat &format = shape_.format;
    if (flags & DDBLT_DEPTHFILL) {
        if (!(format.flags & DDPF_ZBUFFER)) return DDERR_INVALIDPARAMS;
        fill = true;
    }
    if (fill) from = NULL;
    else if (!from) return DDERR_INVALIDPARAMS;
    bool decode = from && from->shape_.format.fourcc && is_colors(format) && !has_palette(format);
    if (from && !decode && !same_format(from->shape_.format, format)) return DDERR_UNSUPPORTED;

    RECT to = dest ? *dest : whole();
    RECT in = !from ? RECT{0, 0, 0, 0} : src ? *src : from->whole();
    if (from && !from->contains(in)) return DDERR_INVALIDRECT;
    if (to.left >= to.right || to.top >= to.bottom) return DDERR_INVALIDRECT;
    if (!clipper_ && !contains(to)) return DDERR_INVALIDRECT;

    ColorKeys keys = {NULL, NULL, compared_bits(format)};
    if (from && (flags & DDBLT_KEYSRCOVERRIDE)) keys.source = &fx->ddckSrcColorkey;
    else if (from && (flags & DDBLT_KEYSRC)) keys.source = from->has_key_[0] ? &from->key_[0] : NULL;
    if (from && (flags & DDBLT_KEYDESTOVERRIDE)) keys.destination = &fx->ddckDestColorkey;
    else if (from && (flags & DDBLT_KEYDEST)) keys.destination = has_key_[1] ? &key_[1] : NULL;
    if (((flags & DDBLT_KEYSRC) && !keys.source) || ((flags & DDBLT_KEYDEST) && !keys.destination)) return DDERR_NOCOLORKEY;
    DWORD effects = flags & DDBLT_DDFX ? fx->dwDDFX : 0;
    if (effects & ~(DWORD)(DDBLTFX_MIRRORLEFTRIGHT | DDBLTFX_MIRRORUPDOWN | DDBLTFX_NOTEARING)) return DDERR_NOROTATIONHW;
    bool mirror_x = effects & DDBLTFX_MIRRORLEFTRIGHT, mirror_y = effects & DDBLTFX_MIRRORUPDOWN;
    if (format.bits < 8) {
        if (!from || keys.source || keys.destination || mirror_x || mirror_y || clipper_) return DDERR_UNSUPPORTED;
        return blt_blocks(to, from, in);
    }
    if (flags & DDBLT_DEPTHFILL && format.blue) { /* the stencil stays */
        if (clipper_) return DDERR_UNSUPPORTED;
        fill_image_bits(part_of(image_, to), fx->dwFillDepth, format.green);
        changed(to);
        return DD_OK;
    }
    if (flags & DDBLT_DEPTHFILL) color = fx->dwFillDepth;

    Image source = from ? from->image_ : Image();
    std::vector<uint32_t> colors, decoded;
    if (decode) {
        colors.resize((size_t)source.width * (size_t)source.height);
        dxt_to_argb(source.pixels, source.width, source.height, from->shape_.format.fourcc, colors.data());
        LONG pitch = (source.width * (LONG)(format.bits / 8) + 3) & ~3;
        decoded.resize((size_t)pitch / 4 * (size_t)source.height);
        source = {(BYTE *)decoded.data(), pitch, source.width, source.height, format.bits};
        image_from_argb(source, format, colors.data(), source.width);
    }
    const Image *picture = from ? &source : NULL;
    if (!clipper_) {
        draw(to, picture, in, keys, color, mirror_x, mirror_y);
        return DD_OK;
    }

    std::vector<RECT> allowed;
    if (!clipper_->rects(&allowed)) return DDERR_NOCLIPLIST;
    RECT all = whole();
    for (const RECT &area : allowed) {
        RECT part;
        if (!IntersectRect(&part, &area, &all) || !IntersectRect(&part, &part, &to)) continue;
        RECT cut = in;
        LONG width = to.right - to.left, height = to.bottom - to.top;
        if (from && in.right - in.left == width && in.bottom - in.top == height && !mirror_x && !mirror_y) {
            cut = {in.left + part.left - to.left, in.top + part.top - to.top, in.left + part.right - to.left,
                   in.top + part.bottom - to.top};
        } else if (from && !EqualRect(&part, &to)) {
            /* Stretch the whole picture aside, so that a clipped piece holds the same pixels as an unclipped one. */
            LONG pitch = (width * (LONG)(format.bits / 8) + 7) & ~7;
            std::vector<BYTE> pixels((size_t)pitch * (size_t)height);
            Image aside = {pixels.data(), pitch, width, height, format.bits};
            copy_image(aside, part_of(source, in), {NULL, NULL, 0}, mirror_x, mirror_y);
            RECT piece = {part.left - to.left, part.top - to.top, part.right - to.left, part.bottom - to.top};
            draw(part, &aside, piece, keys, color, false, false);
            continue;
        }
        draw(part, picture, cut, keys, color, mirror_x, mirror_y);
    }
    return DD_OK;
}

HRESULT Surface::blt_batch(const DDBLTBATCH *batch, DWORD count)
{
    if (!batch) return DDERR_INVALIDPARAMS;
    HRESULT result = DD_OK;
    for (DWORD i = 0; i < count && result == DD_OK; ++i) /* the sources are of the version that was called */
        result = blt(batch[i].lprDest, surface_of_any(batch[i].lpDDSSrc), batch[i].lprSrc, batch[i].dwFlags, batch[i].lpDDBltFx);
    return result;
}

HRESULT Surface::blt_fast(DWORD x, DWORD y, Surface *from, const RECT *src, DWORD flags)
{
    if (!from) return DDERR_INVALIDPARAMS;
    if (clipper_) return DDERR_BLTFASTCANTCLIP;
    if (!ready() || !from->ready()) return DDERR_SURFACELOST;
    if (busy() || from->busy()) return DDERR_SURFACEBUSY;
    if (!same_format(from->shape_.format, shape_.format)) return DDERR_UNSUPPORTED;
    RECT in = src ? *src : from->whole();
    if (!from->contains(in)) return DDERR_INVALIDRECT;
    int64_t right = (int64_t)(LONG)x + in.right - in.left, bottom = (int64_t)(LONG)y + in.bottom - in.top;
    if ((LONG)x < 0 || (LONG)y < 0 || right > image_.width || bottom > image_.height) return DDERR_INVALIDRECT;
    ColorKeys keys = {NULL, NULL, compared_bits(shape_.format)};
    if ((flags & DDBLTFAST_SRCCOLORKEY) && from->has_key_[0]) keys.source = &from->key_[0];
    if ((flags & DDBLTFAST_DESTCOLORKEY) && has_key_[1]) keys.destination = &key_[1];
    if (((flags & DDBLTFAST_SRCCOLORKEY) && !keys.source) || ((flags & DDBLTFAST_DESTCOLORKEY) && !keys.destination))
        return DDERR_NOCOLORKEY;
    RECT to = {(LONG)x, (LONG)y, (LONG)right, (LONG)bottom};
    if (shape_.format.bits < 8) return keys.source || keys.destination ? DDERR_UNSUPPORTED : blt_blocks(to, from, in);
    draw(to, &from->image_, in, keys, 0, false, false);
    return DD_OK;
}

/* Several parts may be locked at a time when they do not meet. */
HRESULT Surface::lock(const RECT *rect, DDSURFACEDESC2 *desc, int version)
{
    if (!ready()) return DDERR_SURFACELOST;
    if (rect && !contains(*rect)) return DDERR_INVALIDRECT;
    if (dc_) return DDERR_SURFACEBUSY;
    RECT area = rect ? *rect : whole(), both;
    for (const Locked &other : locks_) {
        if (IntersectRect(&both, &other.rect, &area)) return DDERR_SURFACEBUSY;
    }
    const Block block = block_of(shape_.format);
    BYTE *pixels = image_.pixels + (ptrdiff_t)(area.top / block.height) * image_.pitch + (ptrdiff_t)(area.left / block.width) * block.bytes;
    describe(desc, version);
    desc->dwFlags |= DDSD_LPSURFACE;
    desc->lpSurface = pixels;
    locks_.push_back({area, pixels});
    return DD_OK;
}

HRESULT Surface::unlocked(size_t at)
{
    locks_.erase(locks_.begin() + (ptrdiff_t)at);
    changed(whole());
    return DD_OK;
}

/* With one lock there is no doubt which is meant, whatever the program names. NULL ends them all. */
HRESULT Surface::unlock(const RECT *rect)
{
    if (locks_.empty()) return DDERR_NOTLOCKED;
    if (locks_.size() == 1) return unlocked(0);
    if (!rect) locks_.resize(1);
    for (size_t i = 0; i < locks_.size(); ++i) {
        if (!rect || EqualRect(&locks_[i].rect, rect)) return unlocked(i);
    }
    return DDERR_INVALIDRECT;
}

HRESULT Surface::unlock(const void *pixels)
{
    if (locks_.empty()) return DDERR_NOTLOCKED;
    if (locks_.size() == 1) return unlocked(0);
    if (!pixels) locks_.resize(1);
    for (size_t i = 0; i < locks_.size(); ++i) {
        if (!pixels || locks_[i].pixels == pixels) return unlocked(i);
    }
    return DDERR_INVALIDRECT;
}

/* A 16-bit surface is lent as a bitmap of its own layout, as on Windows: a copy from another such bitmap then keeps every bit, and
 * programs have their own use for the one that no color needs. NULL for other surfaces. */
static HBITMAP bitmap_like(const PixelFormat &format, LONG width, LONG height)
{
    const bool wide_green = format.green == 0x07e0;
    if (format.bits != 16 || format.red != (wide_green ? 0xf800u : 0x7c00u) || (!wide_green && format.green != 0x03e0) || format.blue != 0x1f) return NULL;
    struct { BITMAPINFOHEADER header; DWORD masks[3]; } info = {};
    info.header.biSize = sizeof info.header, info.header.biWidth = width, info.header.biHeight = -height;
    info.header.biPlanes = 1, info.header.biBitCount = 16, info.header.biCompression = BI_BITFIELDS;
    info.masks[0] = format.red, info.masks[1] = format.green, info.masks[2] = format.blue;
    return CreateDIBSection(NULL, reinterpret_cast<const BITMAPINFO *>(&info), DIB_RGB_COLORS, NULL, NULL, 0);
}

static void copy_rows(BYTE *to, LONG to_pitch, const BYTE *from, LONG from_pitch, LONG bytes, LONG rows)
{
    for (LONG y = 0; y < rows; ++y) memcpy(to + (ptrdiff_t)y * to_pitch, from + (ptrdiff_t)y * from_pitch, (size_t)bytes);
}

/* Other surfaces are lent as a 32-bit bitmap, and what was drawn comes back in their own format. */
HRESULT Surface::get_dc(HDC *dc)
{
    if (!dc) return DDERR_INVALIDPARAMS;
    if (!ready()) return DDERR_SURFACELOST;
    if (dc_) return DDERR_DCALREADYCREATED;
    if (!locks_.empty()) return DDERR_SURFACEBUSY;
    if (!is_colors(shape_.format)) return DDERR_CANTCREATEDC;
    uint32_t *pixels;
    int width, height, stride;
    RRGdiBitmapInfo same;
    HBITMAP bitmap = bitmap_like(shape_.format, image_.width, image_.height);
    HDC made = bitmap ? CreateCompatibleDC(NULL) : NULL;
    if (made && rr_gdi_bitmap_info(reinterpret_cast<RRGdiObject *>(bitmap), &same)) {
        copy_rows(static_cast<BYTE *>(same.bits), same.stride, image_.pixels, image_.pitch, image_.width * 2, image_.height);
        dc_old_ = SelectObject(made, bitmap), dc_bitmap_ = bitmap, *dc = dc_ = made;
        return DD_OK;
    }
    bitmap = kit_create_bitmap32(image_.width, image_.height);
    made = bitmap ? CreateCompatibleDC(NULL) : NULL;
    if (!made || !kit_bitmap_pixels(bitmap, &pixels, &width, &height, &stride)) {
        if (made) DeleteDC(made);
        if (bitmap) DeleteObject(bitmap);
        return DDERR_CANTCREATEDC;
    }
    image_to_rgb(image_, shape_.format, palette(), pixels, stride);
    dc_before_.resize((size_t)width * (size_t)height);
    for (int y = 0; y < height; ++y) memcpy(&dc_before_[(size_t)y * (size_t)width], pixels + (ptrdiff_t)y * stride, (size_t)width * 4);
    dc_old_ = SelectObject(made, bitmap);
    dc_bitmap_ = bitmap;
    *dc = dc_ = made;
    return DD_OK;
}

HRESULT Surface::release_dc(HDC dc)
{
    if (!dc_ || dc != dc_) return DDERR_NODC;
    uint32_t *pixels;
    int width, height, stride;
    if (kit_bitmap_pixels(dc_bitmap_, &pixels, &width, &height, &stride)) {
        std::vector<uint32_t> after((size_t)width * (size_t)height);
        for (int y = 0; y < height; ++y) memcpy(&after[(size_t)y * (size_t)width], pixels + (ptrdiff_t)y * stride, (size_t)width * 4);
        image_from_rgb(image_, shape_.format, palette(), after.data(), dc_before_.data(), width);
    } else if (RRGdiBitmapInfo same; rr_gdi_bitmap_info(reinterpret_cast<RRGdiObject *>(dc_bitmap_), &same)) {
        copy_rows(image_.pixels, image_.pitch, static_cast<const BYTE *>(same.bits), same.stride, image_.width * 2, image_.height);
    }
    SelectObject(dc_, dc_old_);
    DeleteDC(dc_);
    DeleteObject(dc_bitmap_);
    dc_before_.clear();
    dc_ = NULL, dc_bitmap_ = NULL, dc_old_ = NULL;
    changed(whole());
    return DD_OK;
}
