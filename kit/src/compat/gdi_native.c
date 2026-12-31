#include "gdi_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static GdiBrush stock_brushes[6];
static GdiPen stock_pens[3];
static GdiFont stock_fonts[8];
static GdiPalette stock_palette;
static GdiBitmap stock_bitmap;
static uint8_t stock_bitmap_bits[4];
static bool stock_ready;

static void init_object(RRGdiObject *object, int kind, bool stock)
{
    object->magic = GDI_MAGIC;
    object->kind = (uint8_t)kind;
    object->stock = stock;
    object->doomed = false;
    object->uses = 0;
    gdi_remember(object);
}

/* Windows lets a program hold 10,000 of these at once. One that never gives any back stops there.
 * What the system makes for its own use does not count. */
static int live_objects;
bool gdi_for_system;

static void *new_object(size_t size)
{
    if (!gdi_for_system && live_objects >= 10000) return NULL;
    RRGdiObject *object = calloc(1, size);
    if (object) object->counted = !gdi_for_system, live_objects += object->counted;
    return object;
}

void *gdi_new(size_t size, int kind)
{
    RRGdiObject *object = new_object(size);
    if (object) init_object(object, kind, false);
    return object;
}

static void free_object(void *object)
{
    live_objects -= ((RRGdiObject *)object)->counted;
    gdi_forget(object);
    free(object);
}

static void stock_font(GdiFont *font, int32_t height, int32_t weight, uint8_t pitch, const char *face)
{
    init_object(&font->base, RR_GDI_FONT, true);
    memset(&font->log, 0, sizeof font->log);
    font->log.height = height;
    font->log.weight = weight;
    font->log.pitch_and_family = pitch;
    strncpy(font->log.face, face, RR_GDI_FACE_BYTES - 1);
}

/* The 20 colors that Windows itself uses: DEFAULT_PALETTE. */
const uint8_t gdi_system_colors[20][4] = {{0, 0, 0}, {128, 0, 0}, {0, 128, 0}, {128, 128, 0}, {0, 0, 128}, {128, 0, 128}, {0, 128, 128}, {192, 192, 192}, {192, 220, 192}, {166, 202, 240},
    {255, 251, 240}, {160, 160, 164}, {128, 128, 128}, {255, 0, 0}, {0, 255, 0}, {255, 255, 0}, {0, 0, 255}, {255, 0, 255}, {0, 255, 255}, {255, 255, 255}};

static void init_stock(void)
{
    if (stock_ready) return;
    static const uint32_t brush_colors[] = {0xffffff, 0xc0c0c0, 0x808080, 0x404040, 0x000000, 0};
    for (int i = 0; i < 6; ++i) {
        init_object(&stock_brushes[i].base, RR_GDI_BRUSH, true);
        stock_brushes[i].color = brush_colors[i];
        stock_brushes[i].hollow = i == 5;
    }
    static const uint32_t pen_colors[] = {0xffffff, 0x000000, 0};
    for (int i = 0; i < 3; ++i) {
        init_object(&stock_pens[i].base, RR_GDI_PEN, true);
        stock_pens[i].color = pen_colors[i];
        stock_pens[i].style = i == 2 ? RR_GDI_PS_NULL : RR_GDI_PS_SOLID;
        stock_pens[i].width = 0;
    }
    stock_font(&stock_fonts[0], 12, 400, 0x31, "Terminal");
    stock_font(&stock_fonts[1], 12, 400, 0x31, "Courier");
    stock_font(&stock_fonts[2], 12, 400, 0x22, "MS Sans Serif");
    stock_font(&stock_fonts[3], 16, 700, 0x22, "System");
    stock_font(&stock_fonts[4], 16, 700, 0x22, "System");
    stock_font(&stock_fonts[6], 16, 400, 0x31, "Fixedsys");
    stock_font(&stock_fonts[7], -11, 400, 0, "MS Shell Dlg");
    stock_font(&stock_fonts[5], 16, 700, 0x22, "System");
    init_object(&stock_palette.base, RR_GDI_PALETTE, true);
    static uint8_t system_colors[20][4]; /* a program may change them */
    memcpy(system_colors, gdi_system_colors, sizeof system_colors);
    stock_palette.entries = system_colors, stock_palette.count = 20;
    init_object(&stock_bitmap.base, RR_GDI_BITMAP, true);
    stock_bitmap.width = stock_bitmap.height = 1;
    stock_bitmap.stride = 4;
    stock_bitmap.bpp = 1;
    stock_bitmap.bits = stock_bitmap_bits;
    stock_bitmap.color_count = 2;
    memset(stock_bitmap.colors[1], 255, 3);
    stock_ready = true;
}

int rr_gdi_object_kind(const void *handle)
{
    const RRGdiObject *object = handle;
    if (!gdi_known(object) || object->magic != GDI_MAGIC || object->doomed) return 0;
    return object->kind;
}

GdiDC *gdi_dc(const void *handle)
{
    int kind = rr_gdi_object_kind(handle);
    return kind == RR_GDI_DC || kind == RR_GDI_MEMDC ? (GdiDC *)handle : NULL;
}

void *gdi_typed(const void *handle, int kind)
{
    return rr_gdi_object_kind(handle) == kind ? (void *)handle : NULL;
}

static void reset_state(GdiState *state)
{
    init_stock();
    memset(state, 0, sizeof *state);
    state->bitmap = &stock_bitmap;
    state->font = &stock_fonts[3];
    state->brush = &stock_brushes[0];
    state->pen = &stock_pens[1];
    state->palette = &stock_palette;
    state->text_color = 0;
    state->bk_color = 0xffffff;
    state->bk_mode = RR_GDI_OPAQUE;
    state->map_mode = RR_GDI_MM_TEXT;
    state->window_ext = (RRGdiPoint){1, 1};
    state->viewport_ext = (RRGdiPoint){1, 1};
    state->rop2 = 13; /* R2_COPYPEN */
    state->poly_mode = state->arc_direction = state->stretch_mode = 1; /* ALTERNATE, AD_COUNTERCLOCKWISE, BLACKONWHITE */
}

static void use(RRGdiObject *object) { if (object) ++object->uses; }

static void destroy(RRGdiObject *object);

static void release(RRGdiObject *object)
{
    if (!object || object->stock) return;
    if (object->uses) --object->uses;
    if (!object->uses && object->doomed) destroy(object);
}

static void hold_state(GdiState *state)
{
    use(&state->bitmap->base);
    use(&state->font->base);
    use(&state->brush->base);
    use(&state->pen->base);
    use(&state->palette->base);
}

static void drop_state(GdiState *state)
{
    release(&state->bitmap->base);
    release(&state->font->base);
    release(&state->brush->base);
    release(&state->pen->base);
    release(&state->palette->base);
    gdi_rects_free(&state->clip);
}

RRGdiObject *rr_gdi_create_dc(void)
{
    GdiDC *dc = new_object(sizeof *dc);
    if (!dc) return NULL;
    init_object(&dc->base, RR_GDI_MEMDC, false);
    reset_state(&dc->state);
    return &dc->base;
}

bool rr_gdi_delete_dc(RRGdiObject *handle)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return false;
    while (dc->saved_count) drop_state(&dc->saved[--dc->saved_count]);
    GdiState state = dc->state;
    dc->base.magic = 0;
    free_object(dc);
    release(&state.bitmap->base);
    release(&state.font->base);
    release(&state.brush->base);
    release(&state.pen->base);
    release(&state.palette->base);
    gdi_rects_free(&state.clip);
    return true;
}

RRGdiObject *rr_gdi_create_dib(int32_t width, int32_t height, uint16_t bpp, const uint32_t masks[3],
                               const uint8_t *colors, uint32_t color_count, void **bits)
{
    if (bits) *bits = NULL;
    if (!width || !height || width < 0 || width > 32768 || height == INT32_MIN || (height < 0 ? -height : height) > 32768)
        return NULL;
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) return NULL;
    GdiBitmap *bitmap = new_object(sizeof *bitmap);
    if (!bitmap) return NULL;
    init_object(&bitmap->base, RR_GDI_BITMAP, false);
    bitmap->width = width;
    bitmap->top_down = height < 0;
    bitmap->height = height < 0 ? -height : height;
    bitmap->bpp = bpp;
    bitmap->stride = ((width * bpp + 31) / 32) * 4;
    bitmap->bits = calloc((size_t)bitmap->stride, (size_t)bitmap->height);
    bitmap->owns = true;
    if (!bitmap->bits) {
        free_object(bitmap);
        return NULL;
    }
    if (bpp == 16) {
        bitmap->masks[0] = masks ? masks[0] : 0x7c00;
        bitmap->masks[1] = masks ? masks[1] : 0x03e0;
        bitmap->masks[2] = masks ? masks[2] : 0x001f;
    } else if (bpp == 32) {
        bitmap->masks[0] = masks ? masks[0] : 0xff0000;
        bitmap->masks[1] = masks ? masks[1] : 0x00ff00;
        bitmap->masks[2] = masks ? masks[2] : 0x0000ff;
    }
    if (bpp <= 8) {
        bitmap->color_count = 1u << bpp;
        if (colors) memcpy(bitmap->colors, colors, (color_count < bitmap->color_count ? color_count : bitmap->color_count) * 4u);
    }
    if (bits) *bits = bitmap->bits;
    return &bitmap->base;
}

void rr_gdi_set_two_colors(RRGdiObject *handle)
{
    GdiBitmap *bitmap = gdi_typed(handle, RR_GDI_BITMAP);
    if (bitmap) bitmap->two_colors = true;
}
bool rr_gdi_two_colors(const RRGdiObject *handle)
{
    const GdiBitmap *bitmap = gdi_typed(handle, RR_GDI_BITMAP);
    return bitmap && bitmap->two_colors;
}

bool rr_gdi_bitmap_info(const RRGdiObject *handle, RRGdiBitmapInfo *info)
{
    const GdiBitmap *bitmap = gdi_typed(handle, RR_GDI_BITMAP);
    if (!bitmap || !info) return false;
    info->width = bitmap->width;
    info->height = bitmap->height;
    info->stride = bitmap->stride;
    info->bits_per_pixel = bitmap->bpp;
    info->top_down = bitmap->top_down;
    info->bits = bitmap->bits;
    return true;
}

static void drop_bits(GdiBitmap *bitmap)
{
    if (bitmap->give) bitmap->give(bitmap->bits);
    else if (bitmap->owns) free(bitmap->bits);
}

bool rr_gdi_lend_bits(RRGdiObject *handle, void *bits, void (*give)(void *bits))
{
    GdiBitmap *bitmap = (GdiBitmap *)gdi_typed(handle, RR_GDI_BITMAP);
    if (!bitmap || !bits || !give) return false;
    memcpy(bits, bitmap->bits, (size_t)bitmap->stride * (size_t)bitmap->height);
    drop_bits(bitmap);
    bitmap->bits = bits, bitmap->give = give;
    return true;
}

RRGdiObject *rr_gdi_create_font(const RRGdiLogFont *log)
{
    if (!log) return NULL;
    GdiFont *font = new_object(sizeof *font);
    if (!font) return NULL;
    init_object(&font->base, RR_GDI_FONT, false);
    font->log = *log;
    font->log.face[RR_GDI_FACE_BYTES - 1] = 0;
    return &font->base;
}

bool rr_gdi_font_info(const RRGdiObject *handle, RRGdiLogFont *out)
{
    const GdiFont *font = gdi_typed(handle, RR_GDI_FONT);
    if (!font || !out) return false;
    *out = font->log;
    return true;
}

RRGdiObject *rr_gdi_create_solid_brush(uint32_t color)
{
    GdiBrush *brush = new_object(sizeof *brush);
    if (!brush) return NULL;
    init_object(&brush->base, RR_GDI_BRUSH, false);
    brush->color = gdi_kept_color(color);
    return &brush->base;
}

RRGdiObject *rr_gdi_create_hatch_brush(int hatch, uint32_t color)
{
    GdiBrush *brush = gdi_new(sizeof *brush, RR_GDI_BRUSH);
    if (!brush) return NULL;
    brush->color = gdi_kept_color(color);
    brush->style = 2 /* BS_HATCHED */, brush->hatch = hatch;
    return &brush->base;
}

RRGdiObject *rr_gdi_create_pattern_brush(const uint32_t *pixels, int32_t width, int32_t height, bool two_colors)
{
    size_t size = (size_t)width * (size_t)height * sizeof *pixels;
    GdiBrush *brush = width > 0 && height > 0 ? gdi_new(sizeof *brush, RR_GDI_BRUSH) : NULL;
    if (!brush) return NULL;
    brush->style = 3 /* BS_PATTERN */, brush->two_colors = two_colors;
    brush->width = width, brush->height = height;
    if (!(brush->tile = malloc(size))) return rr_gdi_delete_object(&brush->base), NULL;
    memcpy(brush->tile, pixels, size);
    return &brush->base;
}

RRGdiObject *rr_gdi_create_pen(int style, int width, uint32_t color)
{
    GdiPen *pen = new_object(sizeof *pen);
    if (!pen) return NULL;
    init_object(&pen->base, RR_GDI_PEN, false);
    pen->style = style;
    pen->width = width < 0 ? 0 : width;
    pen->color = gdi_kept_color(color);
    return &pen->base;
}

bool rr_gdi_paint_info(const RRGdiObject *object, int *style, int *width, uint32_t *color)
{
    const GdiPen *pen = gdi_typed(object, RR_GDI_PEN);
    const GdiBrush *brush = gdi_typed(object, RR_GDI_BRUSH);
    if (!pen && !brush) return false;
    *style = pen ? pen->style & 15 : brush->hollow ? 1 : brush->style;
    *width = pen ? pen->width : brush->hatch;
    *color = pen ? pen->color : brush->color;
    return true;
}

RRGdiObject *rr_gdi_stock_object(int which)
{
    init_stock();
    if (which >= RR_GDI_WHITE_BRUSH && which <= RR_GDI_NULL_BRUSH) return &stock_brushes[which].base;
    if (which >= RR_GDI_WHITE_PEN && which <= RR_GDI_NULL_PEN) return &stock_pens[which - RR_GDI_WHITE_PEN].base;
    if (which >= RR_GDI_OEM_FIXED_FONT && which <= RR_GDI_DEFAULT_GUI_FONT && which != 15)
        return &stock_fonts[which == 17 ? 7 : which == 16 ? 6 : which - RR_GDI_OEM_FIXED_FONT].base;
    if (which == 15) return &stock_palette.base;
    return NULL;
}

static void destroy(RRGdiObject *object)
{
    object->magic = 0;
    switch (object->kind) {
    case RR_GDI_BITMAP: drop_bits((GdiBitmap *)object); break;
    case RR_GDI_BRUSH: free(((GdiBrush *)object)->tile); break;
    case RR_GDI_PALETTE: free(((GdiPalette *)object)->entries); break;
    case RR_GDI_REGION: gdi_rects_free(&((GdiRegion *)object)->area); break;
    default: break;
    }
    free_object(object);
}

bool rr_gdi_delete_object(RRGdiObject *object)
{
    int kind = rr_gdi_object_kind(object);
    if (!kind || kind == RR_GDI_DC || kind == RR_GDI_MEMDC) return false;
    if (object->stock) return true;
    if (object->uses) {
        object->doomed = true;
        return true;
    }
    destroy(object);
    return true;
}

static RRGdiObject *swap(RRGdiObject **slot, RRGdiObject *object)
{
    RRGdiObject *previous = *slot;
    use(object);
    *slot = object;
    if (previous) {
        --previous->uses;
        if (!previous->uses && previous->doomed) {
            destroy(previous);
            return NULL;
        }
    }
    return previous;
}

RRGdiObject *rr_gdi_select(RRGdiObject *handle, RRGdiObject *object)
{
    GdiDC *dc = gdi_dc(handle);
    int kind = rr_gdi_object_kind(object);
    if (!dc || !kind) return NULL;
    GdiState *state = &dc->state;
    switch (kind) {
    case RR_GDI_FONT: return swap((RRGdiObject **)&state->font, object);
    case RR_GDI_BRUSH: return swap((RRGdiObject **)&state->brush, object);
    case RR_GDI_PEN: return swap((RRGdiObject **)&state->pen, object);
    case RR_GDI_BITMAP: {
        GdiBitmap *bitmap = (GdiBitmap *)object;
        if (bitmap != state->bitmap && bitmap->base.uses && !bitmap->base.stock) return NULL;
        RRGdiObject *previous = swap((RRGdiObject **)&state->bitmap, object);
        gdi_rects_free(&state->clip);
        state->clipped = false;
        return previous;
    }
    default: return NULL;
    }
}

RRGdiObject *rr_gdi_create_palette(const uint8_t (*entries)[4], uint32_t count)
{
    GdiPalette *palette = count ? new_object(sizeof *palette) : NULL;
    if (!palette) return NULL;
    init_object(&palette->base, RR_GDI_PALETTE, false);
    if (!(palette->entries = malloc((size_t)count * sizeof *palette->entries))) return destroy(&palette->base), NULL;
    memcpy(palette->entries, entries, (size_t)count * sizeof *palette->entries);
    palette->count = count;
    return &palette->base;
}

RRGdiObject *rr_gdi_select_palette(RRGdiObject *handle, RRGdiObject *palette)
{
    GdiDC *dc = gdi_dc(handle);
    return dc && gdi_typed(palette, RR_GDI_PALETTE) ? swap((RRGdiObject **)&dc->state.palette, palette) : NULL;
}

/* COLORREF has three forms, by its highest byte: a color, the number of one in the palette (1), and a color to be looked for there (2),
 * which on a screen of whole colors is the color itself. */
uint32_t gdi_kept_color(uint32_t color) { return color >> 24 == 1 ? color & 0x0100ffff : color & 0xffffff; }
uint32_t gdi_plain_color(const GdiDC *dc, uint32_t color)
{
    if (color >> 24 != 1) return color & 0xffffff;
    init_stock();
    const GdiPalette *palette = dc ? dc->state.palette : &stock_palette;
    const uint32_t index = color & 0xffff;
    const uint8_t *entry = palette->entries[index < palette->count ? index : 0]; /* Windows takes the first for one that is not there */
    return (uint32_t)entry[2] << 16 | (uint32_t)entry[1] << 8 | entry[0];
}

RRGdiObject *rr_gdi_current(const RRGdiObject *handle, int kind)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return NULL;
    switch (kind) {
    case RR_GDI_FONT: return &dc->state.font->base;
    case RR_GDI_BRUSH: return &dc->state.brush->base;
    case RR_GDI_PEN: return &dc->state.pen->base;
    case RR_GDI_PALETTE: return &dc->state.palette->base;
    case RR_GDI_BITMAP: return &dc->state.bitmap->base;
    default: return NULL;
    }
}

int rr_gdi_set_dib_colors(RRGdiObject *handle, uint32_t first, uint32_t count, const uint8_t *colors)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || !colors || dc->state.bitmap->base.stock || dc->state.bitmap->bpp > 8) return 0;
    GdiBitmap *bitmap = dc->state.bitmap;
    if (first >= bitmap->color_count) return 0;
    if (count > bitmap->color_count - first) count = bitmap->color_count - first;
    memcpy(bitmap->colors[first], colors, (size_t)count * 4);
    return (int)count;
}

uint32_t rr_gdi_set_text_color(RRGdiObject *handle, uint32_t color)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return 0xffffffffu;
    uint32_t old = dc->state.text_color;
    dc->state.text_color = color;
    return old;
}

uint32_t rr_gdi_text_color(const RRGdiObject *handle)
{
    GdiDC *dc = gdi_dc(handle);
    return dc ? dc->state.text_color : 0xffffffffu;
}

uint32_t rr_gdi_set_bk_color(RRGdiObject *handle, uint32_t color)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return 0xffffffffu;
    uint32_t old = dc->state.bk_color;
    dc->state.bk_color = color;
    return old;
}

int rr_gdi_set_bk_mode(RRGdiObject *handle, int mode)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || (mode != RR_GDI_TRANSPARENT && mode != RR_GDI_OPAQUE)) return 0;
    int old = dc->state.bk_mode;
    dc->state.bk_mode = mode;
    return old;
}

int rr_gdi_bk_mode(const RRGdiObject *handle)
{
    GdiDC *dc = gdi_dc(handle);
    return dc ? dc->state.bk_mode : 0;
}

uint32_t rr_gdi_set_text_align(RRGdiObject *handle, uint32_t align)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return 0xffffffffu;
    uint32_t old = dc->state.text_align;
    dc->state.text_align = align;
    return old;
}

uint32_t rr_gdi_text_align(const RRGdiObject *handle)
{
    GdiDC *dc = gdi_dc(handle);
    return dc ? dc->state.text_align : 0xffffffffu;
}

int rr_gdi_save(RRGdiObject *handle)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || dc->saved_count == GDI_MAX_SAVES) return 0;
    GdiState *copy = &dc->saved[dc->saved_count];
    *copy = dc->state;
    memset(&copy->clip, 0, sizeof copy->clip);
    if (!gdi_rects_copy(&copy->clip, &dc->state.clip)) return 0;
    hold_state(copy);
    return ++dc->saved_count;
}

bool rr_gdi_restore(RRGdiObject *handle, int level)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return false;
    if (level < 0) level = dc->saved_count + 1 + level;
    if (level <= 0 || level > dc->saved_count) return false;
    while (dc->saved_count > level) drop_state(&dc->saved[--dc->saved_count]);
    GdiState restored = dc->saved[--dc->saved_count];
    GdiState current = dc->state;
    dc->state = restored;
    drop_state(&current);
    return true;
}

int rr_gdi_set_map_mode(RRGdiObject *handle, int mode)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || mode < 1 || mode > 8) return 0;
    int old = dc->state.map_mode;
    dc->state.map_mode = mode;
    if (mode == RR_GDI_MM_TEXT) {
        dc->state.window_ext = dc->state.viewport_ext = (RRGdiPoint){1, 1};
    }
    return old;
}

int rr_gdi_map_mode(RRGdiObject *handle)
{
    GdiDC *dc = gdi_dc(handle);
    return dc ? dc->state.map_mode : 0;
}

static bool set_ext(RRGdiObject *handle, int32_t x, int32_t y, RRGdiSize *old, bool viewport)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return false;
    RRGdiPoint *ext = viewport ? &dc->state.viewport_ext : &dc->state.window_ext;
    if (old) *old = (RRGdiSize){ext->x, ext->y};
    if (dc->state.map_mode != RR_GDI_MM_ANISOTROPIC && dc->state.map_mode != RR_GDI_MM_ISOTROPIC) return true;
    if (!x || !y) return false;
    *ext = (RRGdiPoint){x, y};
    return true;
}

bool rr_gdi_set_window_ext(RRGdiObject *dc, int32_t x, int32_t y, RRGdiSize *old)
{
    return set_ext(dc, x, y, old, false);
}

bool rr_gdi_set_viewport_ext(RRGdiObject *dc, int32_t x, int32_t y, RRGdiSize *old)
{
    return set_ext(dc, x, y, old, true);
}

bool gdi_mapped(const GdiState *state)
{
    return state->map_mode != RR_GDI_MM_TEXT &&
           (state->window_ext.x != state->viewport_ext.x || state->window_ext.y != state->viewport_ext.y ||
            state->window_org.x || state->window_org.y || state->viewport_org.x || state->viewport_org.y);
}

static int32_t mul_div(int64_t value, int64_t num, int64_t den)
{
    if (!den) return 0;
    int64_t product = value * num;
    bool negative = (product < 0) != (den < 0);
    int64_t a = product < 0 ? -product : product, d = den < 0 ? -den : den;
    int64_t q = (a * 2 + d) / (d * 2);
    return (int32_t)(negative ? -q : q);
}

int32_t gdi_scale_x(const GdiState *state, int32_t value)
{
    if (state->map_mode == RR_GDI_MM_TEXT) return value;
    return mul_div(value, state->viewport_ext.x, state->window_ext.x);
}

int32_t gdi_scale_y(const GdiState *state, int32_t value)
{
    if (state->map_mode == RR_GDI_MM_TEXT) return value;
    return mul_div(value, state->viewport_ext.y, state->window_ext.y);
}

int32_t gdi_unscale_x(const GdiState *state, int32_t value)
{
    if (state->map_mode == RR_GDI_MM_TEXT) return value;
    return mul_div(value, state->window_ext.x, state->viewport_ext.x);
}

RRGdiPoint gdi_to_device(const GdiState *state, int32_t x, int32_t y)
{
    if (state->map_mode == RR_GDI_MM_TEXT)
        return (RRGdiPoint){x - state->window_org.x + state->viewport_org.x, y - state->window_org.y + state->viewport_org.y};
    return (RRGdiPoint){gdi_scale_x(state, x - state->window_org.x) + state->viewport_org.x,
                        gdi_scale_y(state, y - state->window_org.y) + state->viewport_org.y};
}

RRGdiRect gdi_rect_to_device(const GdiState *state, const RRGdiRect *rect)
{
    RRGdiPoint a = gdi_to_device(state, rect->left, rect->top), b = gdi_to_device(state, rect->right, rect->bottom);
    return (RRGdiRect){a.x, a.y, b.x, b.y};
}

bool rr_gdi_lp_to_dp(const RRGdiObject *handle, RRGdiPoint *points, int count)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || (!points && count)) return false;
    for (int i = 0; i < count; ++i) points[i] = gdi_to_device(&dc->state, points[i].x, points[i].y);
    return true;
}

bool rr_gdi_move_to(RRGdiObject *handle, int32_t x, int32_t y, RRGdiPoint *old)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return false;
    if (old) *old = dc->state.position;
    dc->state.position = (RRGdiPoint){x, y};
    return true;
}

uint32_t gdi_device_color(const GdiBitmap *bitmap, uint32_t color)
{
    unsigned r = color & 255, g = (color >> 8) & 255, b = (color >> 16) & 255;
    switch (bitmap->bpp) {
    case 1:
    case 4:
    case 8: {
        uint32_t best = 0, best_distance = UINT32_MAX;
        for (uint32_t i = 0; i < bitmap->color_count; ++i) {
            int dr = (int)bitmap->colors[i][2] - (int)r, dg = (int)bitmap->colors[i][1] - (int)g,
                db = (int)bitmap->colors[i][0] - (int)b;
            uint32_t distance = (uint32_t)(dr * dr + dg * dg + db * db);
            if (distance < best_distance) {
                best_distance = distance;
                best = i;
                if (!distance) break;
            }
        }
        return best;
    }
    case 16:
        if (bitmap->masks[1] == 0x07e0) return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
        return (r >> 3) << 10 | (g >> 3) << 5 | b >> 3;
    default:
        if (bitmap->two_colors) return r * 299 + g * 587 + b * 114 >= 128000 ? 0xffffffu : 0;
        return r << 16 | g << 8 | b;
    }
}

bool rr_gdi_rect_empty(const RRGdiRect *rect)
{
    return !rect || rect->left >= rect->right || rect->top >= rect->bottom;
}

bool rr_gdi_intersect_rect(RRGdiRect *out, const RRGdiRect *a, const RRGdiRect *b)
{
    if (!out || !a || !b) return false;
    RRGdiRect r = {a->left > b->left ? a->left : b->left, a->top > b->top ? a->top : b->top,
                   a->right < b->right ? a->right : b->right, a->bottom < b->bottom ? a->bottom : b->bottom};
    if (r.left >= r.right || r.top >= r.bottom) {
        memset(out, 0, sizeof *out);
        return false;
    }
    *out = r;
    return true;
}
