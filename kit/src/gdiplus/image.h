/* A picture of GDI+, for the files here. */
#ifndef KIT_GDIPLUS_IMAGE_H
#define KIT_GDIPLUS_IMAGE_H

#include <gdiplusflat.h>

#include <cstddef>
#include <vector>

struct GpImage {
    INT width = 0, height = 0, stride = 0;
    PixelFormat format = 0;
    BYTE *first = nullptr;       /* the first row: in `own`, or in the program's memory */
    std::vector<BYTE> own, lent; /* lent: what LockBits gave in another format */
    bool locked = false;
    UINT flags = 0;
    GpRect part = {};

    BYTE *at(INT x, INT y) const { return first + (ptrdiff_t)y * stride + (ptrdiff_t)x * (format >> 8 & 0xff) / 8; }
};

bool kit_gdiplus_started();
void kit_gdiplus_row(const BYTE *from, PixelFormat is, BYTE *to, PixelFormat wanted, INT count);
GpStatus kit_gdiplus_from_file(const void *file, size_t bytes, GpImage **out);
/* The picture as a file of the wanted kind. */
GpStatus kit_gdiplus_to_file(GpImage *image, const CLSID *wanted, const EncoderParameters *parameters, std::vector<uint8_t> &file);

#endif
