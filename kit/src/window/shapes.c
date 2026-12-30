/* Outlined shapes, beside the fills and lines of the drawing layer. */
#include "window.h"

#include "../compat/gdi_internal.h"

DWORD WINAPI GetObjectType(HGDIOBJ object) { return (DWORD)rr_gdi_object_kind(object); }

/* The window layer's own objects, outside the program's share. */
HDC kit_own_dc(void)
{
    gdi_for_system = true;
    HDC dc = CreateCompatibleDC(NULL);
    gdi_for_system = false;
    return dc;
}

HBITMAP kit_own_bitmap(int width, int height)
{
    gdi_for_system = true;
    HBITMAP bitmap = kit_create_bitmap32(width, height);
    gdi_for_system = false;
    return bitmap;
}

HFONT kit_own_font(const LOGFONTA *log)
{
    gdi_for_system = true;
    HFONT font = CreateFontIndirectA(log);
    gdi_for_system = false;
    return font;
}

/* Needs no brush, so a program that has used up its share of them still gets menus and dialogs. */
void kit_fill(HDC handle, int left, int top, int right, int bottom, COLORREF color)
{
    GdiDC *dc = gdi_dc(handle);
    if (dc) gdi_fill_device(dc, (RRGdiRect){left, top, right, bottom}, gdi_device_color(dc->state.bitmap, color), NULL);
}

/* Kept for the whole run, and the program must not delete it. */
HBRUSH WINAPI GetSysColorBrush(int index)
{
    static HBRUSH brushes[COLOR_MENUBAR + 1];
    if (index < 0 || index > COLOR_MENUBAR) return NULL;
    if (!brushes[index]) {
        gdi_for_system = true;
        brushes[index] = CreateSolidBrush(GetSysColor(index));
        gdi_for_system = false;
    }
    return brushes[index];
}

/* Every other point of the outline turned over, so drawing it again takes it away. */
BOOL WINAPI DrawFocusRect(HDC dc, const RECT *rect)
{
    if (!rect || !gdi_dc(dc)) return FALSE;
    for (int y = rect->top; y < rect->bottom; ++y) {
        bool edge = y == rect->top || y == rect->bottom - 1;
        for (int x = rect->left; x < rect->right; x += edge || x == rect->right - 1 ? 1 : max(rect->right - 1 - rect->left, 1)) {
            if ((x + y) % 2 == 0) SetPixel(dc, x, y, GetPixel(dc, x, y) ^ RGB(255, 255, 255));
        }
    }
    return TRUE;
}

static void fill_logical(HDC handle, int left, int top, int right, int bottom, COLORREF color)
{
    RRGdiRect area = gdi_rect_to_device(&gdi_dc(handle)->state, &(RRGdiRect){left, top, right, bottom});
    kit_fill(handle, area.left, area.top, area.right, area.bottom, color);
}

static void edge_ring(HDC dc, RECT *rect, int above, int below, UINT flags)
{
    RECT r = *rect;
    if (flags & BF_LEFT) fill_logical(dc, r.left, r.top, r.left + 1, r.bottom, GetSysColor(above)), ++rect->left;
    if (flags & BF_TOP) fill_logical(dc, r.left, r.top, r.right, r.top + 1, GetSysColor(above)), ++rect->top;
    if (flags & BF_RIGHT) fill_logical(dc, r.right - 1, r.top, r.right, r.bottom, GetSysColor(below)), --rect->right;
    if (flags & BF_BOTTOM) fill_logical(dc, r.left, r.bottom - 1, r.right, r.bottom, GetSysColor(below)), --rect->bottom;
}

BOOL WINAPI DrawEdge(HDC dc, LPRECT rect, UINT edge, UINT flags)
{
    if (!rect || !gdi_dc(dc)) return FALSE;
    RECT inside = *rect;
    bool soft = (flags & BF_SOFT) != 0;
    if (edge & BDR_RAISEDOUTER) edge_ring(dc, &inside, soft ? COLOR_BTNHIGHLIGHT : COLOR_3DLIGHT, COLOR_3DDKSHADOW, flags);
    else if (edge & BDR_SUNKENOUTER) edge_ring(dc, &inside, soft ? COLOR_3DDKSHADOW : COLOR_BTNSHADOW, COLOR_BTNHIGHLIGHT, flags);
    if (edge & BDR_RAISEDINNER) edge_ring(dc, &inside, soft ? COLOR_3DLIGHT : COLOR_BTNHIGHLIGHT, COLOR_BTNSHADOW, flags);
    else if (edge & BDR_SUNKENINNER) edge_ring(dc, &inside, soft ? COLOR_BTNSHADOW : COLOR_3DDKSHADOW, COLOR_3DLIGHT, flags);
    if (flags & BF_MIDDLE) fill_logical(dc, inside.left, inside.top, inside.right, inside.bottom, GetSysColor(COLOR_BTNFACE));
    if (flags & BF_ADJUST) *rect = inside;
    return TRUE;
}

/* Filled with the brush and outlined with the pen; the right and bottom edges are left out. */
BOOL WINAPI Rectangle(HDC handle, int left, int top, int right, int bottom)
{
    GdiDC *dc = gdi_dc(handle);
    if (!dc) return FALSE;
    RRGdiPoint a = gdi_to_device(&dc->state, left, top), b = gdi_to_device(&dc->state, right, bottom);
    RECT area = {min(a.x, b.x), min(a.y, b.y), max(a.x, b.x), max(a.y, b.y)};
    bool outlined = (dc->state.pen->style & 15) != RR_GDI_PS_NULL;
    /* Without a pen, Windows leaves out one more row and column. */
    if (!outlined) --area.right, --area.bottom;
    if (area.left >= area.right || area.top >= area.bottom) return TRUE;
    RRGdiPoint position = dc->state.position;
    if (!SaveDC(handle)) return FALSE;
    int width = gdi_scale_x(&dc->state, dc->state.pen->width);
    SetMapMode(handle, MM_TEXT);
    SetWindowOrgEx(handle, 0, 0, NULL);
    SetViewportOrgEx(handle, 0, 0, NULL);
    /* A brush deleted while it is selected still draws. */
    gdi_paint_brush(dc, (RRGdiRect){area.left, area.top, area.right, area.bottom}, dc->state.brush, (unsigned)dc->state.rop2 - 1);
    HPEN pen = outlined ? CreatePen(dc->state.pen->style, abs(width), dc->state.pen->color) : NULL;
    if (pen) {
        SelectObject(handle, pen);
        MoveToEx(handle, area.left, area.top, NULL);
        LineTo(handle, area.right - 1, area.top);
        LineTo(handle, area.right - 1, area.bottom - 1);
        LineTo(handle, area.left, area.bottom - 1);
        LineTo(handle, area.left, area.top);
    }
    RestoreDC(handle, -1);
    if (pen) DeleteObject(pen);
    dc->state.position = position;
    return TRUE;
}
