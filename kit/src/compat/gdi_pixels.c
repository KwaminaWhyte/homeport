/* Reading and writing a bitmap's pixels: fills, text coverage, lines and blending, each inside the clip area. */
#include "gdi_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *row_of(const GdiBitmap *bitmap, int32_t y)
{
    int32_t row = bitmap->top_down ? y : bitmap->height - 1 - y;
    return bitmap->bits + (size_t)row * (size_t)bitmap->stride;
}

static void put_pixel(const GdiBitmap *bitmap, int32_t x, int32_t y, uint32_t value)
{
    uint8_t *row = row_of(bitmap, y);
    switch (bitmap->bpp) {
    case 1: {
        uint8_t bit = (uint8_t)(0x80 >> (x & 7));
        if (value & 1) row[x >> 3] |= bit;
        else row[x >> 3] &= (uint8_t)~bit;
        break;
    }
    case 4: {
        uint8_t *byte = &row[x >> 1];
        *byte = x & 1 ? (uint8_t)((*byte & 0xf0) | (value & 15)) : (uint8_t)((*byte & 0x0f) | (value & 15) << 4);
        break;
    }
    case 8: row[x] = (uint8_t)value; break;
    case 16: row[x * 2] = (uint8_t)value; row[x * 2 + 1] = (uint8_t)(value >> 8); break;
    case 24: row[x * 3] = (uint8_t)value; row[x * 3 + 1] = (uint8_t)(value >> 8); row[x * 3 + 2] = (uint8_t)(value >> 16); break;
    default: put32(row + x * 4, value); break;
    }
}

static uint32_t get_pixel(const GdiBitmap *bitmap, int32_t x, int32_t y)
{
    const uint8_t *row = row_of(bitmap, y);
    switch (bitmap->bpp) {
    case 1: return (row[x >> 3] >> (7 - (x & 7))) & 1;
    case 4: return x & 1 ? row[x >> 1] & 15 : row[x >> 1] >> 4;
    case 8: return row[x];
    case 16: return (uint32_t)row[x * 2] | (uint32_t)row[x * 2 + 1] << 8;
    case 24: return (uint32_t)row[x * 3] | (uint32_t)row[x * 3 + 1] << 8 | (uint32_t)row[x * 3 + 2] << 16;
    default: return (uint32_t)row[x * 4] | (uint32_t)row[x * 4 + 1] << 8 | (uint32_t)row[x * 4 + 2] << 16 |
                    (uint32_t)row[x * 4 + 3] << 24;
    }
}

static bool clip_to(RRGdiRect *area, const RRGdiRect *bound)
{
    if (area->left < bound->left) area->left = bound->left;
    if (area->top < bound->top) area->top = bound->top;
    if (area->right > bound->right) area->right = bound->right;
    if (area->bottom > bound->bottom) area->bottom = bound->bottom;
    return area->left < area->right && area->top < area->bottom;
}

typedef void (*SpanFn)(GdiDC *dc, const RRGdiRect *span, void *context);

static void for_clipped(GdiDC *dc, RRGdiRect area, const RRGdiRect *limit, SpanFn fn, void *context)
{
    GdiState *state = &dc->state;
    RRGdiRect surface = {0, 0, state->bitmap->width, state->bitmap->height};
    if (!clip_to(&area, &surface)) return;
    if (limit && !clip_to(&area, limit)) return;
    state->bitmap->drawn = true;
    if (!state->clipped) {
        fn(dc, &area, context);
        return;
    }
    for (int i = 0; i < state->clip.count; ++i) {
        RRGdiRect part = area;
        if (clip_to(&part, &state->clip.rects[i])) fn(dc, &part, context);
    }
}

static void fill_span(GdiDC *dc, const RRGdiRect *span, void *context)
{
    uint32_t value = *(const uint32_t *)context;
    const GdiBitmap *bitmap = dc->state.bitmap;
    for (int32_t y = span->top; y < span->bottom; ++y) {
        if (bitmap->bpp == 8) {
            memset(row_of(bitmap, y) + span->left, (int)value, (size_t)(span->right - span->left));
            continue;
        }
        for (int32_t x = span->left; x < span->right; ++x) put_pixel(bitmap, x, y, value);
    }
}

void gdi_fill_device(GdiDC *dc, RRGdiRect area, uint32_t value, const RRGdiRect *limit)
{
    if (area.left > area.right) { int32_t t = area.left; area.left = area.right; area.right = t; }
    if (area.top > area.bottom) { int32_t t = area.top; area.top = area.bottom; area.bottom = t; }
    for_clipped(dc, area, limit, fill_span, &value);
}

typedef struct CoverageJob {
    const RRGdiRect *area;
    const uint8_t *levels;
    int stride;
    bool gray, opaque;
    uint32_t color, value, back;
} CoverageJob;

static const uint16_t gray_toward_light[17] = {0, 0, 26844, 31950, 36148, 39784, 43019, 45962, 48671, 51195,
                                               53564, 55801, 57922, 59949, 61888, 63743, 65535};
static const uint16_t gray_toward_dark[17] = {0, 0, 3648, 5587, 7611, 9735, 11971, 14340, 16862, 19573,
                                              22516, 25751, 29383, 33585, 38688, 45596, 65535};

static uint8_t opaque_channel(int back, int text, unsigned level)
{
    double a = level / 16.0, lin = (1 - a) * pow(back / 255.0, 2.36) + a * pow(text / 255.0, 2.36);
    return (uint8_t)floor(255 * pow(lin, 1 / 2.36));
}

static uint8_t gray_channel(int dest, int text, unsigned level)
{
    if (dest == text) return (uint8_t)dest;
    if (level >= 16) return (uint8_t)text;
    int64_t weight = dest < text ? gray_toward_light[level] : gray_toward_dark[level];
    int64_t step = ((int64_t)(text - dest) * weight);
    return (uint8_t)(dest + (int)(step >> 16));
}

/* A destination pixel as 0x00RRGGBB, whatever the bitmap's depth. */
static uint32_t device_rgb(const GdiBitmap *bitmap, uint32_t pixel)
{
    if (bitmap->bpp <= 8) {
        const uint8_t *entry = bitmap->colors[pixel < bitmap->color_count ? pixel : 0];
        return (uint32_t)entry[0] | (uint32_t)entry[1] << 8 | (uint32_t)entry[2] << 16;
    }
    if (bitmap->bpp == 16) {
        bool wide_green = bitmap->masks[1] == 0x07e0;
        unsigned r = (pixel >> (wide_green ? 11 : 10)) & 31, g = (pixel >> 5) & (wide_green ? 63 : 31), b = pixel & 31;
        r = r << 3 | r >> 2;
        b = b << 3 | b >> 2;
        g = wide_green ? (g << 2 | g >> 4) : (g << 3 | g >> 2);
        return r << 16 | g << 8 | b;
    }
    return pixel & 0xffffff;
}

static void coverage_span(GdiDC *dc, const RRGdiRect *span, void *context)
{
    const CoverageJob *job = context;
    const GdiBitmap *bitmap = dc->state.bitmap;
    for (int32_t y = span->top; y < span->bottom; ++y) {
        const uint8_t *levels = job->levels + (size_t)(y - job->area->top) * (size_t)job->stride - job->area->left;
        for (int32_t x = span->left; x < span->right; ++x) {
            unsigned v = levels[x];
            if (!v) continue;
            if (!job->gray) {
                put_pixel(bitmap, x, y, job->value);
                continue;
            }
            uint32_t old = job->opaque ? job->back : device_rgb(bitmap, get_pixel(bitmap, x, y));
            unsigned level = v + 1;
            uint32_t text = job->color;
            uint8_t (*blend)(int, int, unsigned) = job->opaque ? opaque_channel : gray_channel;
            uint8_t b = blend((int)(old & 255), (int)((text >> 16) & 255), level);
            uint8_t g = blend((int)((old >> 8) & 255), (int)((text >> 8) & 255), level);
            uint8_t r = blend((int)((old >> 16) & 255), (int)(text & 255), level);
            put_pixel(bitmap, x, y, gdi_device_color(bitmap, (uint32_t)b << 16 | (uint32_t)g << 8 | r));
        }
    }
}

void gdi_put_coverage(GdiDC *dc, const RRGdiRect *area, const uint8_t *levels, int stride, bool gray, uint32_t color,
                      const RRGdiRect *limit)
{
    uint32_t back = dc->state.bk_color;
    CoverageJob job = {area, levels, stride, gray, dc->state.bk_mode == RR_GDI_OPAQUE, color,
                       gdi_device_color(dc->state.bitmap, color),
                       (back & 255) << 16 | (back & 0xff00) | ((back >> 16) & 255)};
    if (dc->state.bitmap->bpp < 16) job.gray = false; /* a palette has no colors for the steps between */
    for_clipped(dc, *area, limit, coverage_span, &job);
}

static bool brush_value(const GdiDC *dc, const GdiBrush *brush, uint32_t *value)
{
    if (!brush || brush->hollow) return false;
    *value = gdi_device_color(dc->state.bitmap, brush->color);
    return true;
}

static void normalize(RRGdiRect *area)
{
    if (area->left > area->right) { int32_t t = area->left; area->left = area->right; area->right = t; }
    if (area->top > area->bottom) { int32_t t = area->top; area->top = area->bottom; area->bottom = t; }
}

bool rr_gdi_fill_rect(RRGdiObject *handle, const RRGdiRect *rect, const RRGdiObject *brush_handle)
{
    GdiDC *dc = gdi_dc(handle);
    const GdiBrush *brush = gdi_typed(brush_handle, RR_GDI_BRUSH);
    if (!dc || !rect || !brush) return false;
    uint32_t value;
    if (!brush_value(dc, brush, &value)) return true;
    RRGdiRect area = gdi_rect_to_device(&dc->state, rect);
    normalize(&area);
    if (area.left >= area.right || area.top >= area.bottom) return true;
    for_clipped(dc, area, NULL, fill_span, &value);
    return true;
}

bool rr_gdi_frame_rect(RRGdiObject *handle, const RRGdiRect *rect, const RRGdiObject *brush_handle)
{
    GdiDC *dc = gdi_dc(handle);
    const GdiBrush *brush = gdi_typed(brush_handle, RR_GDI_BRUSH);
    if (!dc || !rect || !brush) return false;
    if (rect->right < rect->left || rect->bottom < rect->top) return true;
    uint32_t value;
    if (!brush_value(dc, brush, &value)) return true;
    int32_t l = rect->left, t = rect->top, r = rect->right, b = rect->bottom;
    const RRGdiRect edges[4] = {
        {l, t, r, t + 1},
        {l, b - 1, r, b},
        {l, t + 1, l + 1, b - 1},
        {r - 1, t + 1, r, b - 1},
    };
    for (int i = 0; i < 4; ++i) {
        RRGdiRect area = gdi_rect_to_device(&dc->state, &edges[i]);
        normalize(&area);
        if (area.left < area.right && area.top < area.bottom) for_clipped(dc, area, NULL, fill_span, &value);
    }
    return true;
}

static void invert_span(GdiDC *dc, const RRGdiRect *span, void *context)
{
    uint32_t mask = *(const uint32_t *)context;
    const GdiBitmap *bitmap = dc->state.bitmap;
    for (int32_t y = span->top; y < span->bottom; ++y)
        for (int32_t x = span->left; x < span->right; ++x) put_pixel(bitmap, x, y, get_pixel(bitmap, x, y) ^ mask);
}

bool rr_gdi_pat_blt(RRGdiObject *handle, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t rop)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return false;
    RRGdiRect logical = {x, y, x + width, y + height};
    RRGdiRect area = gdi_rect_to_device(&dc->state, &logical);
    if (area.left > area.right) { int32_t t = area.left; area.left = area.right; area.right = t; }
    if (area.top > area.bottom) { int32_t t = area.top; area.top = area.bottom; area.bottom = t; }
    const GdiBitmap *bitmap = dc->state.bitmap;
    uint32_t all = bitmap->bpp >= 32 ? 0xffffffffu : (1u << bitmap->bpp) - 1;
    uint32_t value = 0;
    switch (rop) {
    case RR_GDI_BLACKNESS: value = 0; break;
    case RR_GDI_WHITENESS: value = bitmap->bpp <= 8 ? all : gdi_device_color(bitmap, 0xffffff); break;
    case RR_GDI_PATCOPY:
        if (!brush_value(dc, dc->state.brush, &value)) return true;
        break;
    case RR_GDI_DSTINVERT:
        value = bitmap->bpp == 32 ? 0xffffff : all;
        for_clipped(dc, area, NULL, invert_span, &value);
        return true;
    case RR_GDI_PATINVERT:
        if (!brush_value(dc, dc->state.brush, &value)) return true;
        for_clipped(dc, area, NULL, invert_span, &value);
        return true;
    default: return false;
    }
    for_clipped(dc, area, NULL, fill_span, &value);
    return true;
}

typedef struct LineJob {
    uint32_t value;
    int32_t x, y;
} LineJob;

static void dot_span(GdiDC *dc, const RRGdiRect *span, void *context)
{
    (void)span;
    const LineJob *job = context;
    put_pixel(dc->state.bitmap, job->x, job->y, job->value);
}

static void plot(GdiDC *dc, int32_t x, int32_t y, uint32_t value)
{
    LineJob job = {value, x, y};
    for_clipped(dc, (RRGdiRect){x, y, x + 1, y + 1}, NULL, dot_span, &job);
}

static int64_t floor_div(int64_t a, int64_t b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

static void thin_line(GdiDC *dc, RRGdiPoint a, RRGdiPoint b, uint32_t value)
{
    int32_t dx = b.x - a.x, dy = b.y - a.y;
    int32_t adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    if (!adx && !ady) return;
    if (adx >= ady) {
        int32_t step = dx < 0 ? -1 : 1;
        for (int32_t i = 0; i < adx; ++i)
            plot(dc, a.x + i * step, a.y + (int32_t)floor_div((int64_t)dy * i * 2 + adx - 1, (int64_t)adx * 2), value);
    } else {
        int32_t step = dy < 0 ? -1 : 1;
        for (int32_t i = 0; i < ady; ++i)
            plot(dc, a.x + (int32_t)floor_div((int64_t)dx * i * 2 + ady - 1, (int64_t)ady * 2), a.y + i * step, value);
    }
}

/* Pens for widths 2 to 6, in 1/16 pixel, counterclockwise on screen from the corner just before the +x axis. */
static const int8_t pen2[] = {8, 16, 16, 0, 8, -16, -8, -16, -16, 0, -8, 16};
static const int8_t pen3[] = {24, 8, 24, -8, 8, -24, -8, -24, -24, -8, -24, 8, -8, 24, 8, 24};
static const int8_t pen4[] = {32, 8, 32, -8, 24, -24, 8, -32, -8, -32, -24, -24, -32, -8, -32, 8, -24, 24, -8, 32,
                              8, 32, 24, 24};
static const int8_t pen5[] = {40, 8, 40, -8, 32, -24, 24, -32, 8, -40, -8, -40, -24, -32, -32, -24, -40, -8, -40, 8,
                              -32, 24, -24, 32, -8, 40, 8, 40, 24, 32, 32, 24};
static const int8_t pen6[] = {48, 8, 48, -8, 40, -24, 24, -40, 8, -48, -8, -48, -24, -40, -40, -24, -48, -8, -48, 8,
                              -40, 24, -24, 40, -8, 48, 8, 48, 24, 40, 40, 24};

static int pen_shape(int32_t width, int32_t pen[16][2])
{
    static const int8_t *const shapes[] = {pen2, pen3, pen4, pen5, pen6};
    static const uint8_t sizes[] = {6, 8, 12, 16, 16};
    if (width <= 6) {
        const int8_t *shape = shapes[width - 2];
        for (int i = 0; i < sizes[width - 2]; ++i) pen[i][0] = shape[2 * i], pen[i][1] = shape[2 * i + 1];
        return sizes[width - 2];
    }
    static const int16_t unit[16][2] = {{4017, 799},   {4017, -799},  {3406, -2276}, {2276, -3406},
                                        {799, -4017},  {-799, -4017}, {-2276, -3406}, {-3406, -2276},
                                        {-4017, -799}, {-4017, 799},  {-3406, 2276}, {-2276, 3406},
                                        {-799, 4017},  {799, 4017},   {2276, 3406},  {3406, 2276}};
    int64_t radius = 8 * (int64_t)width;
    for (int i = 0; i < 16; ++i)
        for (int k = 0; k < 2; ++k) {
            int64_t v = radius * unit[i][k];
            pen[i][k] = (int32_t)(v >= 0 ? (v + 2048) >> 12 : -((-v + 2048) >> 12));
        }
    return 16;
}

static int32_t pull_in(int32_t v)
{
    return v > 0 ? v - 1 : v < 0 ? v + 1 : 0;
}

static void fill_outline(GdiDC *dc, const int32_t (*point)[2], int count, uint32_t value)
{
    int32_t top = point[0][1], bottom = point[0][1];
    for (int i = 1; i < count; ++i) {
        if (point[i][1] < top) top = point[i][1];
        if (point[i][1] > bottom) bottom = point[i][1];
    }
    int32_t first = (int32_t)-floor_div(-(int64_t)top, 16), last = (int32_t)-floor_div(-(int64_t)bottom, 16);
    for (int32_t row = first; row < last; ++row) {
        int64_t sy = 16 * (int64_t)row;
        int32_t cross[40];
        int crossings = 0;
        for (int i = 0; i < count && crossings < 40; ++i) {
            int64_t x0 = point[i][0], y0 = point[i][1];
            int64_t x1 = point[(i + 1) % count][0], y1 = point[(i + 1) % count][1];
            if (y0 == y1 || sy < (y0 < y1 ? y0 : y1) || sy >= (y0 < y1 ? y1 : y0)) continue;
            int64_t numerator = x0 * (y1 - y0) + (sy - y0) * (x1 - x0), denominator = 16 * (y1 - y0);
            if (denominator < 0) numerator = -numerator, denominator = -denominator;
            int32_t x = (int32_t)-floor_div(-numerator, denominator);
            int k = crossings++;
            while (k > 0 && cross[k - 1] > x) cross[k] = cross[k - 1], --k;
            cross[k] = x;
        }
        for (int k = 0; k + 1 < crossings; k += 2)
            if (cross[k] < cross[k + 1])
                for_clipped(dc, (RRGdiRect){cross[k], row, cross[k + 1], row + 1}, NULL, fill_span, &value);
    }
}

static void wide_line(GdiDC *dc, RRGdiPoint a, RRGdiPoint b, int32_t width, uint32_t value)
{
    int32_t pen[16][2];
    int n = pen_shape(width, pen);
    int64_t dx = (int64_t)b.x - a.x, dy = (int64_t)b.y - a.y;
    if (!dx && !dy) dx = 1;
    int best = 0;
    int64_t most = dy * pen[0][0] - dx * pen[0][1];
    for (int i = 1; i < n; ++i) {
        int64_t reach = dy * pen[i][0] - dx * pen[i][1];
        if (reach > most) most = reach, best = i;
    }
    int before = (best + n - 1) % n, after = (best + 1) % n, pair = -1;
    if (dy * pen[before][0] - dx * pen[before][1] == most) pair = before;
    else if (dy * pen[after][0] - dx * pen[after][1] == most) pair = best;
    int side = pair < 0 ? best : pair < n / 2 ? pair : (pair + 1) % n, other = (side + n / 2) % n;
    int32_t outline[20][2];
    int count = 0;
    const int32_t ends[2][2] = {{16 * a.x, 16 * a.y}, {16 * b.x, 16 * b.y}};
    for (int end = 0; end < 2; ++end) {
        int from = end ? other : side, to = end ? side : other;
        const int32_t *at = ends[end];
        outline[count][0] = at[0] + pen[from][0], outline[count][1] = at[1] + pen[from][1], ++count;
        for (int i = (from + 1) % n; i != to; i = (i + 1) % n)
            outline[count][0] = at[0] + pull_in(pen[i][0]), outline[count][1] = at[1] + pull_in(pen[i][1]), ++count;
        outline[count][0] = at[0] + pen[to][0], outline[count][1] = at[1] + pen[to][1], ++count;
    }
    fill_outline(dc, (const int32_t(*)[2])outline, count, value);
}

bool rr_gdi_line_to(RRGdiObject *handle, int32_t x, int32_t y)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return false;
    GdiState *state = &dc->state;
    RRGdiPoint a = gdi_to_device(state, state->position.x, state->position.y), b = gdi_to_device(state, x, y);
    state->position = (RRGdiPoint){x, y};
    const GdiPen *pen = state->pen;
    if (pen->style == RR_GDI_PS_NULL) return true;
    uint32_t value = gdi_device_color(state->bitmap, pen->color);
    int32_t width = pen->width ? gdi_scale_x(state, pen->width) : 0;
    if (width < 0) width = -width;
    if (width <= 1) thin_line(dc, a, b, value);
    else wide_line(dc, a, b, width, value);
    return true;
}

typedef struct BlendJob {
    const GdiBitmap *source;
    int32_t x, y, width, height, sx, sy, source_width, source_height;
    uint8_t constant;
    bool source_alpha;
} BlendJob;

static unsigned blend_div(unsigned value) { return (value + 127) / 255; }

static void blend_span(GdiDC *dc, const RRGdiRect *span, void *context)
{
    const BlendJob *job = context;
    const GdiBitmap *bitmap = dc->state.bitmap;
    bool converted = bitmap->bpp != 32;
    unsigned k = job->constant;
    for (int32_t y = span->top; y < span->bottom; ++y) {
        int32_t sy = job->sy + (int32_t)(((int64_t)(2 * (y - job->y) + 1) * job->source_height) / (2 * job->height));
        for (int32_t x = span->left; x < span->right; ++x) {
            int32_t sx = job->sx + (int32_t)(((int64_t)(2 * (x - job->x) + 1) * job->source_width) / (2 * job->width));
            uint32_t s = get_pixel(job->source, sx, sy), d = get_pixel(bitmap, x, y);
            if (converted) d = device_rgb(bitmap, d);
            unsigned sa = s >> 24;
            bool plain = !job->source_alpha || (sa == 255 && k != 255);
            unsigned alpha = k == 255 ? sa : blend_div(sa * k);
            uint32_t out = 0;
            for (unsigned shift = 0; shift < 32; shift += 8) {
                unsigned sc = (s >> shift) & 255, dc_ = (d >> shift) & 255, value;
                if (plain) value = blend_div(sc * k + dc_ * (255 - k));
                else value = (k == 255 ? sc : blend_div(sc * k)) + blend_div(dc_ * (255 - alpha));
                out |= (value > 255 ? 255 : value) << shift;
            }
            /* Other depths take the blended color the way text and fills store theirs. */
            if (converted) out = gdi_device_color(bitmap, (out >> 16 & 255) | (out & 0xff00) | (out & 255) << 16);
            put_pixel(bitmap, x, y, out);
        }
    }
}

bool rr_gdi_alpha_blend(RRGdiObject *dest, int32_t x, int32_t y, int32_t width, int32_t height, RRGdiObject *source,
                        int32_t sx, int32_t sy, int32_t source_width, int32_t source_height, uint8_t constant_alpha,
                        bool source_alpha)
{
    GdiDC *dc = gdi_dc(dest), *from = gdi_dc(source);
    if (!dc || !from || width <= 0 || height <= 0 || source_width <= 0 || source_height <= 0) return false;
    const GdiBitmap *bits = from->state.bitmap;
    if (bits->bpp != 32) return false;
    if (sx < 0 || sy < 0 || sx + source_width > bits->width || sy + source_height > bits->height) return false;
    RRGdiPoint origin = gdi_to_device(&dc->state, x, y), end = gdi_to_device(&dc->state, x + width, y + height);
    BlendJob job = {bits, origin.x, origin.y, end.x - origin.x, end.y - origin.y, sx, sy, source_width, source_height,
                    constant_alpha, source_alpha};
    if (job.width <= 0 || job.height <= 0) return true;
    for_clipped(dc, (RRGdiRect){origin.x, origin.y, end.x, end.y}, NULL, blend_span, &job);
    return true;
}

static bool row_inside(const GdiBitmap *bitmap, int x, int y, int count)
{
    return bitmap && x >= 0 && y >= 0 && count >= 0 && y < bitmap->height && count <= bitmap->width - x;
}

bool rr_gdi_read_rgb(const RRGdiObject *handle, int x, int y, int count, uint32_t *rgb)
{
    const GdiBitmap *bitmap = gdi_typed(handle, RR_GDI_BITMAP);
    if (!row_inside(bitmap, x, y, count)) return false;
    const uint8_t *row = row_of(bitmap, y);
    if (bitmap->bpp == 32) {
        memcpy(rgb, row + (size_t)x * 4, (size_t)count * 4);
        for (int i = 0; i < count; ++i) rgb[i] &= 0xffffff;
    } else if (bitmap->bpp == 24) {
        row += (size_t)x * 3;
        for (int i = 0; i < count; ++i) rgb[i] = (uint32_t)row[i * 3] | (uint32_t)row[i * 3 + 1] << 8 | (uint32_t)row[i * 3 + 2] << 16;
    } else if (bitmap->bpp == 8 && bitmap->color_count == 256) {
        const uint8_t(*colors)[4] = bitmap->colors;
        row += x;
        for (int i = 0; i < count; ++i) memcpy(&rgb[i], colors[row[i]], 4), rgb[i] &= 0xffffff;
    } else if (bitmap->bpp == 16) {
        bool wide_green = bitmap->masks[1] == 0x07e0;
        row += (size_t)x * 2;
        for (int i = 0; i < count; ++i) {
            uint32_t pixel = (uint32_t)row[i * 2] | (uint32_t)row[i * 2 + 1] << 8, blue = pixel & 31;
            uint32_t red = wide_green ? pixel >> 11 : pixel >> 10 & 31, green = wide_green ? pixel >> 5 & 63 : pixel >> 5 & 31;
            green = wide_green ? green << 2 | green >> 4 : green << 3 | green >> 2;
            rgb[i] = (red << 3 | red >> 2) << 16 | green << 8 | blue << 3 | blue >> 2;
        }
    } else for (int i = 0; i < count; ++i) rgb[i] = device_rgb(bitmap, get_pixel(bitmap, x + i, y));
    return true;
}

bool rr_gdi_write_rgb(RRGdiObject *handle, int x, int y, int count, const uint32_t *rgb)
{
    const GdiBitmap *bitmap = gdi_typed(handle, RR_GDI_BITMAP);
    uint32_t last = 0, value = 0;
    if (!row_inside(bitmap, x, y, count)) return false;
    uint8_t *row = row_of(bitmap, y);
    if (bitmap->bpp == 32) {
        for (int i = 0; i < count; ++i) put32(row + (size_t)(x + i) * 4, rgb[i] & 0xffffff);
        return true;
    }
    if (bitmap->bpp == 16) {
        bool wide_green = bitmap->masks[1] == 0x07e0;
        row += (size_t)x * 2;
        for (int i = 0; i < count; ++i) {
            uint32_t c = rgb[i], high = wide_green ? (c >> 8 & 0xf800) | (c >> 5 & 0x7e0) : (c >> 9 & 0x7c00) | (c >> 6 & 0x3e0);
            uint16_t pixel = (uint16_t)(high | (c >> 3 & 31));
            memcpy(row + i * 2, &pixel, 2);
        }
        return true;
    }
    for (int i = 0; i < count; ++i) {
        uint32_t color = rgb[i] & 0xffffff;
        if (!i || color != last) last = color, value = gdi_device_color(bitmap, color >> 16 | (color & 0xff00) | (color & 255) << 16);
        put_pixel(bitmap, x + i, y, value);
    }
    return true;
}

bool rr_gdi_copy_pixels(RRGdiObject *to, int x, int y, const RRGdiObject *from, int from_x, int from_y, int width, int height)
{
    const GdiBitmap *out = gdi_typed(to, RR_GDI_BITMAP), *in = gdi_typed(from, RR_GDI_BITMAP);
    if (!out || !in || out->bpp != in->bpp || (in->bpp != 8 && in->bpp < 16) || (in->bpp > 8 && memcmp(out->masks, in->masks, sizeof in->masks))) return false;
    size_t bytes = in->bpp / 8u;
    uint8_t nearest[256]; /* other palettes: what each of the source's colors becomes */
    bool mapped = in->bpp == 8 && (in->color_count != out->color_count || memcmp(in->colors, out->colors, in->color_count * sizeof in->colors[0]));
    if (mapped && in->bits == out->bits) return false;
    for (unsigned i = 0; mapped && i < 256; ++i) {
        uint32_t c = device_rgb(in, i);
        nearest[i] = (uint8_t)gdi_device_color(out, c >> 16 | (c & 0xff00) | (c & 255) << 16);
    }
    for (int i = 0; i < height; ++i) {
        int row = out->bits == in->bits && y > from_y ? height - 1 - i : i;
        uint8_t *to_row = row_of(out, y + row) + (size_t)x * bytes;
        const uint8_t *from_row = row_of(in, from_y + row) + (size_t)from_x * bytes;
        if (mapped) for (int k = 0; k < width; ++k) to_row[k] = nearest[from_row[k]];
        else memmove(to_row, from_row, (size_t)width * bytes);
    }
    return true;
}
