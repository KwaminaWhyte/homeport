/* Painting with brushes and pens: solid, hatched and pattern brushes, and the raster operations that mix them with what is there. */
#include "gdi_internal.h"

#include <stddef.h>

/* rop's low 4 bits are the result for each pair of pattern and destination bits, 00 first. */
uint32_t gdi_mix(unsigned rop, uint32_t pattern, uint32_t dest)
{
    uint32_t out = 0;
    if (rop & 1) out |= ~pattern & ~dest;
    if (rop & 2) out |= ~pattern & dest;
    if (rop & 4) out |= pattern & ~dest;
    if (rop & 8) out |= pattern & dest;
    return out;
}

/* The same with a source between the two: the 8 bits in the middle of a raster operation's number. */
uint32_t gdi_mix3(unsigned rop, uint32_t pattern, uint32_t source, uint32_t dest)
{
    unsigned without = (rop & 3) | (rop >> 2 & 0xc), with = (rop >> 2 & 3) | (rop >> 4 & 0xc);
    return (~source & gdi_mix(without, pattern, dest)) | (source & gdi_mix(with, pattern, dest));
}

static int32_t wrapped(int32_t value, int32_t size)
{
    int32_t rest = value % size;
    return rest < 0 ? rest + size : rest;
}

static bool hatched(int hatch, int32_t x, int32_t y)
{
    switch (hatch) {
    case 0: return y == 3;                   /* HS_HORIZONTAL */
    case 1: return x == 3;                   /* HS_VERTICAL */
    case 2: return x == y;                   /* HS_FDIAGONAL */
    case 3: return x == 7 - y;               /* HS_BDIAGONAL */
    case 4: return x == 3 || y == 3;         /* HS_CROSS */
    default: return x == y || x == 7 - y;    /* HS_DIAGCROSS */
    }
}

bool gdi_brush_at(const GdiDC *dc, const GdiBrush *brush, int32_t x, int32_t y, uint32_t *color)
{
    if (brush->hollow) return false;
    *color = gdi_plain_color(dc, brush->color);
    if (!brush->style) return true;
    x -= dc->state.brush_org.x, y -= dc->state.brush_org.y;
    if (!brush->tile) {
        if (hatched(brush->hatch, wrapped(x, 8), wrapped(y, 8))) return true;
        *color = gdi_plain_color(dc, dc->state.bk_color);
        return dc->state.bk_mode == RR_GDI_OPAQUE;
    }
    uint32_t value = brush->tile[(size_t)wrapped(y, brush->height) * (size_t)brush->width + (size_t)wrapped(x, brush->width)];
    if (brush->two_colors) *color = gdi_plain_color(dc, value ? dc->state.bk_color : dc->state.text_color);
    else *color = value >> 16 | (value & 0xff00) | (value & 255) << 16;
    return true;
}

typedef struct Paint {
    const GdiBrush *brush; /* NULL: one color */
    uint32_t value, all;
    unsigned rop;
} Paint;

static void paint_span(GdiDC *dc, const RRGdiRect *span, void *context)
{
    const Paint *paint = context;
    const GdiBitmap *bitmap = dc->state.bitmap;
    uint32_t last = 0, value = paint->value;
    bool known = false;
    for (int32_t y = span->top; y < span->bottom; ++y) {
        for (int32_t x = span->left; x < span->right; ++x) {
            uint32_t color;
            if (paint->brush) {
                if (!gdi_brush_at(dc, paint->brush, x, y, &color)) continue;
                if (!known || color != last) last = color, known = true, value = gdi_device_color(bitmap, color);
            }
            uint32_t old = gdi_get_pixel(bitmap, x, y);
            gdi_put_pixel(bitmap, x, y, (gdi_mix(paint->rop, value, old) & paint->all) | (old & ~paint->all));
        }
    }
}

static void paint(GdiDC *dc, RRGdiRect area, const GdiBrush *brush, uint32_t value, unsigned rop)
{
    const GdiBitmap *bitmap = dc->state.bitmap;
    Paint job = {brush, value, gdi_all_bits(bitmap), rop};
    if (area.left >= area.right || area.top >= area.bottom || rop == 0xa) return;
    if (rop == 0 || rop == 0xf) gdi_fill_device(dc, area, rop ? job.all : 0, NULL);
    else if (rop == 0xc && !brush) gdi_fill_device(dc, area, value, NULL);
    else gdi_for_clipped(dc, area, NULL, paint_span, &job);
}

void gdi_paint_brush(GdiDC *dc, RRGdiRect area, const GdiBrush *brush, unsigned rop)
{
    bool needed = (rop >> 2) != (rop & 3), solid = !brush->style;
    if (needed && brush->hollow) return;
    paint(dc, area, needed && !solid ? brush : NULL, gdi_device_color(dc->state.bitmap, gdi_plain_color(dc, brush->color)), rop);
}

void gdi_paint_color(GdiDC *dc, RRGdiRect area, uint32_t color)
{
    paint(dc, area, NULL, gdi_device_color(dc->state.bitmap, gdi_plain_color(dc, color)), (unsigned)(dc->state.rop2 - 1));
}

void gdi_paint_pen(GdiDC *dc, RRGdiRect area) { gdi_paint_color(dc, area, dc->state.pen->color); }
