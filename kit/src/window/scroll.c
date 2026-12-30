/* Scroll bars. The control draws itself and tells its parent; the two bars that belong to a window only keep their numbers,
 * for the program to read back: they are not drawn, and take no room from the window. */
#include "window.h"

enum { ARROW = 16, SMALLEST_THUMB = 8, REPEAT = 50, FIRST_REPEAT = 400 };

static ScrollState *state_of(HWND hwnd, int bar)
{
    Window *window = window_of(hwnd);
    if (!window || bar < SB_HORZ || bar > SB_CTL) return SetLastError(window ? ERROR_INVALID_PARAMETER : ERROR_INVALID_WINDOW_HANDLE), NULL;
    return &window->bars[bar];
}

/* The last position is the one that shows the last page. */
static int most_of(const ScrollState *state) { return max(state->most - max(state->page - 1, 0), state->least); }

static void settle(ScrollState *state)
{
    int count = state->most - state->least + 1;
    state->page = max(min(state->page, count), 0);
    state->position = max(min(state->position, most_of(state)), state->least);
}

int WINAPI SetScrollInfo(HWND hwnd, int bar, LPCSCROLLINFO info, BOOL redraw)
{
    ScrollState *state = state_of(hwnd, bar);
    if (!state || !info) return 0;
    if (info->fMask & SIF_RANGE) state->least = info->nMin, state->most = max(info->nMax, info->nMin);
    if (info->fMask & SIF_PAGE) state->page = (int)min(info->nPage, (UINT)INT32_MAX);
    if (info->fMask & SIF_POS) state->position = info->nPos;
    if (info->fMask & (SIF_RANGE | SIF_PAGE | SIF_POS)) settle(state);
    if (redraw && bar == SB_CTL) InvalidateRect(hwnd, NULL, FALSE);
    return state->position;
}

BOOL WINAPI GetScrollInfo(HWND hwnd, int bar, LPSCROLLINFO info)
{
    const ScrollState *state = state_of(hwnd, bar);
    if (!state || !info) return FALSE;
    if (info->fMask & SIF_RANGE) info->nMin = state->least, info->nMax = state->most;
    if (info->fMask & SIF_PAGE) info->nPage = (UINT)state->page;
    if (info->fMask & SIF_POS) info->nPos = state->position;
    if (info->fMask & SIF_TRACKPOS) info->nTrackPos = state->track;
    return TRUE;
}

int WINAPI SetScrollPos(HWND hwnd, int bar, int position, BOOL redraw)
{
    int before = GetScrollPos(hwnd, bar);
    const SCROLLINFO info = {.cbSize = sizeof info, .fMask = SIF_POS, .nPos = position};
    SetScrollInfo(hwnd, bar, &info, redraw);
    return before;
}

int WINAPI GetScrollPos(HWND hwnd, int bar)
{
    const ScrollState *state = state_of(hwnd, bar);
    return state ? state->position : 0;
}

BOOL WINAPI SetScrollRange(HWND hwnd, int bar, int least, int most, BOOL redraw)
{
    const SCROLLINFO info = {.cbSize = sizeof info, .fMask = SIF_RANGE, .nMin = least, .nMax = most};
    if (!state_of(hwnd, bar)) return FALSE;
    SetScrollInfo(hwnd, bar, &info, redraw);
    return TRUE;
}

BOOL WINAPI GetScrollRange(HWND hwnd, int bar, LPINT least, LPINT most)
{
    const ScrollState *state = state_of(hwnd, bar);
    if (least) *least = state ? state->least : 0;
    if (most) *most = state ? state->most : 0;
    return state != NULL;
}

BOOL WINAPI ShowScrollBar(HWND hwnd, int bar, BOOL show)
{
    Window *window = window_of(hwnd);
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    if (bar == SB_CTL) return ShowWindow(hwnd, show ? SW_SHOW : SW_HIDE), TRUE;
    DWORD styles = (bar != SB_VERT ? WS_HSCROLL : 0) | (bar != SB_HORZ ? WS_VSCROLL : 0);
    window->style = show ? window->style | styles : window->style & ~styles;
    return TRUE;
}

BOOL WINAPI EnableScrollBar(HWND hwnd, UINT bar, UINT arrows)
{
    Window *window = window_of(hwnd);
    bool changed = false;
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    for (int i = SB_HORZ; i <= SB_CTL; ++i) {
        if (bar != (UINT)i && !(bar == SB_BOTH && i != SB_CTL)) continue;
        changed |= window->bars[i].disabled != arrows;
        window->bars[i].disabled = arrows;
    }
    if (bar == SB_CTL) InvalidateRect(hwnd, NULL, FALSE);
    return changed;
}

/* The control */

static struct { HWND hwnd; int part, grip; } pressed; /* one mouse, so one bar at a time */

static bool is_upright(const Window *window) { return (window->style & SBS_VERT) != 0; }
static int length_of(const Window *window) { return is_upright(window) ? height_of(window) : width_of(window); }
static int arrow_of(const Window *window) { return min(ARROW, length_of(window) / 2); }

/* Where the thumb starts, and its length: 0 when there is nothing to scroll. */
static int thumb_of(const Window *window, int position, int *length)
{
    const ScrollState *state = &window->bars[SB_CTL];
    int room = length_of(window) - 2 * arrow_of(window), steps = most_of(state) - state->least, count = state->most - state->least + 1;
    *length = state->page ? max(MulDiv(room, state->page, count), SMALLEST_THUMB) : ARROW;
    if (steps <= 0 || room <= *length || state->disabled == ESB_DISABLE_BOTH || window->style & WS_DISABLED) return *length = 0, arrow_of(window);
    return arrow_of(window) + MulDiv(room - *length, position - state->least, steps);
}

static int part_at(const Window *window, int at)
{
    int length, thumb = thumb_of(window, window->bars[SB_CTL].position, &length);
    if (at < arrow_of(window)) return SB_LINEUP;
    if (at >= length_of(window) - arrow_of(window)) return SB_LINEDOWN;
    if (!length) return -1;
    return at < thumb ? SB_PAGEUP : at >= thumb + length ? SB_PAGEDOWN : SB_THUMBTRACK;
}

static void tell(const Window *window, int code, int position)
{
    if (code >= 0) SendMessageA(window->parent, is_upright(window) ? WM_VSCROLL : WM_HSCROLL, MAKEWPARAM(code, position), (LPARAM)handle_of(window));
}

static void draw(const Window *window, HDC dc)
{
    static HBRUSH track;
    const ScrollState *state = &window->bars[SB_CTL];
    bool upright = is_upright(window), held = pressed.hwnd == handle_of(window);
    int size = arrow_of(window), whole = length_of(window), length, thumb = thumb_of(window, held && pressed.part == SB_THUMBTRACK ? state->track : state->position, &length);
    RECT all = {0, 0, width_of(window), height_of(window)};
    if (!track) track = CreateSolidBrush(RGB(224, 224, 224));
    FillRect(dc, &all, track);
    for (int i = 0; i < 2; ++i) {
        RECT arrow = all;
        UINT which = upright ? (i ? DFCS_SCROLLDOWN : DFCS_SCROLLUP) : i ? DFCS_SCROLLRIGHT : DFCS_SCROLLLEFT;
        if (upright) arrow.top = i ? whole - size : 0, arrow.bottom = arrow.top + size;
        else arrow.left = i ? whole - size : 0, arrow.right = arrow.left + size;
        if (!length) which |= DFCS_INACTIVE;
        if (held && pressed.part == (i ? SB_LINEDOWN : SB_LINEUP)) which |= DFCS_PUSHED;
        DrawFrameControl(dc, &arrow, DFC_SCROLL, which);
    }
    RECT box = upright ? (RECT){0, thumb, all.right, thumb + length} : (RECT){thumb, 0, thumb + length, all.bottom};
    if (length) DrawFrameControl(dc, &box, DFC_BUTTON, DFCS_BUTTONPUSH);
}

static void drag(Window *window, int at)
{
    ScrollState *state = &window->bars[SB_CTL];
    int length, first = thumb_of(window, state->least, &length), room = length_of(window) - 2 * arrow_of(window) - length;
    int now = state->least + (room > 0 ? MulDiv(max(min(at - pressed.grip - first, room), 0), most_of(state) - state->least, room) : 0);
    if (!length || now == state->track) return;
    state->track = now;
    InvalidateRect(handle_of(window), NULL, FALSE);
    tell(window, SB_THUMBTRACK, now);
}

static void let_go(Window *window)
{
    int part = pressed.part, track = window->bars[SB_CTL].track;
    HWND hwnd = handle_of(window);
    pressed.hwnd = NULL;
    KillTimer(hwnd, 1);
    InvalidateRect(hwnd, NULL, FALSE);
    if (part == SB_THUMBTRACK) tell(window, SB_THUMBPOSITION, track);
    if (IsWindow(hwnd)) tell(window, SB_ENDSCROLL, 0);
}

static void press_key(const Window *window, WPARAM key)
{
    static const struct { BYTE key, code; } keys[] = {{VK_UP, SB_LINEUP}, {VK_LEFT, SB_LINEUP}, {VK_DOWN, SB_LINEDOWN}, {VK_RIGHT, SB_LINEDOWN},
        {VK_PRIOR, SB_PAGEUP}, {VK_NEXT, SB_PAGEDOWN}, {VK_HOME, SB_TOP}, {VK_END, SB_BOTTOM}};
    for (size_t i = 0; i < SDL_arraysize(keys); ++i) {
        if (keys[i].key == key) tell(window, keys[i].code, 0), tell(window, SB_ENDSCROLL, 0);
    }
}

LRESULT CALLBACK kit_scroll_bar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    PAINTSTRUCT area;
    int at = is_upright(window) ? (SHORT)HIWORD(lparam) : (SHORT)LOWORD(lparam), length;
    switch (message) {
    case WM_CREATE: window->bars[SB_CTL].most = 100; return 0;
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT:
        draw(window, BeginPaint(hwnd, &area));
        EndPaint(hwnd, &area);
        return 0;
    case WM_ENABLE: InvalidateRect(hwnd, NULL, FALSE); return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS;
    case WM_KEYDOWN: press_key(window, wparam); return 0;
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONDOWN:
        pressed.part = part_at(window, at);
        if (pressed.part < 0) return 0;
        pressed.hwnd = hwnd;
        window->bars[SB_CTL].track = window->bars[SB_CTL].position;
        pressed.grip = at - thumb_of(window, window->bars[SB_CTL].position, &length);
        SetCapture(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        if (pressed.part == SB_THUMBTRACK) return 0;
        SetTimer(hwnd, 1, FIRST_REPEAT, NULL);
        tell(window, pressed.part, 0);
        return 0;
    case WM_MOUSEMOVE:
        if (pressed.hwnd == hwnd && pressed.part == SB_THUMBTRACK) drag(window, at);
        return 0;
    case WM_TIMER:
        if (pressed.hwnd != hwnd) return 0;
        SetTimer(hwnd, 1, REPEAT, NULL);
        tell(window, pressed.part, 0);
        return 0;
    case WM_LBUTTONUP:
        if (pressed.hwnd == hwnd) ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        if (pressed.hwnd == hwnd) let_go(window);
        return 0;
    case SBM_SETPOS: return SetScrollPos(hwnd, SB_CTL, (int)wparam, lparam != 0);
    case SBM_GETPOS: return GetScrollPos(hwnd, SB_CTL);
    case SBM_SETRANGE:
    case SBM_SETRANGEREDRAW: SetScrollRange(hwnd, SB_CTL, (int)wparam, (int)lparam, message == SBM_SETRANGEREDRAW); return 0;
    case SBM_GETRANGE: return GetScrollRange(hwnd, SB_CTL, (LPINT)wparam, (LPINT)lparam);
    case SBM_ENABLE_ARROWS: return EnableScrollBar(hwnd, SB_CTL, (UINT)wparam);
    case SBM_SETSCROLLINFO: return SetScrollInfo(hwnd, SB_CTL, (LPCSCROLLINFO)lparam, wparam != 0);
    case SBM_GETSCROLLINFO: return GetScrollInfo(hwnd, SB_CTL, (LPSCROLLINFO)lparam);
    default: return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

/* Moves what the window shows. The part that comes into view waits to be painted. */
int WINAPI ScrollWindowEx(HWND hwnd, int dx, int dy, const RECT *rect, const RECT *clip, HRGN update, LPRECT box, UINT flags)
{
    Window *window = window_of(hwnd);
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), 0;
    RECT all = {0, 0, width_of(window), height_of(window)}, from = all, to, inside = all;
    if (rect) IntersectRect(&from, rect, &all);
    if (clip) IntersectRect(&inside, clip, &all);
    to = from;
    OffsetRect(&to, dx, dy);
    HRGN gone = CreateRectRgnIndirect(&from), kept = CreateRectRgn(0, 0, 0, 0);
    if (IntersectRect(&to, &to, &inside)) {
        BitBlt(window->dc, to.left, to.top, to.right - to.left, to.bottom - to.top, window->dc, to.left - dx, to.top - dy, SRCCOPY);
        SetRectRgn(kept, to.left, to.top, to.right, to.bottom);
    }
    HRGN room = CreateRectRgnIndirect(&inside);
    CombineRgn(gone, gone, kept, RGN_DIFF);
    int kind = CombineRgn(gone, gone, room, RGN_AND);
    RECT part = {0};
    if (kind != NULLREGION) GetRgnBox(gone, &part);
    if (update) CombineRgn(update, gone, NULL, RGN_COPY);
    if (box) *box = part;
    if (flags & SW_INVALIDATE && kind != NULLREGION) InvalidateRect(hwnd, &part, (flags & SW_ERASE) != 0);
    DeleteObject(gone), DeleteObject(kept), DeleteObject(room);
    for (int i = 0; flags & SW_SCROLLCHILDREN && i < WINDOWS; ++i) {
        Window *child = &kit_windows[i];
        if (!child->used || !is_child(child) || child->parent != hwnd || (rect && !IntersectRect(&part, &child->place, rect))) continue;
        kit_place(child, child->place.left + dx, child->place.top + dy, width_of(child), height_of(child));
    }
    kit_window_changed();
    return kind;
}

BOOL WINAPI ScrollWindow(HWND hwnd, int dx, int dy, const RECT *rect, const RECT *clip)
{
    return ScrollWindowEx(hwnd, dx, dy, rect, clip, NULL, NULL, SW_INVALIDATE | SW_ERASE | (rect ? 0u : SW_SCROLLCHILDREN)) != 0;
}
