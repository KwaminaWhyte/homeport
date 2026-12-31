/* Device-independent bitmaps: pixels that a program holds in its own memory, in every form that Windows takes. */
#ifndef KIT_DIB_H
#define KIT_DIB_H

#include "kit.h"

typedef struct KitDib {
    int width, height, depth;
    bool top_down;
    size_t stride;
    const uint8_t *bits;
    uint32_t masks[3];
    bool masked;           /* the program named them */
    bool as_shown;         /* 32 bits, and in the order of the kit's own bitmaps */
    unsigned color_count;  /* 0 above 8 bits */
    uint32_t colors[256];  /* 0x00RRGGBB */
    void *own;             /* runs made plain */
} KitDib;

/* The colors of DIB_PAL_COLORS come from the DC's palette. Without bits only the form is looked at. False: SetLastError is done. */
bool kit_dib_open(KitDib *dib, HDC dc, const BITMAPINFO *info, const void *bits, UINT usage);
void kit_dib_close(KitDib *dib);
size_t kit_dib_bits_at(const BITMAPINFO *info, UINT usage); /* where the pixels begin, when they follow the colors */
/* Pixels as 0x00RRGGBB. `row` counts as in memory. */
void kit_dib_read(const KitDib *dib, int row, int x, int count, uint32_t *out);

static inline size_t kit_dib_stride(int width, int depth) { return ((size_t)width * (size_t)depth + 31) / 32 * 4; }

#endif
