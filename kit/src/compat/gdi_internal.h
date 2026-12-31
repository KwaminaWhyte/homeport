#ifndef RR95_COMPAT_GDI_INTERNAL_H
#define RR95_COMPAT_GDI_INTERNAL_H

#include "gdi_native.h"

enum { GDI_MAGIC = 0x49444752u, GDI_MAX_SAVES = 64 };

struct RRGdiObject {
    uint32_t magic;
    uint8_t kind;
    bool stock, doomed, counted;
    uint32_t uses;
};

typedef struct GdiRects {
    int count, capacity;
    RRGdiRect *rects;
    RRGdiRect box;
} GdiRects;

typedef struct GdiBitmap {
    RRGdiObject base;
    int32_t width, height, stride;
    uint16_t bpp;
    bool top_down, owns;
    void (*give)(void *bits); /* takes back bits that were lent, in place of free */
    bool two_colors; /* a monochrome one, of 32 bits: only black and white */
    bool drawn; /* something was drawn since gdi_take_drawn */
    uint8_t *bits;
    uint32_t masks[3];
    uint8_t colors[256][4];
    uint32_t color_count;
} GdiBitmap;

typedef struct GdiFont {
    RRGdiObject base;
    RRGdiLogFont log;
} GdiFont;

typedef struct GdiBrush {
    RRGdiObject base;
    bool hollow;
    uint32_t color;
    int style, hatch; /* BS_ and HS_ values */
    int32_t width, height;
    uint32_t *tile; /* of a pattern brush: 0x00RRGGBB, or 0 and 1 when two_colors */
    bool two_colors;
} GdiBrush;

typedef struct GdiPen {
    RRGdiObject base;
    int style, width; /* style: what ExtCreatePen took too, such as its ends and joins */
    uint32_t color;
} GdiPen;

typedef struct GdiPalette {
    RRGdiObject base;
    uint32_t count;
    uint8_t (*entries)[4]; /* red, green, blue, flags */
} GdiPalette;

typedef struct GdiRegion {
    RRGdiObject base;
    GdiRects area;
} GdiRegion;

typedef struct GdiState {
    GdiBitmap *bitmap;
    GdiFont *font;
    GdiBrush *brush;
    GdiPen *pen;
    GdiPalette *palette;
    uint32_t text_color, bk_color, text_align;
    int bk_mode, map_mode;
    RRGdiPoint window_org, window_ext, viewport_org, viewport_ext;
    GdiRects clip;
    bool clipped;
    RRGdiPoint position, brush_org;
    int rop2, poly_mode, arc_direction, stretch_mode;
} GdiState;

typedef struct GdiDC {
    RRGdiObject base;
    GdiState state;
    GdiState saved[GDI_MAX_SAVES];
    int saved_count;
    unsigned dash_at; /* how many points of a dashed line are drawn */
} GdiDC;

/* Glyph quality classes. GDI draws text aliased on 8-bit targets and antialiased with the 4-bit gray
 * levels on deeper ones. The system class is a default-quality font on a 16- or 32-bit target, which
 * Windows draws with ClearType: its metrics are Windows' own, its glyphs the gray ones. */
enum { GDI_MONO = 0, GDI_GRAY = 1, GDI_SYSTEM = 2 };

typedef struct GdiGlyph {
    int16_t left, top;
    uint16_t width, height;
    const uint8_t *levels;
} GdiGlyph;

typedef struct GdiRealFont GdiRealFont;

typedef struct GdiFontKey {
    RRGdiLogFont log;
    uint8_t quality_class;
    int32_t scale_num, scale_den;
} GdiFontKey;

const GdiRealFont *gdi_realize(const GdiFontKey *key);
const RRGdiTextMetrics *gdi_font_metrics(const GdiRealFont *font);
const RRGdiTextMetrics *gdi_font_logical_metrics(const GdiRealFont *font);
/* A letter is its byte, or its two bytes with the first above the second, in the program's page. */
unsigned gdi_letter_at(const char *text, int available, int *size);
int gdi_font_advance(const GdiRealFont *font, unsigned letter);
int gdi_font_extent(const GdiRealFont *font, unsigned letter);
int gdi_font_kerning(const GdiRealFont *font, uint8_t left, uint8_t right);
const GdiGlyph *gdi_font_glyph(const GdiRealFont *font, unsigned letter);
void gdi_font_overhang(const GdiRealFont *font, unsigned letter, int *left, int *right);
bool gdi_font_gray(const GdiRealFont *font);
void gdi_log(const char *format, ...);

/* gdi_handles.c */
void gdi_remember(const void *handle);
void gdi_forget(const void *handle);
bool gdi_known(const void *handle);

GdiDC *gdi_dc(const void *handle);
void *gdi_typed(const void *handle, int kind); /* NULL when it is something else */
bool gdi_take_drawn(void *bitmap);
extern bool gdi_for_system; /* set while the window layer makes something for itself */
const GdiRealFont *gdi_dc_font(GdiDC *dc);
void gdi_key_for(const GdiDC *dc, GdiFontKey *key);
int32_t gdi_scale_x(const GdiState *state, int32_t value);
int32_t gdi_scale_y(const GdiState *state, int32_t value);
int32_t gdi_unscale_x(const GdiState *state, int32_t value);
RRGdiPoint gdi_to_device(const GdiState *state, int32_t x, int32_t y);
RRGdiRect gdi_rect_to_device(const GdiState *state, const RRGdiRect *rect);
bool gdi_mapped(const GdiState *state);
uint32_t gdi_device_color(const GdiBitmap *bitmap, uint32_t color);
uint32_t gdi_kept_color(uint32_t color);                    /* what a pen or brush remembers: a number in the palette stays one until it draws */
uint32_t gdi_plain_color(const GdiDC *dc, uint32_t color); /* 0x00BBGGRR, with PALETTEINDEX looked up in the DC's palette */
extern const uint8_t gdi_system_colors[20][4];
void gdi_fill_device(GdiDC *dc, RRGdiRect area, uint32_t color, const RRGdiRect *limit);
void gdi_put_coverage(GdiDC *dc, const RRGdiRect *area, const uint8_t *levels, int stride, bool gray,
                      uint32_t color, const RRGdiRect *limit);

void gdi_rects_free(GdiRects *rects);
bool gdi_rects_set(GdiRects *rects, const RRGdiRect *rect);
bool gdi_rects_copy(GdiRects *out, const GdiRects *in);
bool gdi_rects_combine(GdiRects *out, const GdiRects *a, const GdiRects *b, int mode);
bool gdi_rects_gather(GdiRects *out, const RRGdiRect *rects, int count); /* in any order */
void gdi_rects_move(GdiRects *rects, int32_t dx, int32_t dy);
bool gdi_rects_touch(const GdiRects *rects, const RRGdiRect *with);
int gdi_region_type(const GdiRects *rects);
int gdi_combine_clip(GdiState *state, const GdiRects *area, int mode);

void *gdi_new(size_t size, int kind); /* an object with its header, or NULL when the program's share is used up */

/* gdi_pixels.c */
typedef void (*GdiSpanFn)(GdiDC *dc, const RRGdiRect *span, void *context);
void gdi_for_clipped(GdiDC *dc, RRGdiRect area, const RRGdiRect *limit, GdiSpanFn fn, void *context);
uint32_t gdi_get_pixel(const GdiBitmap *bitmap, int32_t x, int32_t y); /* as the bitmap stores it */
void gdi_put_pixel(const GdiBitmap *bitmap, int32_t x, int32_t y, uint32_t value);
uint32_t gdi_all_bits(const GdiBitmap *bitmap); /* those that a color uses in one pixel */
uint32_t gdi_device_rgb(const GdiBitmap *bitmap, uint32_t pixel); /* 0x00RRGGBB */

/* gdi_paint.c: areas in device coordinates. */
void gdi_paint_brush(GdiDC *dc, RRGdiRect area, const GdiBrush *brush, unsigned rop); /* rop: the low 4 bits are for (P, D) = 00, 01, 10, 11 */
void gdi_paint_pen(GdiDC *dc, RRGdiRect area); /* with the pen's color and the DC's ROP2 */
void gdi_paint_color(GdiDC *dc, RRGdiRect area, uint32_t color); /* the same with another color */
uint32_t gdi_mix(unsigned rop, uint32_t pattern, uint32_t dest);
uint32_t gdi_mix3(unsigned rop, uint32_t pattern, uint32_t source, uint32_t dest);
bool gdi_brush_at(const GdiDC *dc, const GdiBrush *brush, int32_t x, int32_t y, uint32_t *color); /* a COLORREF; false: nothing is painted there */
void gdi_line(GdiDC *dc, RRGdiPoint a, RRGdiPoint b); /* without the last point when the pen is thin */
int32_t gdi_pen_width(const GdiDC *dc); /* in the device's points */

static inline void put32(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)value;
    out[1] = (uint8_t)(value >> 8);
    out[2] = (uint8_t)(value >> 16);
    out[3] = (uint8_t)(value >> 24);
}

#endif
