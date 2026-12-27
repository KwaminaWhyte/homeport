/* Pixels in the layouts DirectDraw surfaces use, and the copies between them. */
#ifndef KIT_DDRAW_PIXELS_H
#define KIT_DDRAW_PIXELS_H

#include <ddraw.h>

struct PixelFormat {
    DWORD bits; /* 8 is an index into a palette */
    DWORD red, green, blue;
};

/* An image, or a rectangle inside one. */
struct Image {
    BYTE *pixels;
    LONG pitch, width, height;
    DWORD bits;
};

struct ColorKeys {
    const DDCOLORKEY *source;      /* source pixels in this range are not copied */
    const DDCOLORKEY *destination; /* only destination pixels in this range are replaced */
};

bool format_from(const DDPIXELFORMAT *in, PixelFormat *out);
PixelFormat format_of_depth(DWORD bits);
void describe_format(const PixelFormat &format, DDPIXELFORMAT *out);
inline bool same_format(const PixelFormat &a, const PixelFormat &b)
{
    return a.bits == b.bits && a.red == b.red && a.green == b.green && a.blue == b.blue;
}

inline Image part_of(const Image &image, const RECT &rect)
{
    return {image.pixels + (ptrdiff_t)rect.top * image.pitch + (ptrdiff_t)rect.left * (LONG)(image.bits / 8), image.pitch,
            rect.right - rect.left, rect.bottom - rect.top, image.bits};
}

void fill_image(const Image &to, DWORD color);
/* Copies all of `from` over all of `to`, stretching it when their sizes differ. */
void copy_image(const Image &to, const Image &from, const ColorKeys &keys, bool mirror_x, bool mirror_y);
/* To and from the 0x00RRGGBB pixels that GDI and the screen use. */
void image_to_rgb(const Image &from, const PixelFormat &format, const PALETTEENTRY *palette, uint32_t *to, LONG stride);
void image_from_rgb(const Image &to, const PixelFormat &format, const PALETTEENTRY *palette, const uint32_t *from,
                    const uint32_t *before, LONG stride);

#endif
