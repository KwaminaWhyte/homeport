#include "gdi_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static GdiBrush stock_brushes[6];
static GdiPen stock_pens[3];
static GdiFont stock_fonts[8];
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

void gdi_rects_free(GdiRects *rects)
{
    free(rects->rects);
    memset(rects, 0, sizeof *rects);
}

static bool reserve(GdiRects *rects, int count)
{
    if (count <= rects->capacity) return true;
    int capacity = rects->capacity ? rects->capacity : 8;
    while (capacity < count) capacity *= 2;
    RRGdiRect *grown = realloc(rects->rects, (size_t)capacity * sizeof *grown);
    if (!grown) return false;
    rects->rects = grown;
    rects->capacity = capacity;
    return true;
}

static void update_box(GdiRects *rects)
{
    if (!rects->count) {
        memset(&rects->box, 0, sizeof rects->box);
        return;
    }
    rects->box = rects->rects[0];
    for (int i = 1; i < rects->count; ++i) {
        const RRGdiRect *r = &rects->rects[i];
        if (r->left < rects->box.left) rects->box.left = r->left;
        if (r->top < rects->box.top) rects->box.top = r->top;
        if (r->right > rects->box.right) rects->box.right = r->right;
        if (r->bottom > rects->box.bottom) rects->box.bottom = r->bottom;
    }
}

bool gdi_rects_set(GdiRects *rects, const RRGdiRect *rect)
{
    RRGdiRect r = *rect;
    if (r.left > r.right) { int32_t t = r.left; r.left = r.right; r.right = t; }
    if (r.top > r.bottom) { int32_t t = r.top; r.top = r.bottom; r.bottom = t; }
    rects->count = 0;
    if (r.left < r.right && r.top < r.bottom) {
        if (!reserve(rects, 1)) return false;
        rects->rects[0] = r;
        rects->count = 1;
    }
    update_box(rects);
    return true;
}

bool gdi_rects_copy(GdiRects *out, const GdiRects *in)
{
    if (out == in) return true;
    if (!reserve(out, in->count)) return false;
    if (in->count) memcpy(out->rects, in->rects, (size_t)in->count * sizeof *in->rects);
    out->count = in->count;
    out->box = in->box;
    return true;
}

static int cmp_i32(const void *a, const void *b)
{
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return x < y ? -1 : x > y;
}

static int unique_edges(int32_t *edges, int count)
{
    qsort(edges, (size_t)count, sizeof *edges, cmp_i32);
    int kept = 0;
    for (int i = 0; i < count; ++i)
        if (!kept || edges[kept - 1] != edges[i]) edges[kept++] = edges[i];
    return kept;
}

static bool covers(const GdiRects *rects, int32_t x, int32_t y)
{
    for (int i = 0; i < rects->count; ++i) {
        const RRGdiRect *r = &rects->rects[i];
        if (x >= r->left && x < r->right && y >= r->top && y < r->bottom) return true;
    }
    return false;
}

static bool apply(int mode, bool a, bool b)
{
    switch (mode) {
    case RR_GDI_RGN_AND: return a && b;
    case RR_GDI_RGN_OR: return a || b;
    case RR_GDI_RGN_XOR: return a != b;
    case RR_GDI_RGN_DIFF: return a && !b;
    default: return a;
    }
}

/* Builds the canonical y-x banded form: bands sorted by top, spans by left, horizontal neighbours
 * merged and vertically adjacent bands with the same spans coalesced. */
bool gdi_rects_combine(GdiRects *out, const GdiRects *a, const GdiRects *b, int mode)
{
    if (mode == RR_GDI_RGN_COPY) return gdi_rects_copy(out, a);
    int total = (a->count + b->count) * 2;
    int32_t *xs = malloc(sizeof(int32_t) * (size_t)(total ? total : 1));
    int32_t *ys = malloc(sizeof(int32_t) * (size_t)(total ? total : 1));
    GdiRects result = {0};
    bool ok = xs && ys;
    int nx = 0, ny = 0;
    for (int pass = 0; ok && pass < 2; ++pass) {
        const GdiRects *source = pass ? b : a;
        for (int i = 0; i < source->count; ++i) {
            xs[nx++] = source->rects[i].left;
            xs[nx++] = source->rects[i].right;
            ys[ny++] = source->rects[i].top;
            ys[ny++] = source->rects[i].bottom;
        }
    }
    if (ok) {
        nx = unique_edges(xs, nx);
        ny = unique_edges(ys, ny);
    }
    int band_start = 0, previous_start = -1, previous_count = 0;
    for (int yi = 0; ok && yi + 1 < ny; ++yi) {
        int32_t top = ys[yi], bottom = ys[yi + 1];
        band_start = result.count;
        for (int xi = 0; xi + 1 < nx; ++xi) {
            bool inside = apply(mode, covers(a, xs[xi], top), covers(b, xs[xi], top));
            if (!inside) continue;
            if (result.count > band_start && result.rects[result.count - 1].right == xs[xi]) {
                result.rects[result.count - 1].right = xs[xi + 1];
                continue;
            }
            if (!reserve(&result, result.count + 1)) { ok = false; break; }
            result.rects[result.count++] = (RRGdiRect){xs[xi], top, xs[xi + 1], bottom};
        }
        int count = result.count - band_start;
        if (!count) {
            previous_start = -1;
            continue;
        }
        if (previous_start >= 0 && previous_count == count &&
            result.rects[previous_start].bottom == top) {
            bool same = true;
            for (int i = 0; i < count && same; ++i)
                same = result.rects[previous_start + i].left == result.rects[band_start + i].left &&
                       result.rects[previous_start + i].right == result.rects[band_start + i].right;
            if (same) {
                for (int i = 0; i < count; ++i) result.rects[previous_start + i].bottom = bottom;
                result.count = band_start;
                continue;
            }
        }
        previous_start = band_start;
        previous_count = count;
    }
    free(xs);
    free(ys);
    if (!ok) {
        gdi_rects_free(&result);
        return false;
    }
    update_box(&result);
    gdi_rects_free(out);
    *out = result;
    return true;
}

static int region_type(const GdiRects *rects)
{
    return rects->count == 0 ? RR_GDI_NULLREGION : rects->count == 1 ? RR_GDI_SIMPLEREGION : RR_GDI_COMPLEXREGION;
}

static void reset_state(GdiState *state)
{
    init_stock();
    memset(state, 0, sizeof *state);
    state->bitmap = &stock_bitmap;
    state->font = &stock_fonts[3];
    state->brush = &stock_brushes[0];
    state->pen = &stock_pens[1];
    state->text_color = 0;
    state->bk_color = 0xffffff;
    state->bk_mode = RR_GDI_OPAQUE;
    state->map_mode = RR_GDI_MM_TEXT;
    state->window_ext = (RRGdiPoint){1, 1};
    state->viewport_ext = (RRGdiPoint){1, 1};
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
}

static void drop_state(GdiState *state)
{
    release(&state->bitmap->base);
    release(&state->font->base);
    release(&state->brush->base);
    release(&state->pen->base);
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
    brush->color = color & 0xffffff;
    return &brush->base;
}

RRGdiObject *rr_gdi_create_pen(int style, int width, uint32_t color)
{
    GdiPen *pen = new_object(sizeof *pen);
    if (!pen) return NULL;
    init_object(&pen->base, RR_GDI_PEN, false);
    pen->style = style & 0xf;
    pen->width = width < 0 ? 0 : width;
    pen->color = color & 0xffffff;
    return &pen->base;
}

RRGdiObject *rr_gdi_create_rect_region(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    GdiRegion *region = new_object(sizeof *region);
    if (!region) return NULL;
    init_object(&region->base, RR_GDI_REGION, false);
    RRGdiRect rect = {left, top, right, bottom};
    if (!gdi_rects_set(&region->area, &rect)) {
        free_object(region);
        return NULL;
    }
    return &region->base;
}

RRGdiObject *rr_gdi_stock_object(int which)
{
    init_stock();
    if (which >= RR_GDI_WHITE_BRUSH && which <= RR_GDI_NULL_BRUSH) return &stock_brushes[which].base;
    if (which >= RR_GDI_WHITE_PEN && which <= RR_GDI_NULL_PEN) return &stock_pens[which - RR_GDI_WHITE_PEN].base;
    if (which >= RR_GDI_OEM_FIXED_FONT && which <= RR_GDI_DEFAULT_GUI_FONT && which != 15)
        return &stock_fonts[which == 17 ? 7 : which == 16 ? 6 : which - RR_GDI_OEM_FIXED_FONT].base;
    return NULL;
}

static void destroy(RRGdiObject *object)
{
    object->magic = 0;
    switch (object->kind) {
    case RR_GDI_BITMAP: drop_bits((GdiBitmap *)object); break;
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

RRGdiObject *rr_gdi_current(const RRGdiObject *handle, int kind)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return NULL;
    switch (kind) {
    case RR_GDI_FONT: return &dc->state.font->base;
    case RR_GDI_BRUSH: return &dc->state.brush->base;
    case RR_GDI_PEN: return &dc->state.pen->base;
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

int rr_gdi_combine_region(RRGdiObject *dest, const RRGdiObject *a, const RRGdiObject *b, int mode)
{
    GdiRegion *out = gdi_typed(dest, RR_GDI_REGION);
    const GdiRegion *first = gdi_typed(a, RR_GDI_REGION), *second = gdi_typed(b, RR_GDI_REGION);
    if (!out || !first || mode < RR_GDI_RGN_AND || mode > RR_GDI_RGN_COPY) return 0;
    if (mode != RR_GDI_RGN_COPY && !second) return 0;
    static const GdiRects none;
    if (!gdi_rects_combine(&out->area, &first->area, second ? &second->area : &none, mode)) return 0;
    return region_type(&out->area);
}

bool rr_gdi_set_rect_region(RRGdiObject *handle, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    GdiRegion *region = gdi_typed(handle, RR_GDI_REGION);
    RRGdiRect rect = {left, top, right, bottom};
    return region && gdi_rects_set(&region->area, &rect);
}

int rr_gdi_region_box(const RRGdiObject *handle, RRGdiRect *box)
{
    const GdiRegion *region = gdi_typed(handle, RR_GDI_REGION);
    if (!region || !box) return 0;
    *box = region->area.box;
    return region_type(&region->area);
}

uint32_t rr_gdi_region_data(const RRGdiObject *handle, uint32_t size, void *data)
{
    const GdiRegion *region = gdi_typed(handle, RR_GDI_REGION);
    if (!region) return 0;
    uint32_t needed = 32 + (uint32_t)region->area.count * 16;
    if (!data) return needed;
    if (size < needed) return 0;
    uint8_t *out = data;
    put32(out, 32);
    put32(out + 4, 1);
    put32(out + 8, (uint32_t)region->area.count);
    put32(out + 12, (uint32_t)region->area.count * 16);
    put32(out + 16, (uint32_t)region->area.box.left);
    put32(out + 20, (uint32_t)region->area.box.top);
    put32(out + 24, (uint32_t)region->area.box.right);
    put32(out + 28, (uint32_t)region->area.box.bottom);
    for (int i = 0; i < region->area.count; ++i) {
        const RRGdiRect *r = &region->area.rects[i];
        put32(out + 32 + i * 16, (uint32_t)r->left);
        put32(out + 36 + i * 16, (uint32_t)r->top);
        put32(out + 40 + i * 16, (uint32_t)r->right);
        put32(out + 44 + i * 16, (uint32_t)r->bottom);
    }
    return size;
}

static int clip_type(const GdiState *state)
{
    if (!state->clipped) return RR_GDI_SIMPLEREGION;
    return region_type(&state->clip);
}

int rr_gdi_select_clip_region(RRGdiObject *handle, const RRGdiObject *region_handle)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return 0;
    GdiState *state = &dc->state;
    if (!region_handle) {
        gdi_rects_free(&state->clip);
        state->clipped = false;
        return RR_GDI_SIMPLEREGION;
    }
    const GdiRegion *region = gdi_typed(region_handle, RR_GDI_REGION);
    if (!region || !gdi_rects_copy(&state->clip, &region->area)) return 0;
    state->clipped = true;
    return clip_type(state);
}

int rr_gdi_intersect_clip(RRGdiObject *handle, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return 0;
    GdiState *state = &dc->state;
    RRGdiRect logical = {left, top, right, bottom};
    RRGdiRect device = gdi_rect_to_device(state, &logical);
    GdiRects area = {0};
    if (!gdi_rects_set(&area, &device)) return 0;
    if (!state->clipped) {
        RRGdiRect whole = {0, 0, state->bitmap->width, state->bitmap->height};
        if (!gdi_rects_set(&state->clip, &whole)) {
            gdi_rects_free(&area);
            return 0;
        }
        state->clipped = true;
    }
    bool ok = gdi_rects_combine(&state->clip, &state->clip, &area, RR_GDI_RGN_AND);
    gdi_rects_free(&area);
    return ok ? clip_type(state) : 0;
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
    default: return r << 16 | g << 8 | b;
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
