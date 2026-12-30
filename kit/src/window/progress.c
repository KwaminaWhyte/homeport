/* msctls_progress32: how far something has come. */
#include "window.h"

#include <commctrl.h>
#include <stdlib.h>

typedef struct Progress { int least, most, position, step; COLORREF bar, back; bool colored, grounded; } Progress;

static void paint(Window *window, const Progress *progress)
{
    PAINTSTRUCT paint;
    HWND hwnd = handle_of(window);
    HDC dc = BeginPaint(hwnd, &paint);
    int width = width_of(window), height = height_of(window);
    bool upright = (window->style & PBS_VERTICAL) != 0, smooth = (window->style & PBS_SMOOTH) != 0;
    int room = max((upright ? height : width) - 2, 0), across = max((upright ? width : height) - 2, 0);
    int64_t whole = (int64_t)progress->most - progress->least;
    int length = whole > 0 ? (int)(room * ((int64_t)progress->position - progress->least) / whole) : 0, block = max(across * 2 / 3, 2);
    COLORREF color = progress->colored ? progress->bar : GetSysColor(COLOR_HIGHLIGHT);
    kit_fill(dc, 0, 0, width, height, GetSysColor(COLOR_3DSHADOW));
    kit_fill(dc, 1, 1, width, height, GetSysColor(COLOR_3DHILIGHT));
    kit_fill(dc, 1, 1, width - 1, height - 1, progress->grounded ? progress->back : GetSysColor(COLOR_3DFACE));
    for (int at = 0; at < length; at += smooth ? room : block + 2) { /* a block that has begun is whole */
        int end = smooth ? length : min(at + block, room);
        if (upright) kit_fill(dc, 1, 1 + room - end, 1 + across, 1 + room - at, color);
        else kit_fill(dc, 1 + at, 1, 1 + end, 1 + across, color);
    }
    EndPaint(hwnd, &paint);
}

static LRESULT move_to(Window *window, Progress *progress, int64_t position)
{
    int before = progress->position;
    progress->position = (int)max(min(position, (int64_t)progress->most), (int64_t)progress->least);
    if (progress->position != before) InvalidateRect(handle_of(window), NULL, TRUE);
    return before;
}

static LRESULT set_range(Window *window, Progress *progress, int least, int most)
{
    LRESULT before = MAKELONG(progress->least, progress->most);
    progress->least = least, progress->most = max(most, least);
    move_to(window, progress, progress->position);
    InvalidateRect(handle_of(window), NULL, TRUE);
    return before;
}

/* Returns the color from before. */
static LRESULT set_color(Window *window, COLORREF *color, bool *own, LPARAM value)
{
    COLORREF before = *own ? *color : CLR_DEFAULT;
    *own = (COLORREF)value != CLR_DEFAULT, *color = (COLORREF)value;
    InvalidateRect(handle_of(window), NULL, TRUE);
    return (LRESULT)before;
}

LRESULT CALLBACK kit_progress_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Progress *made = window->data = calloc(1, sizeof *made);
        if (made) made->most = 100, made->step = 10;
        return made != NULL;
    }
    Progress *progress = window ? window->data : NULL;
    if (!progress) return DefWindowProcA(hwnd, message, wparam, lparam);
    LRESULT before;
    switch (message) {
    case WM_NCDESTROY: free(progress), window->data = NULL; return 0;
    case WM_PAINT: paint(window, progress); return 0;
    case WM_ERASEBKGND: return 1;
    case PBM_SETRANGE: return set_range(window, progress, LOWORD(lparam), HIWORD(lparam));
    case PBM_SETRANGE32: return set_range(window, progress, (int)wparam, (int)lparam);
    case PBM_GETRANGE:
        if (lparam) *(PBRANGE *)lparam = (PBRANGE){progress->least, progress->most};
        return wparam ? progress->least : progress->most;
    case PBM_GETPOS: return progress->position;
    case PBM_SETPOS: return move_to(window, progress, (int)wparam);
    case PBM_DELTAPOS: return move_to(window, progress, (int64_t)progress->position + (int)wparam);
    case PBM_SETSTEP: before = progress->step, progress->step = (int)wparam; return before;
    case PBM_GETSTEP: return progress->step;
    case PBM_STEPIT: { /* past the end it starts over again */
        int64_t to = (int64_t)progress->position + progress->step, whole = (int64_t)progress->most - progress->least;
        if (to > progress->most) to = whole > 0 ? progress->least + (to - progress->least) % whole : progress->least;
        return move_to(window, progress, to);
    }
    case PBM_SETBARCOLOR: return set_color(window, &progress->bar, &progress->colored, lparam);
    case PBM_SETBKCOLOR: return set_color(window, &progress->back, &progress->grounded, lparam);
    default: return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}
