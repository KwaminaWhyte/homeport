/* GradientFill: rectangles and triangles whose color goes from one corner to the others. */
#include "kit.h"

#include "../compat/gdi_internal.h"
#include "blit.h"

typedef struct Corner {
    int64_t x, y;
    int color[3]; /* red, green, blue, 16 bits each */
} Corner;

enum { SPAN = 256, FARTHEST = 1 << 27 }; /* GDI's own space is that large */

/* Writes the pixels of a row that show; `count` is at most SPAN. */
static void put_span(const GdiDC *dc, int x, int y, int count, const uint32_t *rgb)
{
    for (int from = 0; from < count;) {
        int to = from;
        while (to < count && kit_point_shows(dc, x + to, y)) ++to;
        if (to > from) rr_gdi_write_rgb(&dc->state.bitmap->base, x + from, y, to - from, rgb + from);
        from = to + 1;
    }
}

static int whole(int64_t value, int64_t most) { return (int)(value < 0 ? 0 : value > most ? most : value); }

static void fill_box(const GdiDC *dc, Corner a, Corner b, bool down)
{
    const GdiBitmap *bitmap = dc->state.bitmap;
    if (down ? a.y > b.y : a.x > b.x) { const Corner other = a; a = b, b = other; }
    const int left = whole(min(a.x, b.x), bitmap->width), right = whole(max(a.x, b.x), bitmap->width);
    const int top = whole(a.y < b.y ? a.y : b.y, bitmap->height), bottom = whole(a.y < b.y ? b.y : a.y, bitmap->height);
    const int64_t start = down ? a.y : a.x, length = down ? b.y - a.y : b.x - a.x;
    uint32_t rgb[SPAN];
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; x += SPAN) {
            const int count = min(right - x, SPAN);
            for (int i = 0; i < count; ++i) {
                const int64_t at = (down ? y : x + i) - start;
                rgb[i] = 0;
                for (int part = 0; part < 3; ++part)
                    rgb[i] = rgb[i] << 8 | (uint32_t)(((length - at) * a.color[part] + at * b.color[part]) / length >> 8);
            }
            put_span(dc, x, y, count, rgb);
        }
    }
}

/* On which side of the line from a to b a point lies, and how far; the two that share an edge do not both draw it. */
static int64_t side(const Corner *a, const Corner *b, int64_t x, int64_t y) { return (b->x - a->x) * (y - a->y) - (b->y - a->y) * (x - a->x); }
static bool own_edge(const Corner *a, const Corner *b) { return a->y == b->y ? b->x > a->x : b->y < a->y; }

static void fill_triangle(const GdiDC *dc, Corner a, Corner b, Corner c)
{
    const GdiBitmap *bitmap = dc->state.bitmap;
    if (side(&a, &b, c.x, c.y) < 0) { const Corner other = b; b = c, c = other; }
    const int64_t area = side(&a, &b, c.x, c.y);
    if (!area) return;
    const int left = whole(min(a.x, min(b.x, c.x)), bitmap->width), right = whole(max(a.x, max(b.x, c.x)), bitmap->width);
    const int top = whole(min(a.y, min(b.y, c.y)), bitmap->height), bottom = whole(max(a.y, max(b.y, c.y)), bitmap->height);
    const int64_t edge_a = own_edge(&b, &c) ? 0 : 1, edge_b = own_edge(&c, &a) ? 0 : 1, edge_c = own_edge(&a, &b) ? 0 : 1;
    uint32_t rgb[SPAN];
    for (int y = top; y < bottom; ++y) {
        int count = 0, first = 0;
        for (int x = left; x < right; ++x) {
            const int64_t of_a = side(&b, &c, x, y), of_b = side(&c, &a, x, y), of_c = side(&a, &b, x, y);
            if (of_a < edge_a || of_b < edge_b || of_c < edge_c) { if (count) break; continue; }
            if (!count) first = x;
            uint32_t pixel = 0;
            for (int part = 0; part < 3; ++part)
                pixel = pixel << 8 | (uint32_t)(((double)of_a * a.color[part] + (double)of_b * b.color[part] + (double)of_c * c.color[part]) / (double)area) >> 8;
            rgb[count++] = pixel;
            if (count == SPAN) put_span(dc, first, y, count, rgb), first += count, count = 0;
        }
        put_span(dc, first, y, count, rgb);
    }
}

BOOL WINAPI GdiGradientFill(HDC handle, PTRIVERTEX vertices, ULONG vertex_count, PVOID mesh, ULONG mesh_count, ULONG mode)
{
    const GdiDC *dc = gdi_dc(handle);
    const ULONG each = mode == GRADIENT_FILL_TRIANGLE ? 3 : 2;
    const ULONG *corners = mesh;
    if (!dc || !vertices || !mesh || mode > GRADIENT_FILL_TRIANGLE) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    for (int drawn = 0; drawn < 2; ++drawn) { /* nothing is drawn when one part is wrong */
        for (ULONG i = 0; i < mesh_count; ++i) {
            Corner at[3] = {{0}};
            for (ULONG k = 0; k < each; ++k) {
                const ULONG which = corners[(size_t)i * each + k];
                if (which >= vertex_count) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
                const TRIVERTEX *from = &vertices[which];
                const RRGdiPoint point = gdi_to_device(&dc->state, from->x, from->y);
                if (point.x < -FARTHEST || point.x > FARTHEST || point.y < -FARTHEST || point.y > FARTHEST) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
                at[k] = (Corner){point.x, point.y, {from->Red, from->Green, from->Blue}};
            }
            if (!drawn) continue;
            if (mode == GRADIENT_FILL_TRIANGLE) fill_triangle(dc, at[0], at[1], at[2]);
            else fill_box(dc, at[0], at[1], mode == GRADIENT_FILL_RECT_V);
        }
    }
    kit_dc_changed(handle);
    return TRUE;
}
