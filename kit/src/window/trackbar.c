/* The slider of the common controls. Its marks and selected part are not drawn. */
#include "window.h"

#include <commctrl.h>
#include <stdlib.h>

enum { THUMB = 11, TALL = 21, EDGE = 8 };

typedef struct Slider { int low, high, at, line, page; bool dragging; int grip; } Slider;

static bool vertical(const Window *window) { return window->style & TBS_VERT; }
static int along(const Window *window, POINT point) { return vertical(window) ? point.y : point.x; }

/* Where the middle of the thumb goes, and which value a place stands for. */
static int track(const Window *window) { return max((vertical(window) ? height_of(window) : width_of(window)) - 2 * EDGE, 1); }
static int place_of(const Window *window, const Slider *slider)
{
    return EDGE + (slider->high > slider->low ? MulDiv(slider->at - slider->low, track(window), slider->high - slider->low) : 0);
}
static int value_at(const Window *window, const Slider *slider, int place)
{
    int value = slider->low + MulDiv(max(0, min(place - EDGE, track(window))), slider->high - slider->low, track(window));
    return max(slider->low, min(value, slider->high));
}

static void move_to(const Window *window, Slider *slider, int value)
{
    slider->at = max(slider->low, min(value, max(slider->low, slider->high)));
    InvalidateRect(handle_of(window), NULL, TRUE);
}

/* The program hears of what the player does, and not of its own changes. */
static void tell(const Window *window, const Slider *slider, int what)
{
    int value = what == TB_THUMBTRACK || what == TB_THUMBPOSITION ? slider->at : 0;
    SendMessageA(window->parent, vertical(window) ? WM_VSCROLL : WM_HSCROLL, MAKEWPARAM(what, value), (LPARAM)handle_of(window));
}

static void step(const Window *window, Slider *slider, int what, int value)
{
    move_to(window, slider, value);
    tell(window, slider, what);
}

static void raised(HDC dc, RECT r)
{
    kit_fill(dc, r.left, r.top, r.right, r.bottom, 0);
    kit_fill(dc, r.left, r.top, r.right - 1, r.bottom - 1, RGB(255, 255, 255));
    kit_fill(dc, r.left + 1, r.top + 1, r.right - 1, r.bottom - 1, RGB(128, 128, 128));
    kit_fill(dc, r.left + 1, r.top + 1, r.right - 2, r.bottom - 2, GetSysColor(COLOR_3DFACE));
}

static void paint(const Window *window, const Slider *slider)
{
    PAINTSTRUCT area;
    HDC dc = BeginPaint(handle_of(window), &area);
    int width = width_of(window), height = height_of(window), middle = (vertical(window) ? width : height) / 2, at = place_of(window, slider);
    RECT all = {0, 0, width, height}, groove = {EDGE - 4, middle - 2, width - EDGE + 4, middle + 2}, thumb = {at - THUMB / 2, middle - TALL / 2, at + THUMB / 2 + 1, middle + TALL / 2 + 1};
    if (vertical(window)) {
        groove = (RECT){middle - 2, EDGE - 4, middle + 2, height - EDGE + 4};
        thumb = (RECT){middle - TALL / 2, at - THUMB / 2, middle + TALL / 2 + 1, at + THUMB / 2 + 1};
    }
    thumb.top = max(thumb.top, 0), thumb.bottom = min(thumb.bottom, height);
    FillRect(dc, &all, kit_control_colors(window, dc, WM_CTLCOLORSTATIC));
    kit_sunken(dc, groove);
    raised(dc, thumb);
    if (GetFocus() == handle_of(window)) DrawFocusRect(dc, &all);
    EndPaint(handle_of(window), &area);
}

static void key(const Window *window, Slider *slider, WPARAM code)
{
    switch (code) {
    case VK_LEFT: case VK_UP: step(window, slider, TB_LINEUP, slider->at - slider->line); break;
    case VK_RIGHT: case VK_DOWN: step(window, slider, TB_LINEDOWN, slider->at + slider->line); break;
    case VK_PRIOR: step(window, slider, TB_PAGEUP, slider->at - slider->page); break;
    case VK_NEXT: step(window, slider, TB_PAGEDOWN, slider->at + slider->page); break;
    case VK_HOME: step(window, slider, TB_TOP, slider->low); break;
    case VK_END: step(window, slider, TB_BOTTOM, slider->high); break;
    default: return;
    }
}

static void press(const Window *window, Slider *slider, int place)
{
    int at = place_of(window, slider);
    SetFocus(handle_of(window));
    if (abs(place - at) <= THUMB / 2) {
        slider->dragging = true, slider->grip = place - at;
        SetCapture(handle_of(window));
    } else if (place < at) step(window, slider, TB_PAGEUP, slider->at - slider->page);
    else step(window, slider, TB_PAGEDOWN, slider->at + slider->page);
}

static void set_range(const Window *window, Slider *slider, int low, int high)
{
    slider->low = low, slider->high = high;
    slider->page = max((high - low) / 5, 1);
    move_to(window, slider, slider->at);
}

LRESULT CALLBACK kit_trackbar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Slider *made = window->data = calloc(1, sizeof *made);
        if (made) made->high = 100, made->line = 1, made->page = 20;
        return made != NULL;
    }
    Slider *slider = window->data;
    int place = along(window, (POINT){(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)}), before;
    switch (message) {
    case WM_NCDESTROY: free(slider), window->data = NULL; return 0;
    case WM_PAINT: paint(window, slider); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_GETDLGCODE: return DLGC_WANTARROWS;
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(hwnd, NULL, TRUE); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: press(window, slider, place); return 0;
    case WM_MOUSEMOVE:
        before = slider->at;
        if (!slider->dragging) return 0;
        move_to(window, slider, value_at(window, slider, place - slider->grip));
        if (slider->at != before) tell(window, slider, TB_THUMBTRACK);
        return 0;
    case WM_LBUTTONUP:
        if (slider->dragging) slider->dragging = false, ReleaseCapture(), tell(window, slider, TB_THUMBPOSITION);
        tell(window, slider, TB_ENDTRACK);
        return 0;
    case WM_CAPTURECHANGED: slider->dragging = false; return 0;
    case WM_KEYDOWN: key(window, slider, wparam); return 0;
    case WM_KEYUP: tell(window, slider, TB_ENDTRACK); return 0;
    case TBM_GETPOS: return slider->at;
    case TBM_GETRANGEMIN: return slider->low;
    case TBM_GETRANGEMAX: return slider->high;
    case TBM_SETPOS: move_to(window, slider, (int)lparam); return 0;
    case TBM_SETRANGE: set_range(window, slider, (SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)); return 0;
    case TBM_SETRANGEMIN: set_range(window, slider, (int)lparam, slider->high); return 0;
    case TBM_SETRANGEMAX: set_range(window, slider, slider->low, (int)lparam); return 0;
    case TBM_SETPAGESIZE: before = slider->page, slider->page = (int)lparam; return before;
    case TBM_SETLINESIZE: before = slider->line, slider->line = (int)lparam; return before;
    case TBM_SETTIC: return TRUE;
    default: return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}
