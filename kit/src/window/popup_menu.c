/* Menus that open at a place of the program's choice. Each is a small window of its own, above the rest; the program waits meanwhile. */
#include "window.h"
#include "menu.h"

#include <string.h>

enum { DEEPEST = 8 };

typedef struct Level { HMENU menu; HWND window; int hot; } Level;
static Level levels[DEEPEST];
static int depth; /* menus on the screen; 0 when none is */

static int level_of(HWND window)
{
    for (int i = depth - 1; i >= 0; --i) {
        if (levels[i].window == window) return i;
    }
    return -1;
}

static LRESULT CALLBACK popup_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    int level = level_of(hwnd);
    PAINTSTRUCT area;
    if (message != WM_PAINT || level < 0) return DefWindowProcA(hwnd, message, wparam, lparam);
    HDC dc = BeginPaint(hwnd, &area);
    kit_menu_paint(dc, levels[level].menu, (POINT){0, 0}, levels[level].hot);
    EndPaint(hwnd, &area);
    return 0;
}

static void close_from(int level)
{
    while (depth > level) DestroyWindow(levels[--depth].window);
}

static bool open_level(HMENU menu, int x, int y, HWND owner, UINT position)
{
    static bool ready;
    if (!ready) ready = RegisterClassA(&(WNDCLASSA){.lpszClassName = "#32768", .lpfnWndProc = popup_proc});
    if (depth == DEEPEST || GetMenuItemCount(menu) < 0) return false;
    if (owner) SendMessageA(owner, WM_INITMENUPOPUP, (WPARAM)menu, MAKELPARAM(position, 0));
    SIZE size = kit_menu_size(menu);
    x = max(0, min(x, GetSystemMetrics(SM_CXSCREEN) - (int)size.cx)), y = max(0, min(y, GetSystemMetrics(SM_CYSCREEN) - (int)size.cy));
    HWND window = CreateWindowExA(0, "#32768", "", WS_POPUP, x, y, size.cx, size.cy, NULL, NULL, NULL, NULL);
    if (!window) return false;
    levels[depth++] = (Level){menu, window, -1};
    ShowWindow(window, SW_SHOWNOACTIVATE);
    UpdateWindow(window);
    return true;
}

static void set_hot(int level, int row)
{
    if (levels[level].hot == row) return;
    levels[level].hot = row;
    InvalidateRect(levels[level].window, NULL, TRUE);
}

static void open_under(int level, int row, HWND owner)
{
    HMENU sub = GetSubMenu(levels[level].menu, row);
    if (depth > level + 1 && levels[level + 1].menu == sub) return;
    close_from(level + 1);
    if (!sub) return;
    RECT place = window_of(levels[level].window)->place, line = kit_menu_row(levels[level].menu, row);
    open_level(sub, place.right - 3, place.top + line.top, owner, (UINT)row);
}

/* The menu under the cursor and the row in it. */
static int find(POINT at, int *row)
{
    for (int i = depth - 1; i >= 0; --i) {
        RECT place = window_of(levels[i].window)->place;
        if (!PtInRect(&place, at)) continue;
        *row = kit_menu_row_at(levels[i].menu, at.x - place.left, at.y - place.top);
        return i;
    }
    return -1;
}

static bool usable(HMENU menu, int row)
{
    const MenuItem *item = row < 0 ? NULL : kit_menu_item(menu, (UINT)row, MF_BYPOSITION);
    return item && !(item->flags & (MF_GRAYED | MF_DISABLED | MF_SEPARATOR));
}

/* The number of what the player chose; 0 to go on, -1 when the menu is left. */
static int key(WPARAM code, HWND owner)
{
    int level = depth - 1, count = GetMenuItemCount(levels[level].menu), row = levels[level].hot;
    if (code == VK_ESCAPE || (code == VK_LEFT && level)) return level ? close_from(level), 0 : -1;
    if (code == VK_UP || code == VK_DOWN) {
        if (row < 0 && code == VK_UP) row = 0;
        for (int i = 0; i < count; ++i) {
            row = (row + (code == VK_DOWN ? 1 : count - 1)) % count;
            if (!(kit_menu_item(levels[level].menu, (UINT)row, MF_BYPOSITION)->flags & MF_SEPARATOR)) break;
        }
        set_hot(level, row);
    } else if ((code == VK_RETURN || code == VK_RIGHT) && usable(levels[level].menu, row)) {
        if (GetSubMenu(levels[level].menu, row)) open_under(level, row, owner), depth > level + 1 ? set_hot(level + 1, 0) : (void)0;
        else if (code == VK_RETURN) return (int)kit_menu_id(levels[level].menu, row);
    }
    return 0;
}

static int track(HWND owner, bool notify)
{
    MSG message;
    HWND caught = levels[0].window;
    SetCapture(caught); /* so that a click anywhere else ends it */
    int chosen = 0;
    while (!chosen && GetCapture() == caught) {
        if (!GetMessageA(&message, NULL, 0, 0)) return PostQuitMessage((int)message.wParam), 0;
        int row = -1, level;
        switch (message.message) {
        case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_LBUTTONDBLCLK:
            if (message.hwnd != caught) break;
            GetCursorPos(&message.pt);
            level = find(message.pt, &row);
            if (level < 0) {
                if (message.message != WM_MOUSEMOVE && message.message != WM_LBUTTONUP && message.message != WM_RBUTTONUP) return 0;
                continue;
            }
            set_hot(level, row);
            if (usable(levels[level].menu, row)) {
                open_under(level, row, notify ? owner : NULL);
                bool let_go = message.message == WM_LBUTTONUP || message.message == WM_RBUTTONUP;
                if (let_go && !GetSubMenu(levels[level].menu, row)) return (int)kit_menu_id(levels[level].menu, row);
            }
            continue;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: chosen = key(message.wParam, notify ? owner : NULL); continue;
        case WM_KEYUP: case WM_CHAR: continue;
        default: break;
        }
        DispatchMessageA(&message);
    }
    return chosen;
}

BOOL WINAPI TrackPopupMenuEx(HMENU menu, UINT flags, int x, int y, HWND owner, const TPMPARAMS *params)
{
    (void)params;
    bool notify = !(flags & TPM_NONOTIFY);
    if (depth || !IsWindow(owner) || GetMenuItemCount(menu) < 0) return FALSE;
    if (notify) SendMessageA(owner, WM_ENTERMENULOOP, TRUE, 0), SendMessageA(owner, WM_INITMENU, (WPARAM)menu, 0);
    SIZE size = kit_menu_size(menu);
    if (flags & (TPM_CENTERALIGN | TPM_RIGHTALIGN)) x -= flags & TPM_RIGHTALIGN ? size.cx : size.cx / 2;
    if (flags & (TPM_VCENTERALIGN | TPM_BOTTOMALIGN)) y -= flags & TPM_BOTTOMALIGN ? size.cy : size.cy / 2;
    int chosen = open_level(menu, x, y, notify ? owner : NULL, 0) ? track(owner, notify) : -2;
    bool opened = chosen != -2;
    if (depth && GetCapture() == levels[0].window) ReleaseCapture();
    close_from(0);
    kit_window_changed();
    chosen = max(chosen, 0);
    if (notify) SendMessageA(owner, WM_EXITMENULOOP, TRUE, 0);
    if (flags & TPM_RETURNCMD) return chosen;
    if (chosen) PostMessageA(owner, WM_COMMAND, (WPARAM)chosen, 0);
    return opened;
}

BOOL WINAPI TrackPopupMenu(HMENU menu, UINT flags, int x, int y, int reserved, HWND owner, const RECT *rect)
{
    (void)reserved, (void)rect;
    return TrackPopupMenuEx(menu, flags, x, y, owner, NULL);
}
