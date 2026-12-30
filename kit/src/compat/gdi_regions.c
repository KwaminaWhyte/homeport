/* Regions as sorted bands of rectangles, and the clip area of a DC. */
#include "gdi_internal.h"

#include <stdlib.h>
#include <string.h>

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

/* The rectangles of a banded list that reach over a row, from at on. at only moves down, as the rows do. */
typedef struct Band { const GdiRects *rects; int at, end; } Band;

static void move_band(Band *band, int32_t y)
{
    const RRGdiRect *r = band->rects->rects;
    while (band->at < band->rects->count && r[band->at].bottom <= y) ++band->at;
    band->end = band->at;
    while (band->end < band->rects->count && r[band->end].top <= y) ++band->end;
}

static bool covers(const Band *band, int *from, int32_t x)
{
    const RRGdiRect *r = band->rects->rects;
    while (*from < band->end && r[*from].right <= x) ++*from;
    return *from < band->end && x >= r[*from].left;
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
    Band bands[2] = {{a, 0, 0}, {b, 0, 0}};
    int band_start = 0, previous_start = -1, previous_count = 0;
    for (int yi = 0; ok && yi + 1 < ny; ++yi) {
        int32_t top = ys[yi], bottom = ys[yi + 1];
        band_start = result.count;
        move_band(&bands[0], top), move_band(&bands[1], top);
        int from_a = bands[0].at, from_b = bands[1].at;
        for (int xi = 0; xi + 1 < nx; ++xi) {
            bool in_a = covers(&bands[0], &from_a, xs[xi]), in_b = covers(&bands[1], &from_b, xs[xi]);
            bool inside = apply(mode, in_a, in_b);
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

/* Joins halves, so many rectangles take few steps. */
static bool gather(GdiRects *out, const RRGdiRect *rects, int count)
{
    if (count <= 0) return out->count = 0, update_box(out), true;
    if (count == 1) return gdi_rects_set(out, rects);
    GdiRects first = {0}, second = {0};
    bool done = gather(&first, rects, count / 2) && gather(&second, rects + count / 2, count - count / 2) &&
                gdi_rects_combine(out, &first, &second, RR_GDI_RGN_OR);
    gdi_rects_free(&first), gdi_rects_free(&second);
    return done;
}
bool gdi_rects_gather(GdiRects *out, const RRGdiRect *rects, int count) { return gather(out, rects, count); }

void gdi_rects_move(GdiRects *rects, int32_t dx, int32_t dy)
{
    for (int i = 0; i < rects->count; ++i) {
        RRGdiRect *r = &rects->rects[i];
        r->left += dx, r->right += dx, r->top += dy, r->bottom += dy;
    }
    update_box(rects);
}

bool gdi_rects_touch(const GdiRects *rects, const RRGdiRect *with)
{
    for (int i = 0; i < rects->count; ++i) {
        const RRGdiRect *r = &rects->rects[i];
        if (r->left < with->right && with->left < r->right && r->top < with->bottom && with->top < r->bottom) return true;
    }
    return false;
}

int gdi_region_type(const GdiRects *rects)
{
    return rects->count == 0 ? RR_GDI_NULLREGION : rects->count == 1 ? RR_GDI_SIMPLEREGION : RR_GDI_COMPLEXREGION;
}

RRGdiObject *rr_gdi_create_rect_region(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    GdiRegion *region = gdi_new(sizeof *region, RR_GDI_REGION);
    if (!region) return NULL;
    RRGdiRect rect = {left, top, right, bottom};
    if (!gdi_rects_set(&region->area, &rect)) {
        rr_gdi_delete_object(&region->base);
        return NULL;
    }
    return &region->base;
}

int rr_gdi_combine_region(RRGdiObject *dest, const RRGdiObject *a, const RRGdiObject *b, int mode)
{
    GdiRegion *out = gdi_typed(dest, RR_GDI_REGION);
    const GdiRegion *first = gdi_typed(a, RR_GDI_REGION), *second = gdi_typed(b, RR_GDI_REGION);
    if (!out || !first || mode < RR_GDI_RGN_AND || mode > RR_GDI_RGN_COPY) return 0;
    if (mode != RR_GDI_RGN_COPY && !second) return 0;
    static const GdiRects none;
    if (!gdi_rects_combine(&out->area, &first->area, second ? &second->area : &none, mode)) return 0;
    return gdi_region_type(&out->area);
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
    return gdi_region_type(&region->area);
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
    return gdi_region_type(&state->clip);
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

/* Area is in device coordinates. */
int gdi_combine_clip(GdiState *state, const GdiRects *area, int mode)
{
    if (!state->clipped) {
        RRGdiRect whole = {0, 0, state->bitmap->width, state->bitmap->height};
        if (!gdi_rects_set(&state->clip, &whole)) return 0;
        state->clipped = true;
    }
    return gdi_rects_combine(&state->clip, &state->clip, area, mode) ? clip_type(state) : 0;
}

int rr_gdi_intersect_clip(RRGdiObject *handle, int32_t left, int32_t top, int32_t right, int32_t bottom, bool exclude)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return 0;
    GdiState *state = &dc->state;
    RRGdiRect logical = {left, top, right, bottom};
    RRGdiRect device = gdi_rect_to_device(state, &logical);
    GdiRects area = {0};
    if (!gdi_rects_set(&area, &device)) return 0;
    int type = gdi_combine_clip(state, &area, exclude ? RR_GDI_RGN_DIFF : RR_GDI_RGN_AND);
    gdi_rects_free(&area);
    return type;
}

/* From rectangles in any order, which may overlap. */
RRGdiObject *rr_gdi_create_region(const RRGdiRect *rects, int count)
{
    GdiRegion *region = gdi_new(sizeof *region, RR_GDI_REGION);
    if (region && !gdi_rects_gather(&region->area, rects, count)) return rr_gdi_delete_object(&region->base), NULL;
    return region ? &region->base : NULL;
}

int rr_gdi_offset_region(RRGdiObject *handle, int32_t dx, int32_t dy)
{
    GdiRegion *region = gdi_typed(handle, RR_GDI_REGION);
    if (!region) return 0;
    gdi_rects_move(&region->area, dx, dy);
    return gdi_region_type(&region->area);
}

int rr_gdi_equal_regions(const RRGdiObject *a, const RRGdiObject *b)
{
    const GdiRegion *one = gdi_typed(a, RR_GDI_REGION), *other = gdi_typed(b, RR_GDI_REGION);
    if (!one || !other) return -1;
    return one->area.count == other->area.count &&
           (!one->area.count || !memcmp(one->area.rects, other->area.rects, (size_t)one->area.count * sizeof(RRGdiRect)));
}

bool rr_gdi_region_touches(const RRGdiObject *handle, const RRGdiRect *rect)
{
    const GdiRegion *region = gdi_typed(handle, RR_GDI_REGION);
    return region && gdi_rects_touch(&region->area, rect);
}

/* The part that can be drawn on, in device coordinates. */
int rr_gdi_clip_box(const RRGdiObject *handle, RRGdiRect *box)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || !box) return 0;
    RRGdiRect whole = {0, 0, dc->state.bitmap->width, dc->state.bitmap->height};
    *box = whole;
    if (!dc->state.clipped) return RR_GDI_SIMPLEREGION;
    if (!rr_gdi_intersect_rect(box, &dc->state.clip.box, &whole)) return RR_GDI_NULLREGION;
    return clip_type(&dc->state);
}

int rr_gdi_clip_combine_region(RRGdiObject *handle, const RRGdiObject *region_handle, int mode)
{
    GdiDC *dc = gdi_dc(handle);
    const GdiRegion *region = gdi_typed(region_handle, RR_GDI_REGION);
    if (mode == RR_GDI_RGN_COPY) return rr_gdi_select_clip_region(handle, region_handle);
    return dc && region ? gdi_combine_clip(&dc->state, &region->area, mode) : 0;
}

int rr_gdi_offset_clip(RRGdiObject *handle, int32_t dx, int32_t dy)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return 0;
    if (dc->state.clipped) gdi_rects_move(&dc->state.clip, dx, dy);
    return clip_type(&dc->state);
}

/* 1 when the DC has a clip region, 0 when it has none, -1 on error. */
int rr_gdi_copy_clip(const RRGdiObject *handle, RRGdiObject *region_handle)
{
    const GdiDC *dc = gdi_dc(handle);
    GdiRegion *region = gdi_typed(region_handle, RR_GDI_REGION);
    if (!dc || !region) return -1;
    if (!dc->state.clipped) return 0;
    return gdi_rects_copy(&region->area, &dc->state.clip) ? 1 : -1;
}
