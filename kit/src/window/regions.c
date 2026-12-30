/* Regions of other shapes than rectangles, and what a DC may draw on. */
#include "kit.h"

#include "../compat/gdi_internal.h"

#include <stdlib.h>

#define OBJ(handle) ((RRGdiObject *)(void *)(handle))

HRGN WINAPI CreateRoundRectRgn(int left, int top, int right, int bottom, int width, int height)
{
    return (HRGN)rr_gdi_create_rounded_region(&(RRGdiRect){left, top, right, bottom}, &(RRGdiSize){width, height});
}
HRGN WINAPI CreateEllipticRgn(int left, int top, int right, int bottom)
{
    return (HRGN)rr_gdi_create_rounded_region(&(RRGdiRect){left, top, right, bottom}, NULL);
}
HRGN WINAPI CreateEllipticRgnIndirect(const RECT *rect) { return rect ? CreateEllipticRgn(rect->left, rect->top, rect->right, rect->bottom) : NULL; }

HRGN WINAPI CreatePolyPolygonRgn(const POINT *points, const INT *counts, int polygons, int mode)
{
    if (mode != ALTERNATE && mode != WINDING) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    return (HRGN)rr_gdi_create_polygon_region((const RRGdiPoint *)(const void *)points, counts, polygons, mode == WINDING);
}
HRGN WINAPI CreatePolygonRgn(const POINT *points, int count, int mode) { return CreatePolyPolygonRgn(points, &count, 1, mode); }

HRGN WINAPI ExtCreateRegion(const XFORM *form, DWORD size, const RGNDATA *data)
{
    const RECT *from = data ? (const RECT *)(const void *)data->Buffer : NULL;
    if (!data || size < sizeof data->rdh || data->rdh.nCount > (size - sizeof data->rdh) / sizeof(RECT)) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    int count = (int)data->rdh.nCount;
    RRGdiRect *rects = malloc(((size_t)count + 1) * sizeof *rects);
    if (!rects) return NULL;
    if (form && (form->eM12 != 0 || form->eM21 != 0)) return free(rects), SetLastError(ERROR_NOT_SUPPORTED), NULL; /* turned */
    for (int i = 0; i < count; ++i) {
        rects[i] = (RRGdiRect){from[i].left, from[i].top, from[i].right, from[i].bottom};
        if (!form) continue;
        rects[i] = (RRGdiRect){(int)((float)from[i].left * form->eM11 + form->eDx), (int)((float)from[i].top * form->eM22 + form->eDy),
                               (int)((float)from[i].right * form->eM11 + form->eDx), (int)((float)from[i].bottom * form->eM22 + form->eDy)};
    }
    HRGN region = (HRGN)rr_gdi_create_region(rects, count);
    free(rects);
    return region;
}

BOOL WINAPI EqualRgn(HRGN a, HRGN b)
{
    int same = rr_gdi_equal_regions(OBJ(a), OBJ(b));
    return same < 0 ? ERROR : same;
}
int WINAPI OffsetRgn(HRGN region, int x, int y) { return rr_gdi_offset_region(OBJ(region), x, y); }
BOOL WINAPI PtInRegion(HRGN region, int x, int y) { return rr_gdi_region_touches(OBJ(region), &(RRGdiRect){x, y, x + 1, y + 1}); }
BOOL WINAPI RectInRegion(HRGN region, const RECT *rect)
{
    return rect && rr_gdi_region_touches(OBJ(region), &(RRGdiRect){min(rect->left, rect->right), min(rect->top, rect->bottom), max(rect->left, rect->right), max(rect->top, rect->bottom)});
}

/* The clip area */

int WINAPI GetClipBox(HDC handle, LPRECT rect)
{
    RRGdiRect box;
    int kind = rr_gdi_clip_box(OBJ(handle), &box);
    if (!kind || !rect) return ERROR;
    POINT corners[2] = {{box.left, box.top}, {box.right, box.bottom}};
    if (kind == NULLREGION) return SetRectEmpty(rect), NULLREGION;
    DPtoLP(handle, corners, 2);
    *rect = (RECT){corners[0].x, corners[0].y, corners[1].x, corners[1].y};
    return kind;
}
int WINAPI ExcludeClipRect(HDC dc, int left, int top, int right, int bottom) { return rr_gdi_intersect_clip(OBJ(dc), left, top, right, bottom, true); }
int WINAPI ExtSelectClipRgn(HDC dc, HRGN region, int mode)
{
    if (!region && mode != RGN_COPY) return ERROR;
    return rr_gdi_clip_combine_region(OBJ(dc), OBJ(region), mode);
}
int WINAPI GetClipRgn(HDC dc, HRGN region) { return rr_gdi_copy_clip(OBJ(dc), OBJ(region)); }
int WINAPI OffsetClipRgn(HDC handle, int x, int y)
{
    const GdiDC *dc = gdi_dc(handle);
    return dc ? rr_gdi_offset_clip(OBJ(handle), gdi_scale_x(&dc->state, x), gdi_scale_y(&dc->state, y)) : ERROR;
}

static bool visible(HDC handle, RRGdiRect logical)
{
    const GdiDC *dc = gdi_dc(handle);
    RRGdiRect area, whole;
    if (!dc) return false;
    area = gdi_rect_to_device(&dc->state, &logical);
    area = (RRGdiRect){min(area.left, area.right), min(area.top, area.bottom), max(area.left, area.right), max(area.top, area.bottom)};
    whole = (RRGdiRect){0, 0, dc->state.bitmap->width, dc->state.bitmap->height};
    return rr_gdi_intersect_rect(&area, &area, &whole) && (!dc->state.clipped || gdi_rects_touch(&dc->state.clip, &area));
}
BOOL WINAPI RectVisible(HDC dc, const RECT *rect) { return rect && visible(dc, (RRGdiRect){rect->left, rect->top, rect->right, rect->bottom}); }
BOOL WINAPI PtVisible(HDC dc, int x, int y) { return visible(dc, (RRGdiRect){x, y, x + 1, y + 1}); }

/* Painting regions, whose coordinates are logical here */

static BOOL paint(HDC handle, HRGN region, const GdiBrush *brush, unsigned rop)
{
    GdiDC *dc = gdi_dc(handle);
    const GdiRegion *shape = gdi_typed(region, RR_GDI_REGION);
    if (!dc || !shape || !brush) return FALSE;
    for (int i = 0; i < shape->area.count; ++i) {
        RRGdiRect area = gdi_rect_to_device(&dc->state, &shape->area.rects[i]);
        area = (RRGdiRect){min(area.left, area.right), min(area.top, area.bottom), max(area.left, area.right), max(area.top, area.bottom)};
        gdi_paint_brush(dc, area, brush, rop);
    }
    kit_dc_changed(handle);
    return TRUE;
}
BOOL WINAPI FillRgn(HDC dc, HRGN region, HBRUSH brush) { return paint(dc, region, gdi_typed(brush, RR_GDI_BRUSH), 0xc); }
BOOL WINAPI PaintRgn(HDC dc, HRGN region) { return gdi_dc(dc) && paint(dc, region, gdi_dc(dc)->state.brush, (unsigned)gdi_dc(dc)->state.rop2 - 1); }
BOOL WINAPI InvertRgn(HDC dc, HRGN region) { return paint(dc, region, gdi_typed(GetStockObject(BLACK_BRUSH), RR_GDI_BRUSH), 5); }

/* What is inside the region and within the frame's width of its edge. */
BOOL WINAPI FrameRgn(HDC dc, HRGN region, HBRUSH brush, int width, int height)
{
    HRGN inner = CreateRectRgn(0, 0, 0, 0), frame = CreateRectRgn(0, 0, 0, 0);
    BOOL done = inner && frame && width > 0 && height > 0 && CombineRgn(inner, region, NULL, RGN_COPY);
    const int moves[4][2] = {{width, 0}, {-width, 0}, {0, height}, {0, -height}};
    for (int i = 0; done && i < 4; ++i) {
        CombineRgn(frame, region, NULL, RGN_COPY);
        OffsetRgn(frame, moves[i][0], moves[i][1]);
        CombineRgn(inner, inner, frame, RGN_AND);
    }
    done = done && CombineRgn(frame, region, inner, RGN_DIFF) && FillRgn(dc, frame, brush);
    if (inner) DeleteObject(inner);
    if (frame) DeleteObject(frame);
    return done;
}
