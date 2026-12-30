/* msctls_updown32: two small arrows beside a field, that make the number in it larger or smaller. */
#include "clock.h"
#include "window.h"

#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TIMER = 1, WAITS = 500, AGAIN = 60, STEPS = 8, OVERLAP = 2 };

typedef struct UpDown {
    HWND buddy;
    int lower, upper, position, base, steps;
    UDACCEL step[STEPS];
    int pressed; /* 1: more, -1: less, 0: neither */
    bool on;     /* the mouse is still on it */
    Uint64 since;
} UpDown;

static bool lies(const Window *window) { return (window->style & UDS_HORZ) != 0; }

/* "1,234" as Windows writes it in the player's country is written with commas here. */
static void write_number(const Window *window, const UpDown *about, char *out, size_t size)
{
    char plain[32];
    if (about->base == 16) { SDL_snprintf(out, size, "0x%04X", (unsigned)about->position); return; }
    SDL_snprintf(plain, sizeof plain, "%d", about->position);
    size_t digits = strlen(plain), at = 0;
    for (size_t i = 0; i < digits && at + 2 < size; ++i) {
        size_t left = digits - i;
        if (i && plain[i - 1] != '-' && left % 3 == 0 && !(window->style & UDS_NOTHOUSANDS)) out[at++] = ',';
        out[at++] = plain[i];
    }
    out[at] = 0;
}

static bool in_list(HWND hwnd)
{
    char kind[16] = "";
    GetClassNameA(hwnd, kind, sizeof kind);
    return !SDL_strcasecmp(kind, "ListBox");
}

static void show_number(const Window *window, const UpDown *about)
{
    char text[48], now[48] = "";
    if (!(window->style & UDS_SETBUDDYINT) || !IsWindow(about->buddy)) return;
    if (in_list(about->buddy)) { SendMessageA(about->buddy, LB_SETCURSEL, (WPARAM)about->position, 0); return; }
    write_number(window, about, text, sizeof text);
    GetWindowTextA(about->buddy, now, sizeof now);
    if (strcmp(now, text)) SetWindowTextA(about->buddy, text);
}

/* What the player has typed counts. False: that is no number of the range. */
static bool read_number(const Window *window, UpDown *about)
{
    char text[48] = "", digits[48], *end;
    size_t at = 0;
    if (!(window->style & UDS_SETBUDDYINT) || !IsWindow(about->buddy)) return true;
    if (in_list(about->buddy)) return about->position = (int)SendMessageA(about->buddy, LB_GETCURSEL, 0, 0), true;
    GetWindowTextA(about->buddy, text, sizeof text);
    for (const char *from = text; *from; ++from) if (*from != ',') digits[at++] = *from;
    digits[at] = 0;
    long number = strtol(digits, &end, about->base);
    if (end == digits || *end || number < min(about->lower, about->upper) || number > max(about->lower, about->upper)) return false;
    return about->position = (int)number, true;
}

static int inside(const UpDown *about, int64_t position)
{
    return (int)max(min(position, (int64_t)max(about->lower, about->upper)), (int64_t)min(about->lower, about->upper));
}

static void scrolled(const Window *window, const UpDown *about, UINT code)
{
    SendMessageA(window->parent, lies(window) ? WM_HSCROLL : WM_VSCROLL, MAKEWPARAM(code, about->position), (LPARAM)handle_of(window));
}

static void move(HWND hwnd, int direction)
{
    const Window *window = window_of(hwnd);
    UpDown *about = window->data;
    UINT held = (UINT)((kit_ticks() - about->since) / 1000), size = 1;
    read_number(window, about);
    for (int i = 0; i < about->steps; ++i) if (!i || held >= about->step[i].nSec) size = about->step[i].nInc;
    int least = min(about->lower, about->upper), most = max(about->lower, about->upper);
    NMUPDOWN tell = {{hwnd, (UINT_PTR)window->id, UDN_DELTAPOS}, about->position, direction * (int)size * (about->upper < about->lower ? -1 : 1)};
    if (SendMessageA(window->parent, WM_NOTIFY, tell.hdr.idFrom, (LPARAM)&tell) || !window_of(hwnd) || !window->data) return; /* it said no */
    int64_t to = (int64_t)about->position + tell.iDelta;
    if (window->style & UDS_WRAP && (to < least || to > most)) to = to < least ? most : least;
    about->position = inside(about, to);
    show_number(window, about);
    scrolled(window, about, SB_THUMBPOSITION);
}

/* Beside its field, which gives it the room. */
static void take_side(HWND hwnd)
{
    const Window *window = window_of(hwnd);
    const UpDown *about = window->data;
    const Window *field = window_of(about->buddy);
    if (!field || !(window->style & (UDS_ALIGNLEFT | UDS_ALIGNRIGHT))) return;
    RECT place;
    GetWindowRect(about->buddy, &place);
    POINT corner = {place.left, place.top};
    ScreenToClient(window->parent, &corner);
    OffsetRect(&place, corner.x - place.left, corner.y - place.top);
    int wide = GetSystemMetrics(SM_CXVSCROLL), whole = place.right - place.left, tall = place.bottom - place.top;
    bool left = window->style & UDS_ALIGNLEFT;
    SetWindowPos(about->buddy, NULL, place.left + (left ? wide - OVERLAP : 0), place.top, whole - wide + OVERLAP, tall, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(hwnd, NULL, left ? place.left : place.right - wide, place.top, wide, tall, SWP_NOZORDER | SWP_NOACTIVATE);
}

static HWND before_it(HWND hwnd) { return GetWindow(hwnd, GW_HWNDPREV); }

static RECT arrow(const Window *window, int direction)
{
    int width = width_of(window), height = height_of(window);
    if (lies(window)) return direction > 0 ? (RECT){width / 2, 0, width, height} : (RECT){0, 0, width / 2, height};
    return direction > 0 ? (RECT){0, 0, width, height / 2} : (RECT){0, height / 2, width, height};
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT area;
    HDC dc = BeginPaint(hwnd, &area);
    const Window *window = window_of(hwnd);
    const UpDown *about = window->data;
    for (int direction = -1; direction <= 1; direction += 2) {
        RECT place = arrow(window, direction);
        UINT kind = lies(window) ? direction > 0 ? DFCS_SCROLLRIGHT : DFCS_SCROLLLEFT : direction > 0 ? DFCS_SCROLLUP : DFCS_SCROLLDOWN;
        if (about->pressed == direction && about->on) kind |= DFCS_PUSHED;
        if (window->style & WS_DISABLED || about->lower == about->upper) kind |= DFCS_INACTIVE;
        DrawFrameControl(dc, &place, DFC_SCROLL, kind);
    }
    EndPaint(hwnd, &area);
}

bool kit_up_down_key(HWND field, WPARAM code)
{
    for (int i = 0; i < WINDOWS; ++i) {
        const Window *window = &kit_windows[i];
        UpDown *about = window->used && window->class->lpfnWndProc == kit_up_down_proc ? window->data : NULL;
        if (!about || about->buddy != field || !(window->style & UDS_ARROWKEYS) || window->style & WS_DISABLED) continue;
        if (code != VK_UP && code != VK_DOWN) return false;
        about->since = kit_ticks();
        move(handle_of(window), code == VK_UP ? 1 : -1);
        return true;
    }
    return false;
}

static void mouse(HWND hwnd, UINT message, POINT at)
{
    const Window *window = window_of(hwnd);
    UpDown *about = window->data;
    if (message == WM_LBUTTONDOWN) {
        RECT more = arrow(window, 1);
        about->pressed = PtInRect(&more, at) ? 1 : -1, about->on = true, about->since = kit_ticks();
        if (window->style & UDS_ARROWKEYS && IsWindow(about->buddy)) SetFocus(about->buddy);
        SetCapture(hwnd), SetTimer(hwnd, TIMER, WAITS, NULL);
        move(hwnd, about->pressed);
    } else if (message == WM_MOUSEMOVE && about->pressed) {
        RECT place = arrow(window, about->pressed);
        about->on = PtInRect(&place, at);
    } else if (about->pressed) { /* let go, or taken away */
        about->pressed = 0;
        KillTimer(hwnd, TIMER);
        if (GetCapture() == hwnd) ReleaseCapture();
        scrolled(window, about, SB_ENDSCROLL);
    }
    InvalidateRect(hwnd, NULL, TRUE);
}

LRESULT CALLBACK kit_up_down_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        UpDown *made = window->data = calloc(1, sizeof *made);
        if (made) *made = (UpDown){.lower = 100, .base = 10, .steps = 3, .step = {{0, 1}, {2, 5}, {5, 20}}};
        return made != NULL;
    }
    UpDown *about = window ? window->data : NULL;
    if (!about) return DefWindowProcA(hwnd, message, wparam, lparam);
    LRESULT before;
    switch (message) {
    case WM_CREATE:
        if (window->style & UDS_AUTOBUDDY) about->buddy = before_it(hwnd), take_side(hwnd);
        return 0;
    case WM_NCDESTROY: free(about), window->data = NULL; return 0;
    case WM_PAINT: paint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_ENABLE: InvalidateRect(hwnd, NULL, TRUE); return 0;
    case WM_LBUTTONDOWN: case WM_MOUSEMOVE: case WM_LBUTTONUP: case WM_CAPTURECHANGED: mouse(hwnd, message, (POINT){(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)}); return 0;
    case WM_TIMER:
        SetTimer(hwnd, TIMER, AGAIN, NULL);
        if (about->pressed && about->on) move(hwnd, about->pressed);
        return 0;
    case UDM_SETRANGE: about->upper = (SHORT)LOWORD(lparam), about->lower = (SHORT)HIWORD(lparam); InvalidateRect(hwnd, NULL, TRUE); return 0;
    case UDM_GETRANGE: return MAKELONG(about->upper, about->lower);
    case UDM_SETRANGE32: about->lower = (int)wparam, about->upper = (int)lparam; InvalidateRect(hwnd, NULL, TRUE); return 0;
    case UDM_GETRANGE32:
        if (wparam) *(int *)wparam = about->lower;
        if (lparam) *(int *)lparam = about->upper;
        return 0;
    case UDM_SETPOS: case UDM_SETPOS32:
        before = about->position;
        about->position = inside(about, message == UDM_SETPOS ? (SHORT)LOWORD(lparam) : (int)lparam);
        show_number(window, about);
        return before;
    case UDM_GETPOS: before = read_number(window, about); return MAKELONG(about->position, !before); /* the upper half says whether it went wrong */
    case UDM_GETPOS32:
        before = read_number(window, about);
        if (lparam) *(BOOL *)lparam = !before;
        return about->position;
    case UDM_SETBUDDY: before = (LRESULT)about->buddy, about->buddy = (HWND)wparam; take_side(hwnd); return before;
    case UDM_GETBUDDY: return (LRESULT)about->buddy;
    case UDM_SETACCEL:
        if (!wparam || !lparam) return FALSE;
        about->steps = (int)min(wparam, (WPARAM)STEPS);
        memcpy(about->step, (const UDACCEL *)lparam, (size_t)about->steps * sizeof *about->step);
        return TRUE;
    case UDM_GETACCEL:
        if (lparam) memcpy((UDACCEL *)lparam, about->step, (size_t)min(wparam, (WPARAM)about->steps) * sizeof *about->step);
        return about->steps;
    case UDM_SETBASE:
        if (wparam != 10 && wparam != 16) return 0;
        before = about->base, about->base = (int)wparam;
        show_number(window, about);
        return before;
    case UDM_GETBASE: return about->base;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

HWND WINAPI CreateUpDownControl(DWORD style, int x, int y, int width, int height, HWND parent, int id, HINSTANCE instance, HWND buddy, int upper, int lower, int position)
{
    HWND made = CreateWindowExA(0, UPDOWN_CLASSA, NULL, style, x, y, width, height, parent, (HMENU)(INT_PTR)id, instance, NULL);
    if (!made) return NULL;
    SendMessageA(made, UDM_SETBUDDY, (WPARAM)buddy, 0), SendMessageA(made, UDM_SETRANGE32, (WPARAM)lower, upper), SendMessageA(made, UDM_SETPOS32, 0, position);
    return made;
}
