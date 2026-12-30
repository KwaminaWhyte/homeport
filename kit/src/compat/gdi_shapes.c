/* Polygons, curves, ellipses and rounded rectangles, and the regions made of them. */
#include "gdi_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool pen_draws(const GdiDC *dc) { return (dc->state.pen->style & 15) != RR_GDI_PS_NULL; }

/* Rows of an area, one run of points at a time. */
typedef void (*RunFn)(void *context, int32_t row, int32_t from, int32_t to);

typedef struct Crossing { int32_t x; int turn; } Crossing;

static int by_x(const void *a, const void *b)
{
    const Crossing *one = a, *other = b;
    return one->x < other->x ? -1 : one->x > other->x;
}

static int64_t rounded_up(int64_t a, int64_t b) /* b > 0 */
{
    return a >= 0 ? (a + b - 1) / b : -(-a / b);
}

/* A point is inside when its middle is; one on a left or upper edge is, and one on a right or lower edge is not. */
static bool polygon_runs(const RRGdiPoint *points, const int32_t *counts, int polygons, bool winding, RRGdiRect limit, RunFn run, void *context)
{
    int total = 0;
    int32_t top = INT32_MAX, bottom = INT32_MIN;
    for (int i = 0; i < polygons; ++i) total += counts[i];
    for (int i = 0; i < total; ++i) {
        if (points[i].y < top) top = points[i].y;
        if (points[i].y > bottom) bottom = points[i].y;
    }
    if (top < limit.top) top = limit.top;
    if (bottom > limit.bottom) bottom = limit.bottom;
    Crossing *crossings = malloc((size_t)(total ? total : 1) * sizeof *crossings);
    if (!crossings) return false;
    for (int32_t row = top; row < bottom; ++row) {
        int count = 0;
        const RRGdiPoint *p = points;
        for (int i = 0; i < polygons; p += counts[i++]) {
            for (int k = 0; k < counts[i]; ++k) {
                RRGdiPoint a = p[k], b = p[k + 1 == counts[i] ? 0 : k + 1];
                int turn = a.y < b.y ? 1 : -1;
                if (turn < 0) { RRGdiPoint t = a; a = b, b = t; }
                if (a.y == b.y || row < a.y || row >= b.y) continue;
                int64_t x = a.x + rounded_up(((int64_t)row - a.y) * ((int64_t)b.x - a.x), (int64_t)b.y - a.y);
                crossings[count++] = (Crossing){(int32_t)x, turn};
            }
        }
        qsort(crossings, (size_t)count, sizeof *crossings, by_x);
        for (int k = 0, inside = 0; k + 1 < count; ++k) {
            inside = winding ? inside + crossings[k].turn : !inside;
            if (inside && crossings[k].x < crossings[k + 1].x) run(context, row, crossings[k].x, crossings[k + 1].x);
        }
    }
    free(crossings);
    return true;
}

static void brush_run(void *context, int32_t row, int32_t from, int32_t to)
{
    GdiDC *dc = context;
    gdi_paint_brush(dc, (RRGdiRect){from, row, to, row + 1}, dc->state.brush, (unsigned)(dc->state.rop2 - 1));
}

static RRGdiPoint *device_points(const GdiDC *dc, const RRGdiPoint *points, int count)
{
    RRGdiPoint *out = count > 0 ? malloc((size_t)count * sizeof *out) : NULL;
    for (int i = 0; out && i < count; ++i) out[i] = gdi_to_device(&dc->state, points[i].x, points[i].y);
    return out;
}

static RRGdiRect surface(const GdiDC *dc) { return (RRGdiRect){0, 0, dc->state.bitmap->width, dc->state.bitmap->height}; }

bool rr_gdi_polyline(RRGdiObject *handle, const RRGdiPoint *points, int count)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || !points || count < 2) return false;
    RRGdiPoint *at = device_points(dc, points, count);
    if (!at) return false;
    dc->dash_at = 0;
    for (int i = 1; i < count; ++i) gdi_line(dc, at[i - 1], at[i]);
    free(at);
    return true;
}

bool rr_gdi_poly_polygon(RRGdiObject *handle, const RRGdiPoint *points, const int32_t *counts, int polygons)
{
    GdiDC *dc = gdi_dc(handle);
    int total = 0;
    if (!dc || !points || !counts || polygons < 1) return false;
    for (int i = 0; i < polygons; total += counts[i++]) if (counts[i] < 2 || counts[i] > 1 << 20) return false;
    RRGdiPoint *at = device_points(dc, points, total);
    bool done = at && (dc->state.brush->hollow || polygon_runs(at, counts, polygons, dc->state.poly_mode == 2, surface(dc), brush_run, dc));
    const RRGdiPoint *p = at;
    for (int i = 0; done && i < polygons; p += counts[i++]) {
        dc->dash_at = 0;
        for (int k = 0; k < counts[i]; ++k) gdi_line(dc, p[k], p[k + 1 == counts[i] ? 0 : k + 1]);
    }
    free(at);
    return done;
}

/* Each curve continues from the last one's end; its length sets how many lines stand for it. */
bool rr_gdi_poly_bezier(RRGdiObject *handle, const RRGdiPoint *points, int count)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || !points || count < 4 || count % 3 != 1) return false;
    RRGdiPoint *at = device_points(dc, points, count);
    if (!at) return false;
    dc->dash_at = 0;
    for (int i = 0; i + 3 < count; i += 3) {
        const RRGdiPoint *p = at + i;
        double length = 0;
        for (int k = 0; k < 3; ++k) length += hypot((double)p[k + 1].x - p[k].x, (double)p[k + 1].y - p[k].y);
        int steps = length < 32 ? 8 : length > 4096 ? 1024 : (int)(length / 4);
        RRGdiPoint from = p[0];
        for (int k = 1; k <= steps; ++k) {
            double t = (double)k / steps, u = 1 - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
            RRGdiPoint to = {(int32_t)lround(a * p[0].x + b * p[1].x + c * p[2].x + d * p[3].x),
                             (int32_t)lround(a * p[0].y + b * p[1].y + c * p[2].y + d * p[3].y)};
            gdi_line(dc, from, to);
            from = to;
        }
    }
    free(at);
    return true;
}

/* A box with elliptic corners; they are as wide and high as across and down say, both corners of a side together. */
typedef struct Round { int32_t left, top, width, height; double across, down; } Round;

static Round round_of(int32_t left, int32_t top, int32_t width, int32_t height, double across, double down)
{
    Round r = {left, top, width, height, fmin(fmax(across, 0), width), fmin(fmax(down, 0), height)};
    if (r.across <= 1 || r.down <= 1) r.across = r.down = 0;
    return r;
}

/* How far the edge is in from the box's side in a row, 0 being the box's first one. */
static int32_t inset(const Round *r, int32_t row)
{
    double middle = row + 0.5, from_edge = fmin(middle, r->height - middle), half = r->down / 2;
    if (from_edge >= half) return 0;
    double up = (half - from_edge) / half;
    return (int32_t)floor(r->across / 2 * (1 - sqrt(fmax(0, 1 - up * up))) + 0.5);
}

typedef struct Sweep {
    GdiDC *dc;
    RRGdiSweep kind;
    double x, y, from, to; /* the middle, and the angles of a pie's sides, counterclockwise on the screen */
    double sx, sy, ex, ey; /* a chord's ends */
} Sweep;

static bool in_sweep(const Sweep *s, bool edge, int32_t column, int32_t row)
{
    if (s->kind == RR_GDI_WHOLE || s->from == s->to) return true;
    double x = column + 0.5, y = row + 0.5;
    if (s->kind == RR_GDI_CHORD && !edge) return (s->ex - s->sx) * -(y - s->sy) + (s->ey - s->sy) * (x - s->sx) <= 0;
    double angle = atan2(s->y - y, x - s->x);
    if (s->from < s->to) return angle >= s->from && angle <= s->to;
    return angle >= s->from || angle <= s->to;
}

static void sweep_run(const Sweep *s, bool edge, int32_t row, int32_t from, int32_t to)
{
    GdiDC *dc = s->dc;
    RRGdiRect all = surface(dc);
    if (from < all.left) from = all.left;
    if (to > all.right) to = all.right;
    if (row < all.top || row >= all.bottom) return;
    bool whole = s->kind == RR_GDI_WHOLE || s->from == s->to;
    for (int32_t next; from < to; from = next) {
        for (next = whole ? to : from; next < to && in_sweep(s, edge, next, row); ++next) {}
        if (next > from && edge) gdi_paint_pen(dc, (RRGdiRect){from, row, next, row + 1});
        else if (next > from) brush_run(dc, row, from, next);
        if (next == from) ++next;
    }
}

static void paint_round(const Sweep *s, const Round *box, bool outlined, int32_t width, bool filled)
{
    Round outer = *box, inner = {0};
    if (outlined && width > 1) {
        bool inside = (s->dc->state.pen->style & 15) == 6; /* PS_INSIDEFRAME */
        if (!inside) outer = round_of(box->left - width / 2, box->top - width / 2, box->width - 1 + width, box->height - 1 + width,
                                      box->across ? box->across - 1 + width : 0, box->down ? box->down - 1 + width : 0);
        inner = round_of(outer.left + width, outer.top + width, outer.width - 2 * width, outer.height - 2 * width, outer.across - 2 * width, outer.down - 2 * width);
    }
    for (int32_t row = 0; row < outer.height; ++row) {
        int32_t y = outer.top + row, in = inset(&outer, row), from = outer.left + in, to = outer.left + outer.width - in;
        int32_t fill_from = from, fill_to = to;
        if (outlined && width > 1) {
            int32_t inner_row = y - inner.top;
            bool open = inner.width > 0 && inner_row >= 0 && inner_row < inner.height;
            int32_t deeper = open ? inset(&inner, inner_row) : 0;
            fill_from = open ? inner.left + deeper : to, fill_to = open ? inner.left + inner.width - deeper : to;
        } else if (outlined) {
            /* One point of line, or as many as the next row out leaves open. */
            bool upper = row < outer.height / 2;
            int32_t beyond = upper ? row - 1 : row + 1;
            int32_t reach = beyond < 0 || beyond >= outer.height ? outer.width : inset(&outer, beyond);
            fill_from = outer.left + (reach > in + 1 ? reach : in + 1), fill_to = outer.left + outer.width - (reach > in + 1 ? reach : in + 1);
        }
        if (fill_from >= fill_to) fill_from = fill_to = to;
        if (filled) sweep_run(s, false, y, fill_from, fill_to);
        if (outlined) sweep_run(s, true, y, from, fill_from), sweep_run(s, true, y, fill_to, to);
    }
}

bool rr_gdi_rounded(RRGdiObject *handle, const RRGdiRect *rect, const RRGdiSize *corner, RRGdiSweep kind, RRGdiPoint start, RRGdiPoint end)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || !rect) return false;
    RRGdiRect area = gdi_rect_to_device(&dc->state, rect);
    if (area.left > area.right) { int32_t t = area.left; area.left = area.right, area.right = t; }
    if (area.top > area.bottom) { int32_t t = area.top; area.top = area.bottom, area.bottom = t; }
    bool outlined = pen_draws(dc), filled = kind != RR_GDI_ARC && !dc->state.brush->hollow;
    if (!outlined) --area.right, --area.bottom; /* as Rectangle does */
    int32_t width = area.right - area.left, height = area.bottom - area.top;
    if (width <= 0 || height <= 0) return true;
    double across = corner ? fabs((double)gdi_scale_x(&dc->state, corner->cx)) : width, down = corner ? fabs((double)gdi_scale_y(&dc->state, corner->cy)) : height;
    Round box = round_of(area.left, area.top, width, height, across, down);
    Sweep sweep = {.dc = dc, .kind = kind, .x = area.left + width / 2.0, .y = area.top + height / 2.0};
    dc->dash_at = 0;
    if (kind == RR_GDI_WHOLE) return paint_round(&sweep, &box, outlined, gdi_pen_width(dc), filled), true;
    RRGdiPoint a = gdi_to_device(&dc->state, start.x, start.y), b = gdi_to_device(&dc->state, end.x, end.y);
    if (dc->state.arc_direction == 2) { RRGdiPoint t = a; a = b, b = t; } /* AD_CLOCKWISE */
    sweep.from = atan2(sweep.y - a.y, a.x - sweep.x), sweep.to = atan2(sweep.y - b.y, b.x - sweep.x);
    /* Where the two rays meet the curve. */
    double rx = width / 2.0, ry = height / 2.0;
    for (int i = 0; i < 2; ++i) {
        double angle = i ? sweep.to : sweep.from, dx = cos(angle), dy = -sin(angle), reach = 1 / sqrt(dx * dx / (rx * rx) + dy * dy / (ry * ry));
        *(i ? &sweep.ex : &sweep.sx) = sweep.x + dx * reach, *(i ? &sweep.ey : &sweep.sy) = sweep.y + dy * reach;
    }
    paint_round(&sweep, &box, outlined, gdi_pen_width(dc), filled);
    if (kind == RR_GDI_ARC || !outlined || sweep.from == sweep.to) return true;
    RRGdiPoint middle = {(int32_t)floor(sweep.x), (int32_t)floor(sweep.y)}, one = {(int32_t)floor(sweep.sx), (int32_t)floor(sweep.sy)}, other = {(int32_t)floor(sweep.ex), (int32_t)floor(sweep.ey)};
    if (one.x == area.right) --one.x;
    if (one.y == area.bottom) --one.y;
    if (other.x == area.right) --other.x;
    if (other.y == area.bottom) --other.y;
    if (kind == RR_GDI_CHORD) gdi_line(dc, one, other);
    else gdi_line(dc, one, middle), gdi_line(dc, middle, other);
    return true;
}

/* Regions */

typedef struct Runs { RRGdiRect *rects; int count, room; bool full; } Runs;

static void keep_run(void *context, int32_t row, int32_t from, int32_t to)
{
    Runs *runs = context;
    if (runs->count == runs->room) {
        int room = runs->room ? runs->room * 2 : 64;
        RRGdiRect *grown = realloc(runs->rects, (size_t)room * sizeof *grown);
        if (!grown) { runs->full = true; return; }
        runs->rects = grown, runs->room = room;
    }
    runs->rects[runs->count++] = (RRGdiRect){from, row, to, row + 1};
}

static RRGdiObject *region_of(Runs *runs)
{
    RRGdiObject *region = runs->full ? NULL : rr_gdi_create_region(runs->rects, runs->count);
    free(runs->rects);
    return region;
}

RRGdiObject *rr_gdi_create_rounded_region(const RRGdiRect *rect, const RRGdiSize *corner)
{
    Runs runs = {0};
    /* As Windows makes them, without the last column and row. */
    int32_t width = abs(rect->right - rect->left) - 1, height = abs(rect->bottom - rect->top) - 1;
    Round box = round_of(rect->left < rect->right ? rect->left : rect->right, rect->top < rect->bottom ? rect->top : rect->bottom, width, height,
                         corner ? abs(corner->cx) : width, corner ? abs(corner->cy) : height);
    for (int32_t row = 0; row < height; ++row) {
        int32_t in = inset(&box, row);
        if (width > 2 * in) keep_run(&runs, box.top + row, box.left + in, box.left + width - in);
    }
    return region_of(&runs);
}

RRGdiObject *rr_gdi_create_polygon_region(const RRGdiPoint *points, const int32_t *counts, int polygons, bool winding)
{
    Runs runs = {0};
    if (!points || !counts || polygons < 1) return NULL;
    for (int i = 0; i < polygons; ++i) if (counts[i] < 2 || counts[i] > 1 << 20) return NULL;
    if (!polygon_runs(points, counts, polygons, winding, (RRGdiRect){INT32_MIN, -32768, INT32_MAX, 32768}, keep_run, &runs)) runs.full = true;
    return region_of(&runs);
}
