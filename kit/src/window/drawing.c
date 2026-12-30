/* Lines, curves and shapes as programs ask for them, and the settings of a DC that they follow. The drawing layer does the work. */
#include "kit.h"

#include "../compat/gdi_internal.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define OBJ(handle) ((RRGdiObject *)(void *)(handle))
#define POINTS(points) ((const RRGdiPoint *)(const void *)(points))

static BOOL drawn(HDC dc, bool done)
{
    if (done) kit_dc_changed(dc);
    else SetLastError(ERROR_INVALID_PARAMETER);
    return done;
}

BOOL WINAPI Polyline(HDC dc, const POINT *points, int count) { return drawn(dc, rr_gdi_polyline(OBJ(dc), POINTS(points), count)); }
BOOL WINAPI Polygon(HDC dc, const POINT *points, int count) { return drawn(dc, rr_gdi_poly_polygon(OBJ(dc), POINTS(points), &count, 1)); }
BOOL WINAPI PolyPolygon(HDC dc, const POINT *points, const INT *counts, int polygons)
{
    return drawn(dc, rr_gdi_poly_polygon(OBJ(dc), POINTS(points), counts, polygons));
}
BOOL WINAPI PolyBezier(HDC dc, const POINT *points, DWORD count) { return drawn(dc, rr_gdi_poly_bezier(OBJ(dc), POINTS(points), (int)count)); }

BOOL WINAPI PolyPolyline(HDC dc, const POINT *points, const DWORD *counts, DWORD lines)
{
    if (!points || !counts) return FALSE;
    for (DWORD i = 0; i < lines; points += counts[i++]) if (!Polyline(dc, points, (int)counts[i])) return FALSE;
    return TRUE;
}

/* From the current position on, which moves to the last point. */
static BOOL onward(HDC handle, const POINT *points, DWORD count, bool curve)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || !points || !count || count > 1 << 24) return FALSE;
    RRGdiPoint *all = malloc(((size_t)count + 1) * sizeof *all);
    if (!all) return FALSE;
    all[0] = dc->state.position;
    for (DWORD i = 0; i < count; ++i) all[i + 1] = (RRGdiPoint){points[i].x, points[i].y};
    bool done = curve ? rr_gdi_poly_bezier(OBJ(handle), all, (int)count + 1) : rr_gdi_polyline(OBJ(handle), all, (int)count + 1);
    if (done) dc->state.position = all[count];
    free(all);
    return drawn(handle, done);
}
BOOL WINAPI PolylineTo(HDC dc, const POINT *points, DWORD count) { return onward(dc, points, count, false); }
BOOL WINAPI PolyBezierTo(HDC dc, const POINT *points, DWORD count) { return onward(dc, points, count, true); }

static BOOL rounded(HDC dc, int left, int top, int right, int bottom, const RRGdiSize *corner, RRGdiSweep sweep, RRGdiPoint start, RRGdiPoint end)
{
    return drawn(dc, rr_gdi_rounded(OBJ(dc), &(RRGdiRect){left, top, right, bottom}, corner, sweep, start, end));
}

BOOL WINAPI Ellipse(HDC dc, int left, int top, int right, int bottom)
{
    return rounded(dc, left, top, right, bottom, NULL, RR_GDI_WHOLE, (RRGdiPoint){0}, (RRGdiPoint){0});
}
BOOL WINAPI RoundRect(HDC dc, int left, int top, int right, int bottom, int width, int height)
{
    return rounded(dc, left, top, right, bottom, &(RRGdiSize){width, height}, RR_GDI_WHOLE, (RRGdiPoint){0}, (RRGdiPoint){0});
}
BOOL WINAPI Arc(HDC dc, int left, int top, int right, int bottom, int x1, int y1, int x2, int y2)
{
    return rounded(dc, left, top, right, bottom, NULL, RR_GDI_ARC, (RRGdiPoint){x1, y1}, (RRGdiPoint){x2, y2});
}
BOOL WINAPI Chord(HDC dc, int left, int top, int right, int bottom, int x1, int y1, int x2, int y2)
{
    return rounded(dc, left, top, right, bottom, NULL, RR_GDI_CHORD, (RRGdiPoint){x1, y1}, (RRGdiPoint){x2, y2});
}
BOOL WINAPI Pie(HDC dc, int left, int top, int right, int bottom, int x1, int y1, int x2, int y2)
{
    return rounded(dc, left, top, right, bottom, NULL, RR_GDI_PIE, (RRGdiPoint){x1, y1}, (RRGdiPoint){x2, y2});
}

/* Settings: each gives the last value back, and 0 for one that Windows does not have. */

static int change(HDC handle, size_t field, int value, int most)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || value < 1 || value > most) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    int *setting = (int *)(void *)((char *)&dc->state + field), before = *setting;
    *setting = value;
    return before;
}
static int setting(HDC handle, size_t field)
{
    const GdiDC *dc = gdi_dc(handle);
    return dc ? *(const int *)(const void *)((const char *)&dc->state + field) : 0;
}
int WINAPI SetROP2(HDC dc, int mode) { return change(dc, offsetof(GdiState, rop2), mode, 16); }
int WINAPI GetROP2(HDC dc) { return setting(dc, offsetof(GdiState, rop2)); }
int WINAPI SetPolyFillMode(HDC dc, int mode) { return change(dc, offsetof(GdiState, poly_mode), mode, 2); }
int WINAPI GetPolyFillMode(HDC dc) { return setting(dc, offsetof(GdiState, poly_mode)); }
int WINAPI SetArcDirection(HDC dc, int direction) { return change(dc, offsetof(GdiState, arc_direction), direction, 2); }
int WINAPI GetArcDirection(HDC dc) { return setting(dc, offsetof(GdiState, arc_direction)); }
int WINAPI SetStretchBltMode(HDC dc, int mode) { return change(dc, offsetof(GdiState, stretch_mode), mode, 4); }
int WINAPI GetStretchBltMode(HDC dc) { return setting(dc, offsetof(GdiState, stretch_mode)); }

BOOL WINAPI SetBrushOrgEx(HDC handle, int x, int y, LPPOINT before)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return FALSE;
    if (before) *before = (POINT){dc->state.brush_org.x, dc->state.brush_org.y};
    dc->state.brush_org = (RRGdiPoint){x, y};
    return TRUE;
}
BOOL WINAPI GetBrushOrgEx(HDC handle, LPPOINT point)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || !point) return FALSE;
    *point = (POINT){dc->state.brush_org.x, dc->state.brush_org.y};
    return TRUE;
}
BOOL WINAPI GetCurrentPositionEx(HDC handle, LPPOINT point)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || !point) return FALSE;
    *point = (POINT){dc->state.position.x, dc->state.position.y};
    return TRUE;
}

BOOL WINAPI OffsetViewportOrgEx(HDC handle, int dx, int dy, LPPOINT before)
{
    const GdiDC *dc = gdi_dc(handle);
    return dc && SetViewportOrgEx(handle, dc->state.viewport_org.x + dx, dc->state.viewport_org.y + dy, before);
}
BOOL WINAPI OffsetWindowOrgEx(HDC handle, int dx, int dy, LPPOINT before)
{
    const GdiDC *dc = gdi_dc(handle);
    return dc && SetWindowOrgEx(handle, dc->state.window_org.x + dx, dc->state.window_org.y + dy, before);
}

BOOL WINAPI DPtoLP(HDC handle, LPPOINT points, int count)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || (!points && count)) return FALSE;
    const GdiState *s = &dc->state;
    bool scaled = s->map_mode != MM_TEXT;
    for (int i = 0; i < count; ++i) {
        int x = points[i].x - s->viewport_org.x, y = points[i].y - s->viewport_org.y;
        if (scaled) x = MulDiv(x, s->window_ext.x, s->viewport_ext.x), y = MulDiv(y, s->window_ext.y, s->viewport_ext.y);
        points[i] = (POINT){x + s->window_org.x, y + s->window_org.y};
    }
    return TRUE;
}

/* Since Windows 2000 a brush needs no preparing for a new origin. */
BOOL WINAPI UnrealizeObject(HGDIOBJ object) { return rr_gdi_object_kind(object) != 0; }

/* Pens and brushes */

HPEN WINAPI CreatePenIndirect(const LOGPEN *pen) { return pen ? CreatePen((int)pen->lopnStyle, pen->lopnWidth.x, pen->lopnColor) : NULL; }

/* Ends, joins and dashes of the program's own are drawn as those of an ordinary pen. */
HPEN WINAPI ExtCreatePen(DWORD style, DWORD width, const LOGBRUSH *brush, DWORD dashes, const DWORD *lengths)
{
    (void)lengths;
    if (!brush || (dashes && (style & 15) != 7) || (!(style & PS_GEOMETRIC) && width != 1)) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    bool none = brush->lbStyle == BS_NULL || (style & 15) == PS_NULL;
    return (HPEN)rr_gdi_create_pen((int)(none ? (style & ~15u) | PS_NULL : style), (int)width, brush->lbColor);
}

HBRUSH WINAPI CreateHatchBrush(int hatch, COLORREF color)
{
    if (hatch < 0 || hatch > 5) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    return (HBRUSH)rr_gdi_create_hatch_brush(hatch, color);
}

HBRUSH WINAPI CreatePatternBrush(HBITMAP bitmap)
{
    RRGdiBitmapInfo info;
    if (!rr_gdi_bitmap_info(OBJ(bitmap), &info)) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    uint32_t *pixels = malloc((size_t)info.width * (size_t)info.height * sizeof *pixels);
    bool mono = rr_gdi_two_colors(OBJ(bitmap));
    HBRUSH brush = NULL;
    for (int y = 0; pixels && y < info.height; ++y) rr_gdi_read_rgb(OBJ(bitmap), 0, y, info.width, pixels + (size_t)y * (size_t)info.width);
    if (pixels) brush = (HBRUSH)rr_gdi_create_pattern_brush(pixels, info.width, info.height, mono);
    free(pixels);
    return brush;
}

HBRUSH WINAPI CreateDIBPatternBrushPt(const void *packed, UINT usage)
{
    const BITMAPINFO *info = packed;
    if (!info || usage != DIB_RGB_COLORS || info->bmiHeader.biSize < sizeof info->bmiHeader) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    const BITMAPINFOHEADER *header = &info->bmiHeader;
    size_t colors = header->biBitCount > 8 ? (header->biCompression == BI_BITFIELDS ? 3 : 0) : header->biClrUsed ? header->biClrUsed : (size_t)1 << header->biBitCount;
    HBITMAP bitmap = kit_create_bitmap32(header->biWidth, abs(header->biHeight));
    HDC dc = bitmap ? CreateCompatibleDC(NULL) : NULL;
    HBRUSH brush = NULL;
    if (dc) {
        HGDIOBJ before = SelectObject(dc, bitmap);
        UINT rows = (UINT)abs(header->biHeight);
        if (SetDIBitsToDevice(dc, 0, 0, (DWORD)header->biWidth, rows, 0, 0, 0, rows, (const BYTE *)packed + header->biSize + colors * 4, info, usage))
            brush = CreatePatternBrush(bitmap);
        SelectObject(dc, before);
        DeleteDC(dc);
    }
    if (bitmap) DeleteObject(bitmap);
    return brush;
}

HBRUSH WINAPI CreateBrushIndirect(const LOGBRUSH *brush)
{
    if (!brush) return NULL;
    switch (brush->lbStyle) {
    case BS_SOLID: return CreateSolidBrush(brush->lbColor);
    case BS_NULL: return GetStockObject(NULL_BRUSH);
    case BS_HATCHED: return CreateHatchBrush((int)brush->lbHatch, brush->lbColor);
    case BS_PATTERN: return CreatePatternBrush((HBITMAP)brush->lbHatch);
    case BS_DIBPATTERNPT: return CreateDIBPatternBrushPt((const void *)brush->lbHatch, LOWORD(brush->lbColor));
    default: return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    }
}

BOOL WINAPI InvertRect(HDC dc, const RECT *rect)
{
    return rect && PatBlt(dc, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top, DSTINVERT);
}

/* Colors */

UINT WINAPI GetDIBColorTable(HDC handle, UINT first, UINT count, RGBQUAD *colors)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || !colors || dc->state.bitmap->bpp > 8 || first >= dc->state.bitmap->color_count) return 0;
    count = min(count, dc->state.bitmap->color_count - first);
    memcpy(colors, dc->state.bitmap->colors[first], (size_t)count * sizeof *colors);
    return count;
}

COLORREF WINAPI GetNearestColor(HDC dc, COLORREF color) { return gdi_dc(dc) ? color & 0xffffff : CLR_INVALID; }

BOOL WINAPI SetPixelV(HDC dc, int x, int y, COLORREF color) { return SetPixel(dc, x, y, color) != CLR_INVALID; }

/* Filling out from a point: as far as another color (FLOODFILLBORDER), or as the point's own color goes (FLOODFILLSURFACE). */
BOOL WINAPI ExtFloodFill(HDC handle, int x, int y, COLORREF color, UINT kind)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc || kind > FLOODFILLSURFACE) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    const GdiBitmap *bitmap = dc->state.bitmap;
    RRGdiPoint at = gdi_to_device(&dc->state, x, y);
    RRGdiRect box;
    int width = bitmap->width, height = bitmap->height;
    uint32_t edge = gdi_device_color(bitmap, color), all = gdi_all_bits(bitmap);
    const bool holes = rr_gdi_clip_box(OBJ(handle), &box) == COMPLEXREGION; /* a clip area that is no rectangle: its edge stops the filling too */
#define INSIDE(px, py) (!holes || gdi_rects_touch(&dc->state.clip, &(RRGdiRect){px, py, (px) + 1, (py) + 1}))
    if (at.x < box.left || at.y < box.top || at.x >= box.right || at.y >= box.bottom || !INSIDE(at.x, at.y)) return FALSE;
    if (((gdi_get_pixel(bitmap, at.x, at.y) & all) == edge) != (kind == FLOODFILLSURFACE)) return FALSE;
    uint8_t *seen = calloc((size_t)width, (size_t)height);
    int32_t *next = malloc((size_t)width * (size_t)height * sizeof *next);
    if (!seen || !next) return free(seen), free(next), FALSE;
    size_t count = 0;
    next[count++] = at.y * width + at.x, seen[at.y * width + at.x] = 1;
    while (count) {
        static const int8_t around[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        int32_t place = next[--count], px = place % width, py = place / width;
        for (int i = 0; i < 4; ++i) {
            int32_t nx = px + around[i][0], ny = py + around[i][1], to = ny * width + nx;
            if (nx < box.left || ny < box.top || nx >= box.right || ny >= box.bottom || seen[to]) continue;
            if (((gdi_get_pixel(bitmap, nx, ny) & all) == edge) != (kind == FLOODFILLSURFACE) || !INSIDE(nx, ny)) continue;
            seen[to] = 1, next[count++] = to;
        }
    }
    for (int row = box.top; row < box.bottom; ++row) {
        for (int from = box.left, to; from < box.right; from = to + 1) {
            for (to = from; to < box.right && seen[row * width + to]; ++to) {}
            if (to > from) gdi_paint_brush(dc, (RRGdiRect){from, row, to, row + 1}, dc->state.brush, 0xc);
        }
    }
    free(seen), free(next);
    return drawn(handle, true);
#undef INSIDE
}
BOOL WINAPI FloodFill(HDC dc, int x, int y, COLORREF color) { return ExtFloodFill(dc, x, y, color, FLOODFILLBORDER); }
