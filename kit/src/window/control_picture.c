/* The picture of a static control or a button: a bitmap, an icon or a cursor in place of its text. */
#include "window.h"

#include <stdlib.h>

static SIZE size_of(HANDLE picture, bool icon)
{
    ICONINFO info;
    BITMAP bitmap = {0};
    if (!icon) return GetObjectA(picture, sizeof bitmap, &bitmap) ? (SIZE){bitmap.bmWidth, labs(bitmap.bmHeight)} : (SIZE){0, 0};
    if (!picture || !GetIconInfo(picture, &info)) return (SIZE){0, 0};
    GetObjectA(info.hbmMask, sizeof bitmap, &bitmap);
    SIZE size = {bitmap.bmWidth, info.hbmColor ? bitmap.bmHeight : bitmap.bmHeight / 2}; /* one of two colours has both parts in one */
    DeleteObject(info.hbmMask);
    if (info.hbmColor) DeleteObject(info.hbmColor);
    return size;
}

static void draw(HDC dc, RECT to, HANDLE picture, bool icon)
{
    SIZE size = size_of(picture, icon);
    int width = to.right - to.left, height = to.bottom - to.top;
    if (!size.cx || !size.cy || width <= 0 || height <= 0) return;
    if (icon) {
        DrawIconEx(dc, to.left, to.top, picture, width, height, 0, NULL, DI_NORMAL);
        return;
    }
    HDC from = CreateCompatibleDC(dc);
    HGDIOBJ before = SelectObject(from, picture);
    if (width == size.cx && height == size.cy) BitBlt(dc, to.left, to.top, width, height, from, 0, 0, SRCCOPY);
    else {
        int mode = SetStretchBltMode(dc, COLORONCOLOR);
        StretchBlt(dc, to.left, to.top, width, height, from, 0, 0, size.cx, size.cy, SRCCOPY);
        SetStretchBltMode(dc, mode);
    }
    SelectObject(from, before);
    DeleteDC(from);
}

void kit_draw_centered(HDC dc, RECT all, HANDLE picture, bool icon)
{
    SIZE size = size_of(picture, icon);
    int x = all.left + (all.right - all.left - size.cx) / 2, y = all.top + (all.bottom - all.top - size.cy) / 2;
    draw(dc, (RECT){x, y, x + size.cx, y + size.cy}, picture, icon);
}

/* Static controls. The one named in a dialog is loaded by the control, which frees it again; any other belongs to the program. */

typedef struct Shown { HANDLE picture; bool own; } Shown;

static UINT type_of(const Window *window) { return window->style & SS_TYPEMASK; }
static bool takes(const Window *window) { return type_of(window) == SS_BITMAP || type_of(window) == SS_ICON; }

/* One for a picture that has none paints nothing: what the program drew on the window behind it shows. */
bool kit_static_is_empty(const Window *window)
{
    const Shown *shown = window->data;
    return takes(window) && (!shown || !shown->picture);
}

static HANDLE put(Window *window, HANDLE picture, bool own)
{
    Shown *shown = window->data;
    if (!shown && !(shown = window->data = calloc(1, sizeof *shown))) return NULL;
    HANDLE before = shown->picture;
    *shown = (Shown){picture, own};
    SIZE size = size_of(picture, type_of(window) == SS_ICON);
    if (size.cx && size.cy && !(window->style & (SS_CENTERIMAGE | SS_REALSIZECONTROL))) {
        int right = window->style & SS_RIGHTJUST ? width_of(window) - size.cx : 0, below = window->style & SS_RIGHTJUST ? height_of(window) - size.cy : 0;
        SetWindowPos(handle_of(window), NULL, window->place.left + right, window->place.top + below, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    InvalidateRect(handle_of(window), NULL, TRUE);
    return before;
}

bool kit_static_picture(Window *window, UINT message, WPARAM wparam, LPARAM lparam, LRESULT *result)
{
    Shown *shown = window->data;
    bool icon = type_of(window) == SS_ICON;
    switch (message) {
    case WM_CREATE: {
        const CREATESTRUCTA *create = (const CREATESTRUCTA *)lparam;
        if (!takes(window) || !create->lpszName || (!IS_INTRESOURCE(create->lpszName) && !*create->lpszName)) return false;
        HANDLE picture = LoadImageA(create->hInstance, create->lpszName, icon ? IMAGE_ICON : IMAGE_BITMAP, 0, 0, icon && !(window->style & SS_REALSIZEIMAGE) ? LR_DEFAULTSIZE : 0);
        if (picture) put(window, picture, true);
        return false;
    }
    case WM_NCDESTROY:
        if (shown && shown->own && shown->picture) icon ? (void)DestroyIcon(shown->picture) : (void)DeleteObject(shown->picture);
        free(shown);
        window->data = NULL;
        return false;
    case STM_SETIMAGE:
    case STM_SETICON: {
        bool as_icon = message == STM_SETICON || wparam == IMAGE_ICON || wparam == IMAGE_CURSOR;
        bool fits = takes(window) && icon == as_icon && (as_icon || wparam == IMAGE_BITMAP);
        *result = fits ? (LRESULT)put(window, message == STM_SETICON ? (HANDLE)wparam : (HANDLE)lparam, false) : 0;
        return true;
    }
    case STM_GETIMAGE:
    case STM_GETICON: {
        bool as_icon = message == STM_GETICON || wparam == IMAGE_ICON || wparam == IMAGE_CURSOR;
        *result = shown && takes(window) && icon == as_icon ? (LRESULT)shown->picture : 0;
        return true;
    }
    default: return false;
    }
}

void kit_draw_static_picture(const Window *window, HDC dc)
{
    const Shown *shown = window->data;
    HWND hwnd = handle_of(window);
    RECT all = {0, 0, width_of(window), height_of(window)};
    bool icon = type_of(window) == SS_ICON;
    if (type_of(window) == SS_OWNERDRAW) {
        DRAWITEMSTRUCT item = {ODT_STATIC, (UINT)window->id, 0, ODA_DRAWENTIRE, window->style & WS_DISABLED ? ODS_DISABLED : 0, hwnd, dc, all, 0};
        if (window->font) SelectObject(dc, window->font);
        SendMessageA(window->parent, WM_DRAWITEM, item.CtlID, (LPARAM)&item);
        return;
    }
    if (!takes(window) || !shown || !shown->picture) return;
    if (window->style & SS_CENTERIMAGE) {
        if (!icon) { /* round a smaller bitmap comes the colour of its first corner */
            HDC from = CreateCompatibleDC(dc);
            HGDIOBJ before = SelectObject(from, shown->picture);
            COLORREF corner = GetPixel(from, 0, 0);
            SelectObject(from, before);
            DeleteDC(from);
            if (corner != CLR_INVALID) kit_fill(dc, 0, 0, all.right, all.bottom, corner);
        }
        kit_draw_centered(dc, all, shown->picture, icon);
        return;
    }
    SIZE size = size_of(shown->picture, icon);
    draw(dc, window->style & SS_REALSIZECONTROL ? all : (RECT){0, 0, size.cx, size.cy}, shown->picture, icon);
}

/* A child window whose class has no background: what lies below it shows on Windows until the program draws there. No drawing writes this. */
enum { UNDRAWN = 0x01000000 };
bool kit_may_be_clear(const Window *window) { return is_child(window) && !window->class->hbrBackground; }
void kit_make_clear(HBITMAP bitmap)
{
    uint32_t *pixels;
    int width, height, stride;
    if (kit_bitmap_pixels(bitmap, &pixels, &width, &height, &stride)) for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) pixels[y * stride + x] = UNDRAWN;
}
bool kit_is_clear(uint32_t pixel) { return pixel == UNDRAWN; }
bool kit_is_clear_at(const Window *window, int x, int y)
{
    uint32_t *pixels;
    int width, height, stride;
    return kit_may_be_clear(window) && kit_bitmap_pixels(window->bitmap, &pixels, &width, &height, &stride) && x >= 0 && y >= 0 && x < width && y < height && kit_is_clear(pixels[y * stride + x]);
}
