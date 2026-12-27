/* Origins and extents of the page a DC draws on, beside the setters in shim_gdi.c. */
#include "kit.h"

#include "../compat/gdi_internal.h"

bool gdi_take_drawn(void *handle)
{
    if (rr_gdi_object_kind(handle) != RR_GDI_BITMAP) return false;
    GdiBitmap *bitmap = handle;
    bool drawn = bitmap->drawn;
    bitmap->drawn = false;
    return drawn;
}

static BOOL set_point(RRGdiPoint *point, int x, int y, LPPOINT previous)
{
    if (previous) *previous = (POINT){point->x, point->y};
    *point = (RRGdiPoint){x, y};
    return TRUE;
}

BOOL WINAPI SetViewportOrgEx(HDC handle, int x, int y, LPPOINT previous)
{
    GdiDC *dc = gdi_dc(handle);
    return dc && set_point(&dc->state.viewport_org, x, y, previous);
}

BOOL WINAPI SetWindowOrgEx(HDC handle, int x, int y, LPPOINT previous)
{
    GdiDC *dc = gdi_dc(handle);
    return dc && set_point(&dc->state.window_org, x, y, previous);
}

BOOL WINAPI GetViewportOrgEx(HDC handle, LPPOINT point)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || !point) return FALSE;
    *point = (POINT){dc->state.viewport_org.x, dc->state.viewport_org.y};
    return TRUE;
}

BOOL WINAPI GetWindowOrgEx(HDC handle, LPPOINT point)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || !point) return FALSE;
    *point = (POINT){dc->state.window_org.x, dc->state.window_org.y};
    return TRUE;
}

BOOL WINAPI GetViewportExtEx(HDC handle, LPSIZE size)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || !size) return FALSE;
    *size = (SIZE){dc->state.viewport_ext.x, dc->state.viewport_ext.y};
    return TRUE;
}

BOOL WINAPI GetWindowExtEx(HDC handle, LPSIZE size)
{
    const GdiDC *dc = gdi_dc(handle);
    if (!dc || !size) return FALSE;
    *size = (SIZE){dc->state.window_ext.x, dc->state.window_ext.y};
    return TRUE;
}
