/* Pixels in the layouts DirectDraw surfaces use, and the copies between them. */
#ifndef KIT_DDRAW_PIXELS_H
#define KIT_DDRAW_PIXELS_H

#include <ddraw.h>

/* The masks have DDPIXELFORMAT's places, so for depth they hold the stencil's bits, the depth's mask and the stencil's mask,
 * for bumps du, dv and the brightness, and for grey pixels red is the brightness. */
struct PixelFormat {
    DWORD bits; /* of one pixel in memory, or 0 for DXT. A film's YUV pixels share some of theirs */
    DWORD red, green, blue, alpha;
    DWORD flags;  /* DDPF_RGB, with DDPF_PALETTEINDEXED8 or 4, or the one flag of another kind */
    DWORD fourcc; /* of DXT and YUV, else 0 */
};

/* An image, or a rectangle inside one. */
struct Image {
    BYTE *pixels;
    LONG pitch, width, height;
    DWORD bits;
};

/* The smallest piece of an image that has bytes of its own: one pixel, two of 4 bits, or a DXT block of 4x4. */
struct Block {
    LONG width, height, bytes;
};

struct ColorKeys {
    const DDCOLORKEY *source;      /* source pixels in this range are not copied */
    const DDCOLORKEY *destination; /* only destination pixels in this range are replaced */
    DWORD compared = 0xffffffff;   /* the bits of a pixel and of a key that count */
};

bool format_from(const DDPIXELFORMAT *in, PixelFormat *out);
PixelFormat format_of_depth(DWORD bits);
PixelFormat z_format_of_depth(DWORD bits);
void describe_format(const PixelFormat &format, DDPIXELFORMAT *out);
Block block_of(const PixelFormat &format);
/* yuv.cpp */
DWORD yuv_bits(DWORD fourcc); /* 0 for other formats */
inline bool is_planar(DWORD fourcc) { return fourcc == FOURCC_YV12 || fourcc == FOURCC_IYUV || fourcc == FOURCC_I420; }
size_t planar_size(LONG pitch, LONG height);
inline bool is_dxt(const PixelFormat &format) { return format.fourcc && !format.bits; }
/* Whether the pixels can be copied as they are. Alpha is not looked at: such copies keep the bits. */
inline bool same_format(const PixelFormat &a, const PixelFormat &b)
{
    return a.bits == b.bits && a.red == b.red && a.green == b.green && a.blue == b.blue && a.flags == b.flags && a.fourcc == b.fourcc;
}
inline bool has_palette(const PixelFormat &format) { return (format.flags & (DDPF_PALETTEINDEXED8 | DDPF_PALETTEINDEXED4)) != 0; }
inline bool is_colors(const PixelFormat &format) { return format.flags == DDPF_RGB || format.flags == (DDPF_RGB | DDPF_PALETTEINDEXED8); }

/* Alpha, and bits that the format does not use, have no part in colour keys. */
inline DWORD compared_bits(const PixelFormat &format) { return format.flags == DDPF_RGB ? format.red | format.green | format.blue : 0xffffffff; }

inline Image part_of(const Image &image, const RECT &rect)
{
    return {image.pixels + (ptrdiff_t)rect.top * image.pitch + (ptrdiff_t)rect.left * (LONG)(image.bits / 8), image.pitch,
            rect.right - rect.left, rect.bottom - rect.top, image.bits};
}

void fill_image(const Image &to, DWORD color);
/* Fills only the bits of `mask`. */
void fill_image_bits(const Image &to, DWORD value, DWORD mask);
/* Copies all of `from` over all of `to`, stretching it when their sizes differ. */
void copy_image(const Image &to, const Image &from, const ColorKeys &keys, bool mirror_x, bool mirror_y);
/* To and from the 0x00RRGGBB pixels that GDI and the screen use. */
void image_to_rgb(const Image &from, const PixelFormat &format, const PALETTEENTRY *palette, uint32_t *to, LONG stride);
void image_from_rgb(const Image &to, const PixelFormat &format, const PALETTEENTRY *palette, const uint32_t *from,
                    const uint32_t *before, LONG stride);
/* The same with alpha, which is 255 where the format has none. For colours that are not palette numbers. */
void image_to_argb(const Image &from, const PixelFormat &format, uint32_t *to);
/* From 0xAARRGGBB pixels, all of them. */
void image_from_argb(const Image &to, const PixelFormat &format, const uint32_t *from, LONG stride);

/* dxt.cpp: a whole DXT image as 0xAARRGGBB pixels, `width` of them to a row. */
void dxt_to_argb(const BYTE *blocks, LONG width, LONG height, DWORD fourcc, uint32_t *to);
/* yuv.cpp: the same for the formats of films, and a copy of a whole picture whose brightness and colours lie apart. */
void yuv_to_argb(const Image &from, DWORD fourcc, uint32_t *to);
void copy_planes(const Image &to, const Image &from);

#endif
