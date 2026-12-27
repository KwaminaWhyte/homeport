/* The title bar and edges Windows draws around a window. The Mac draws its own, so only the sizes matter:
 * a program asks for the outer size and draws on what is left inside. */
#include "kit.h"

BOOL WINAPI AdjustWindowRectEx(LPRECT rect, DWORD style, BOOL menu, DWORD ex_style)
{
    if (!rect) return FALSE;
    int edge = style & WS_THICKFRAME ? GetSystemMetrics(SM_CXFRAME)
             : style & WS_DLGFRAME || ex_style & WS_EX_DLGMODALFRAME ? GetSystemMetrics(SM_CXDLGFRAME)
             : style & WS_BORDER ? GetSystemMetrics(SM_CXBORDER) : 0;
    InflateRect(rect, edge, edge);
    if ((style & WS_CAPTION) == WS_CAPTION) rect->top -= GetSystemMetrics(SM_CYCAPTION);
    if (menu) rect->top -= GetSystemMetrics(SM_CYMENU);
    return TRUE;
}

BOOL WINAPI AdjustWindowRect(LPRECT rect, DWORD style, BOOL menu) { return AdjustWindowRectEx(rect, style, menu, 0); }

ATOM WINAPI RegisterClassExA(const WNDCLASSEXA *class)
{
    if (!class || class->cbSize != sizeof *class) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    WNDCLASSA plain = {class->style, class->lpfnWndProc, class->cbClsExtra, class->cbWndExtra, class->hInstance, class->hIcon,
                       class->hCursor, class->hbrBackground, class->lpszMenuName, class->lpszClassName};
    return RegisterClassA(&plain);
}

/* Erases part of a window in pixels, whatever mapping mode the window's DC was left in. */
void kit_erase(HDC dc, const RECT *rect, HBRUSH brush)
{
    if (!brush || !SaveDC(dc)) return;
    SetMapMode(dc, MM_TEXT);
    SetWindowOrgEx(dc, 0, 0, NULL);
    SetViewportOrgEx(dc, 0, 0, NULL);
    FillRect(dc, rect, brush);
    RestoreDC(dc, -1);
}
