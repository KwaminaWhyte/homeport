/* What a program asks about its windows, and the answers Windows gives for messages a program leaves alone. */
#include "window.h"
#include "../platform/posix/internal.h"

#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

BOOL WINAPI IsWindow(HWND hwnd) { return window_of(hwnd) != NULL; }
BOOL WINAPI IsWindowEnabled(HWND hwnd) { return window_of(hwnd) && !(window_of(hwnd)->style & WS_DISABLED); }
HWND WINAPI GetParent(HWND hwnd) { return window_of(hwnd) ? window_of(hwnd)->parent : NULL; }
HWND WINAPI GetDesktopWindow(void) { return NULL; }
/* Programs ask that window how large the screen is. */
static BOOL whole_screen(LPRECT rect) { return *rect = (RECT){0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)}, TRUE; }

BOOL WINAPI IsWindowVisible(HWND hwnd)
{
    Window *window = window_of(hwnd);
    while (window && window->visible && is_child(window)) window = window_of(window->parent);
    return window && window->visible;
}

BOOL WINAPI EnableWindow(HWND hwnd, BOOL enable)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    bool before = (window->style & WS_DISABLED) != 0;
    if (before == !enable) return before;
    window->style ^= WS_DISABLED;
    if (!enable && GetFocus() == hwnd) SetFocus(NULL);
    SendMessageA(hwnd, WM_ENABLE, enable != 0, 0);
    if (is_child(window)) InvalidateRect(hwnd, NULL, TRUE); /* a control draws itself gray; other windows keep their picture */
    return before;
}

/* The dialog on top, or the main window. */
HWND WINAPI GetActiveWindow(void)
{
    Window *main = kit_main_window();
    Window *order[WINDOWS];
    for (int i = kit_in_order(order) - 1; i >= 0; --i) {
        const Window *window = order[i];
        if (window->visible && !window->empty && !is_child(window) && window != main && !(window->ex_style & WS_EX_NOACTIVATE)) return handle_of(window);
    }
    return main ? handle_of(main) : NULL;
}

HWND WINAPI SetActiveWindow(HWND hwnd)
{
    HWND before = GetActiveWindow();
    if (window_of(hwnd)) BringWindowToTop(hwnd), SetFocus(hwnd);
    return before;
}

HWND WINAPI GetForegroundWindow(void) { return GetActiveWindow(); }
BOOL WINAPI SetForegroundWindow(HWND hwnd) { return window_of(hwnd) && (BringWindowToTop(hwnd), SetFocus(hwnd), TRUE); }

/* Places */

BOOL WINAPI GetClientRect(HWND hwnd, LPRECT rect)
{
    Window *window = window_of(hwnd);
    if (hwnd == GetDesktopWindow() && rect) return whole_screen(rect);
    if (!window) return FALSE;
    *rect = (RECT){0, 0, width_of(window), height_of(window)};
    return TRUE;
}

POINT kit_origin(const Window *window)
{
    POINT at = {0, 0};
    while (window && window != kit_main_window()) {
        at.x += window->place.left, at.y += window->place.top;
        window = is_child(window) ? window_of(window->parent) : NULL;
    }
    return at;
}

BOOL WINAPI ClientToScreen(HWND hwnd, LPPOINT point)
{
    const Window *window = window_of(hwnd);
    if (!window || !point) return FALSE;
    POINT origin = kit_origin(window);
    point->x += origin.x, point->y += origin.y;
    return TRUE;
}

BOOL WINAPI ScreenToClient(HWND hwnd, LPPOINT point)
{
    const Window *window = window_of(hwnd);
    if (!window || !point) return FALSE;
    POINT origin = kit_origin(window);
    point->x -= origin.x, point->y -= origin.y;
    return TRUE;
}

BOOL WINAPI GetWindowRect(HWND hwnd, LPRECT rect)
{
    const Window *window = window_of(hwnd);
    if (hwnd == GetDesktopWindow() && rect) return whole_screen(rect);
    if (!window || !rect) return FALSE;
    /* The Mac draws the main window's border and title, but programs find their picture from where Windows would have them. */
    if (window == kit_main_window() && !kit_display_is_open()) {
        *rect = (RECT){0, 0, width_of(window), height_of(window)};
        return AdjustWindowRectEx(rect, window->style, kit_menu_height() != 0, window->ex_style);
    }
    POINT at = kit_origin(window);
    int border = edge_of(window), title = window->frame ? CAPTION : 0;
    *rect = (RECT){at.x - border, at.y - border - title, at.x + width_of(window) + border, at.y + height_of(window) + border};
    return TRUE;
}

/* The place a window has when it is neither minimised nor filling the screen: always, here. */
/* Some give the length of a structure with one more rectangle at its end, which Microsoft's header has for the Mac of old. */
BOOL WINAPI GetWindowPlacement(HWND hwnd, WINDOWPLACEMENT *place)
{
    if (!place || place->length < sizeof *place) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    if (!GetWindowRect(hwnd, &place->rcNormalPosition)) return FALSE;
    place->flags = 0, place->showCmd = !IsWindowVisible(hwnd) ? SW_HIDE : IsIconic(hwnd) ? SW_SHOWMINIMIZED : SW_SHOWNORMAL;
    place->ptMinPosition = place->ptMaxPosition = (POINT){-1, -1};
    return TRUE;
}

BOOL WINAPI SetWindowPlacement(HWND hwnd, const WINDOWPLACEMENT *place)
{
    if (!place || place->length < sizeof *place) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    const RECT *at = &place->rcNormalPosition;
    if (!MoveWindow(hwnd, at->left, at->top, at->right - at->left, at->bottom - at->top, TRUE)) return FALSE;
    ShowWindow(hwnd, (int)place->showCmd);
    return TRUE;
}

BOOL WINAPI ValidateRect(HWND hwnd, const RECT *rect)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    if (!rect) window->invalid = window->erase = false;
    return TRUE;
}

/* The part that waits to be painted, for a program that asks before or instead of BeginPaint. */
BOOL WINAPI GetUpdateRect(HWND hwnd, LPRECT rect, BOOL erase)
{
    Window *window = window_of(hwnd);
    if (rect) *rect = (RECT){0};
    if (!window || !window->invalid) return FALSE;
    if (rect) *rect = window->update;
    if (erase && window->erase) window->erase = !SendMessageA(hwnd, WM_ERASEBKGND, (WPARAM)window->dc, 0);
    return TRUE;
}

/* The window has no caption of its own to flash: the Dock tells of it. The answer is whether it was in use. */
BOOL WINAPI FlashWindow(HWND hwnd, BOOL invert)
{
    const Window *window = window_of(hwnd);
    if (!window) return FALSE;
    if (invert && window == kit_main_window() && !kit_is_active()) SDL_FlashWindow(kit_shown(), SDL_FLASH_BRIEFLY);
    return kit_is_active();
}

/* A region counts as the box around it. The frame has nothing of its own to draw here. */
BOOL WINAPI RedrawWindow(HWND hwnd, const RECT *rect, HRGN region, UINT flags)
{
    RECT box;
    Window *window = window_of(hwnd);
    if (!window) return hwnd == NULL;
    if (region && GetRgnBox(region, &box)) rect = &box;
    if (flags & RDW_INVALIDATE) InvalidateRect(hwnd, rect, (flags & RDW_ERASE) != 0);
    else if (flags & RDW_VALIDATE) ValidateRect(hwnd, rect);
    if (flags & RDW_INTERNALPAINT) window->asked = true;
    else if (flags & RDW_NOINTERNALPAINT) window->asked = false;
    for (int i = 0; flags & RDW_ALLCHILDREN && i < WINDOWS; ++i) {
        const Window *child = &kit_windows[i];
        if (child->used && is_child(child) && child->parent == hwnd) RedrawWindow(handle_of(child), NULL, NULL, flags & ~(UINT)RDW_INTERNALPAINT);
    }
    if (flags & (RDW_UPDATENOW | RDW_ERASENOW)) UpdateWindow(hwnd);
    return TRUE;
}

/* Values */

/* A class field, read or replaced for every window of the class. */
static ULONG_PTR class_field(HWND hwnd, int index, const LONG_PTR *value)
{
    Window *window = window_of(hwnd);
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), 0;
    WNDCLASSA *class = (WNDCLASSA *)window->class;
    ULONG_PTR before;
    switch (index) {
    case GCLP_HCURSOR: before = (ULONG_PTR)class->hCursor; if (value) class->hCursor = (HCURSOR)*value; return before;
    case GCLP_HICON: before = (ULONG_PTR)class->hIcon; if (value) class->hIcon = (HICON)*value; return before;
    case GCLP_HBRBACKGROUND: before = (ULONG_PTR)class->hbrBackground; if (value) class->hbrBackground = (HBRUSH)*value; return before;
    case GCLP_WNDPROC: before = (ULONG_PTR)class->lpfnWndProc; if (value) class->lpfnWndProc = (WNDPROC)*value; return before;
    case GCL_STYLE: before = class->style; if (value) class->style = (UINT)*value; return before;
    case GCL_CBWNDEXTRA: if (!value) return (ULONG_PTR)class->cbWndExtra; break;
    case GCL_CBCLSEXTRA: if (!value) return (ULONG_PTR)class->cbClsExtra; break;
    case GCLP_HMODULE: if (!value) return (ULONG_PTR)class->hInstance; break;
    case GCLP_MENUNAME: if (!value) return (ULONG_PTR)class->lpszMenuName; break;
    case GCW_ATOM: if (!value) return kit_class_atom(class); break;
    case GCLP_HICONSM: return SetLastError(NO_ERROR), 0; /* Windows makes a small one from the other, and does not show it here */
    default: break;
    }
    SetLastError(ERROR_INVALID_INDEX);
    return 0;
}

ULONG_PTR WINAPI GetClassLongPtrA(HWND hwnd, int index) { return class_field(hwnd, index, NULL); }
ULONG_PTR WINAPI SetClassLongPtrA(HWND hwnd, int index, LONG_PTR value) { return class_field(hwnd, index, &value); }

static int extra_size(const Window *window) { return max(window->class->cbWndExtra, 0); }

LONG_PTR WINAPI GetWindowLongPtrA(HWND hwnd, int index)
{
    const Window *window = window_of(hwnd);
    if (!window) return 0;
    switch (index) {
    case GWLP_WNDPROC: return (LONG_PTR)window->proc;
    case GWLP_HINSTANCE: return (LONG_PTR)GetModuleHandleA(NULL);
    case GWLP_ID: return window->id;
    case GWLP_HWNDPARENT: return (LONG_PTR)window->parent;
    case GWL_STYLE: return (LONG)(window->style | (window->visible ? WS_VISIBLE : 0) | (window->zoomed ? WS_MAXIMIZE : 0) | (window->small ? WS_MINIMIZE : 0));
    case GWL_EXSTYLE: return (LONG)window->ex_style;
    case GWLP_USERDATA: return window->user;
    default: break;
    }
    LONG_PTR value = 0;
    if (index >= 0 && index + (int)sizeof value <= extra_size(window)) memcpy(&value, window->extra + index, sizeof value);
    return value;
}

/* A program written for 32 bits may have cut a window procedure's address in half. All of the program's
 * procedures are within 4 GB of this file's, which gives the other half. */
static WNDPROC whole_procedure(LONG_PTR value)
{
    uintptr_t here = (uintptr_t)(void *)kit_default, low = (uint32_t)value;
    if (!value || value != (value < 0 ? (LONG_PTR)(LONG)value : (LONG_PTR)low)) return (WNDPROC)value;
    uintptr_t whole = (here & ~(uintptr_t)0xffffffff) | low;
    if (whole > here && whole - here > 0x80000000u) whole -= 0x100000000u;
    else if (here > whole && here - whole > 0x80000000u) whole += 0x100000000u;
    return (WNDPROC)whole;
}

LONG_PTR WINAPI SetWindowLongPtrA(HWND hwnd, int index, LONG_PTR value)
{
    Window *window = window_of(hwnd);
    if (!window) return 0;
    LONG_PTR before = GetWindowLongPtrA(hwnd, index);
    switch (index) {
    case GWLP_WNDPROC: window->proc = whole_procedure(value); break;
    case GWLP_ID: window->id = value; break;
    case GWLP_HWNDPARENT: if ((HWND)value != hwnd) window->parent = (HWND)value; break; /* the owner, for a window of its own */
    case GWL_STYLE:
        window->style = (DWORD)value & ~(DWORD)WS_VISIBLE;
        if (value & WS_VISIBLE && !window->visible) {
            /* A layered window that nobody gave a picture is seen by no one, and is there for its messages. */
            if (window->ex_style & WS_EX_LAYERED && window->ex_style & WS_EX_TRANSPARENT) window->empty = true;
            ShowWindow(hwnd, SW_SHOWNA);
        }
        break;
    case GWL_EXSTYLE: window->ex_style = (DWORD)value; break;
    case GWLP_USERDATA: window->user = value; break;
    default:
        if (index >= 0 && index + (int)sizeof value <= extra_size(window)) memcpy(window->extra + index, &value, sizeof value);
        break;
    }
    return before;
}

/* The 32-bit calls keep a program's own values at the offsets it counts in 4-byte steps. */
static bool is_small(const Window *window, int index)
{
    return index >= 0 && index + (int)sizeof(LONG) <= extra_size(window) && window->class->lpfnWndProc != kit_dialog_proc;
}

LONG_PTR WINAPI GetWindowLongA(HWND hwnd, int index)
{
    const Window *window = window_of(hwnd);
    LONG value = 0;
    if (!window || !is_small(window, index)) return GetWindowLongPtrA(hwnd, index);
    memcpy(&value, window->extra + index, sizeof value);
    return value;
}

LONG_PTR WINAPI SetWindowLongA(HWND hwnd, int index, LONG_PTR value)
{
    Window *window = window_of(hwnd);
    if (!window || !is_small(window, index)) return SetWindowLongPtrA(hwnd, index, value);
    LONG before = (LONG)GetWindowLongA(hwnd, index), small = (LONG)value;
    memcpy(window->extra + index, &small, sizeof small);
    return before;
}

int WINAPI GetDlgCtrlID(HWND hwnd) { return window_of(hwnd) ? (int)window_of(hwnd)->id : 0; }

LRESULT WINAPI CallWindowProcA(WNDPROC proc, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    proc = whole_procedure((LONG_PTR)proc);
    return proc ? proc(hwnd, message, wparam, lparam) : 0;
}

/* The main window shows its menu; the others only keep theirs. */
BOOL WINAPI SetMenu(HWND hwnd, HMENU menu)
{
    Window *window = window_of(hwnd);
    if (!window || is_child(window)) return FALSE;
    window->id = (LONG_PTR)menu;
    if (window == kit_main_window()) kit_show_menu(menu);
    return TRUE;
}

HMENU WINAPI GetMenu(HWND hwnd)
{
    const Window *window = window_of(hwnd);
    return window && !is_child(window) ? (HMENU)window->id : NULL;
}

/* Text */

BOOL WINAPI SetWindowTextA(HWND hwnd, LPCSTR text) { return window_of(hwnd) && (BOOL)SendMessageA(hwnd, WM_SETTEXT, 0, (LPARAM)text); }

int WINAPI GetWindowTextA(HWND hwnd, LPSTR text, int size)
{
    if (!text || size <= 0) return 0;
    *text = 0;
    return window_of(hwnd) ? (int)SendMessageA(hwnd, WM_GETTEXT, (WPARAM)size, (LPARAM)text) : 0;
}

int WINAPI GetWindowTextLengthA(HWND hwnd) { return window_of(hwnd) ? (int)SendMessageA(hwnd, WM_GETTEXTLENGTH, 0, 0) : 0; }

static LRESULT set_text(Window *window, const char *text)
{
    char *copy = strdup(text ? text : "");
    if (!copy) return FALSE;
    free(window->text);
    window->text = copy;
    if (window == kit_main_window()) kit_show_title(copy);
    if (window->frame) kit_draw_frame(window);
    return TRUE;
}

static HWND top_of(HWND hwnd)
{
    while (is_child(window_of(hwnd)) && window_of(window_of(hwnd)->parent)) hwnd = window_of(hwnd)->parent;
    return hwnd;
}

LRESULT kit_default(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    static HBRUSH white, face;
    static bool alt_alone;
    Window *window = window_of(hwnd);
    if (!window) return 0;
    const char *text = window->text ? window->text : "";
    PAINTSTRUCT paint;
    switch (message) {
    case WM_NCCREATE: return TRUE;
    case WM_NCHITTEST: return HTCLIENT;
    case WM_NOTIFYFORMAT: return lparam == NF_QUERY ? NFR_ANSI : 0; /* the letters of what a control tells */
    case WM_WINDOWPOSCHANGED: {
        const WINDOWPOS *place = (const WINDOWPOS *)lparam;
        if (!(place->flags & SWP_NOMOVE)) SendMessageA(hwnd, WM_MOVE, 0, MAKELPARAM(window->place.left, window->place.top));
        if (!(place->flags & SWP_NOSIZE) && window_of(hwnd))
            SendMessageA(hwnd, WM_SIZE, window->zoomed ? SIZE_MAXIMIZED : SIZE_RESTORED, MAKELPARAM(width_of(window), height_of(window)));
        return 0;
    }
    case WM_SETTEXT: return set_text(window, (const char *)lparam);
    case WM_GETTEXTLENGTH: return (LRESULT)strlen(text);
    case WM_GETTEXT:
        if (!wparam || !lparam) return 0;
        snprintf((char *)lparam, (size_t)wparam, "%s", text);
        return (LRESULT)strlen((char *)lparam);
    case WM_SETFONT:
        window->font = (HFONT)wparam;
        if (LOWORD(lparam)) InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    case WM_GETFONT: return (LRESULT)window->font;
    case WM_ERASEBKGND:
        if (!window->class->hbrBackground) return FALSE;
        kit_erase((HDC)wparam, &window->update, window->class->hbrBackground);
        return TRUE;
    case WM_PAINT: /* nobody painted, and it must not be asked for ever */
        BeginPaint(hwnd, &paint);
        EndPaint(hwnd, &paint);
        return 0;
    case WM_SETCURSOR: /* the parent first, then the class */
        if (is_child(window) && SendMessageA(window->parent, message, wparam, lparam)) return TRUE;
        if (window_of((HWND)wparam) == window && window->class->hCursor && (SHORT)LOWORD(lparam) == HTCLIENT) return SetCursor(window->class->hCursor), TRUE;
        return FALSE;
    case WM_ACTIVATE:
        if (LOWORD(wparam) != WA_INACTIVE) SetFocus(hwnd);
        return 0;
    case WM_SYSKEYDOWN:
        if (wparam == VK_F4) PostMessageA(hwnd, WM_CLOSE, 0, 0);
        alt_alone = wparam == VK_MENU && (alt_alone || !(lparam & 1 << 30));
        return 0;
    case WM_SYSKEYUP:
    case WM_KEYUP: /* Alt pressed and let go, with nothing between, goes to the menu bar */
        if (wparam == VK_MENU && alt_alone) alt_alone = false, SendMessageA(top_of(hwnd), WM_SYSCOMMAND, SC_KEYMENU, 0);
        return 0;
    case WM_KEYDOWN:
        if (wparam == VK_F10) SendMessageA(top_of(hwnd), WM_SYSCOMMAND, SC_KEYMENU, 0);
        return 0;
    case WM_SYSCHAR:
        alt_alone = false;
        if (wparam != VK_RETURN) SendMessageA(top_of(hwnd), WM_SYSCOMMAND, SC_KEYMENU, (LPARAM)wparam);
        return 0;
    case WM_SYSCOMMAND: /* the title bar's own menu, which a program may send itself */
        switch (wparam & 0xfff0) {
        case SC_CLOSE: return SendMessageA(hwnd, WM_CLOSE, 0, 0);
        case SC_MINIMIZE: return ShowWindow(hwnd, SW_MINIMIZE), 0;
        case SC_MAXIMIZE: return ShowWindow(hwnd, SW_SHOWMAXIMIZED), 0;
        case SC_RESTORE: return ShowWindow(hwnd, SW_RESTORE), 0;
        case SC_KEYMENU: return kit_menu_key(hwnd, (WPARAM)lparam), 0;
        default: return 0;
        }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
        if (!white) white = CreateSolidBrush(GetSysColor(COLOR_WINDOW));
        SetBkColor((HDC)wparam, GetSysColor(COLOR_WINDOW));
        return (LRESULT)white;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        if (!face) face = CreateSolidBrush(GetSysColor(COLOR_3DFACE));
        SetBkColor((HDC)wparam, GetSysColor(COLOR_3DFACE));
        return (LRESULT)face;
    default: return 0;
    }
}

void kit_show_title(const char *text)
{
    char utf8[1024];
    SDL_SetWindowTitle(kit_shown(), text && rr95_native_utf8(text, utf8, sizeof utf8) ? utf8 : "");
}
