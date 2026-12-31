/* Menus on the screen: those that open at a place of the program's choice, and those of the bar. Each is a small window of its own, above
 * the rest; the program waits meanwhile. */
#include "window.h"
#include "menu.h"

#include <string.h>

enum { DEEPEST = 8, LEAVE = -1 };

typedef struct Level { HMENU menu; HWND window; int hot; } Level;
static Level levels[DEEPEST];
static int depth; /* menus on the screen; 0 when none is */
static struct { HWND owner; HMENU bar; int item; bool notify, leave; } now = {.item = -1}; /* the menu bar, when it is that which is used, and its item */

int kit_menu_dropped(void) { return now.item; }
static bool in_use(void) { return depth || now.item >= 0; }

bool kit_menu_shows(HMENU menu)
{
    for (int i = 0; i < depth; ++i) if (levels[i].menu == menu) return true;
    return now.item >= 0 && menu == now.bar;
}

bool kit_menu_place(HMENU menu, int row, RECT *out)
{
    for (int i = 0; i < depth; ++i) {
        if (levels[i].menu != menu || !window_of(levels[i].window)) continue;
        RECT place = window_of(levels[i].window)->place;
        *out = kit_menu_row(menu, row);
        return OffsetRect(out, place.left, place.top) != 0;
    }
    return false;
}

/* The loop below ends and takes the menus away. */
bool kit_menu_close(void)
{
    if (!in_use()) return false;
    now.leave = true;
    PostMessageA(now.owner, WM_NULL, 0, 0);
    return true;
}

static int level_of(HWND window)
{
    for (int i = depth - 1; i >= 0; --i) if (levels[i].window == window) return i;
    return -1;
}

static LRESULT CALLBACK popup_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    int level = level_of(hwnd);
    PAINTSTRUCT area;
    if (message != WM_PAINT || level < 0) return DefWindowProcA(hwnd, message, wparam, lparam);
    HDC dc = BeginPaint(hwnd, &area);
    kit_menu_paint(dc, levels[level].menu, levels[level].hot, now.owner);
    EndPaint(hwnd, &area);
    return 0;
}

static void close_from(int level) { while (depth > level) DestroyWindow(levels[--depth].window); }

/* The first line that is none that only parts the others, for the keyboard. */
static int first_row(HMENU menu)
{
    for (int i = 0; i < GetMenuItemCount(menu); ++i) if (!(kit_menu_item(menu, (UINT)i, MF_BYPOSITION)->flags & MF_SEPARATOR)) return i;
    return -1;
}

static bool open_level(HMENU menu, int x, int y, UINT position)
{
    static bool ready;
    if (!ready) ready = RegisterClassA(&(WNDCLASSA){.lpszClassName = "#32768", .lpfnWndProc = popup_proc});
    if (depth == DEEPEST || GetMenuItemCount(menu) < 0) return false;
    if (now.notify) SendMessageA(now.owner, WM_INITMENUPOPUP, (WPARAM)menu, MAKELPARAM(position, 0));
    kit_menu_measure(menu, now.owner);
    if (GetMenuItemCount(menu) < 0 || now.leave) return false;
    SIZE size = kit_menu_size(menu);
    const Window *main = kit_main_window(); /* what lies outside of it is not seen, unless the program has the whole screen */
    const bool whole = !main || kit_display_is_open();
    const int right = whole ? GetSystemMetrics(SM_CXSCREEN) : main->place.right, bottom = whole ? GetSystemMetrics(SM_CYSCREEN) : main->place.bottom;
    x = max(0, min(x, right - (int)size.cx)), y = max(0, min(y, bottom - (int)size.cy));
    HWND window = CreateWindowExA(WS_EX_NOACTIVATE, "#32768", "", WS_POPUP, x, y, size.cx, size.cy, NULL, NULL, NULL, NULL);
    if (!window) return false;
    levels[depth++] = (Level){menu, window, -1};
    ShowWindow(window, SW_SHOWNOACTIVATE);
    UpdateWindow(window);
    return true;
}

static void set_hot(int level, int row)
{
    if (level >= depth || levels[level].hot == row) return;
    levels[level].hot = row;
    InvalidateRect(levels[level].window, NULL, TRUE);
    HMENU menu = levels[level].menu;
    const MenuItem *item = row < 0 || !now.notify ? NULL : kit_menu_item(menu, (UINT)row, MF_BYPOSITION);
    if (!item) return; /* a program tells in its status bar what the line does */
    SendMessageA(now.owner, WM_MENUSELECT, MAKEWPARAM(item->sub ? (UINT)row : item->id, item->flags | MF_HILITE | (item->sub ? MF_POPUP : 0)), (LPARAM)menu);
}

static void open_under(int level, int row)
{
    HMENU sub = GetSubMenu(levels[level].menu, row);
    if (depth > level + 1 && levels[level + 1].menu == sub) return;
    close_from(level + 1);
    if (!sub) return;
    RECT place = window_of(levels[level].window)->place, line = kit_menu_row(levels[level].menu, row);
    open_level(sub, place.right - 3, place.top + line.top, (UINT)row);
}

/* Another item of the bar is the one in use, and its menu opens. */
static void drop(int item, bool by_key)
{
    const int count = GetMenuItemCount(now.bar);
    if (count <= 0) return;
    close_from(0);
    now.item = (item + count) % count;
    kit_window_changed();
    HMENU sub = GetSubMenu(now.bar, now.item);
    POINT at = {kit_menu_bar_item(now.item).left, 0};
    ClientToScreen(now.owner, &at);
    if (sub && open_level(sub, at.x, at.y, (UINT)now.item) && by_key) set_hot(0, first_row(sub));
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

/* The next line whose text has the letter after an &. */
static int with_letter(HMENU menu, WPARAM letter, int after, int *found)
{
    const int count = GetMenuItemCount(menu);
    int first = -1;
    *found = 0;
    for (int i = 1; i <= count; ++i) {
        const int row = (after + i) % count;
        const MenuItem *item = kit_menu_item(menu, (UINT)row, MF_BYPOSITION);
        const char *text = item->flags & (MF_SEPARATOR | MFT_OWNERDRAW) ? NULL : strchr(kit_menu_text(item), '&');
        while (text && text[1] == '&') text = strchr(text + 2, '&');
        if (!text || SDL_toupper((unsigned char)text[1]) != SDL_toupper((int)letter)) continue;
        if (!(*found)++) first = row;
    }
    return first;
}

/* These give the number of what the player chose; 0 to go on, LEAVE when the menu is left. */
static int choose(int level, int row, bool by_key)
{
    set_hot(level, row);
    if (level >= depth || !usable(levels[level].menu, row)) return 0;
    HMENU menu = levels[level].menu;
    if (!GetSubMenu(menu, row)) return max((int)kit_menu_id(menu, row), 0);
    open_under(level, row);
    if (by_key && depth > level + 1) set_hot(level + 1, first_row(levels[level + 1].menu));
    return 0;
}

static int choose_letter(WPARAM code)
{
    int found, level = depth - 1;
    HMENU menu = depth ? levels[level].menu : now.bar;
    const int row = with_letter(menu, code, depth ? levels[level].hot : -1, &found);
    if (found && !depth) return drop(row, true), !GetSubMenu(menu, row) && usable(menu, row) ? (int)kit_menu_id(menu, row) : 0;
    if (found > 1) return set_hot(level, row), 0;
    if (found) return choose(level, row, true);
    if (!now.notify) return 0;
    /* A program that draws its lines knows their letters. */
    const LRESULT answer = SendMessageA(now.owner, WM_MENUCHAR, MAKEWPARAM(SDL_tolower((int)code), MF_POPUP), (LPARAM)menu);
    if (HIWORD(answer) == MNC_CLOSE) return LEAVE;
    if (HIWORD(answer) == MNC_EXECUTE && depth) return choose(level, LOWORD(answer), true);
    if (HIWORD(answer) == MNC_SELECT && depth) set_hot(level, LOWORD(answer));
    return 0;
}

static int key_on_bar(WPARAM code)
{
    const int count = max(GetMenuItemCount(now.bar), 1);
    switch (code) {
    case VK_ESCAPE: return LEAVE;
    case VK_LEFT:
    case VK_RIGHT: now.item = (now.item + (code == VK_LEFT ? count - 1 : 1)) % count, kit_window_changed(); return 0;
    case VK_DOWN:
    case VK_UP:
    case VK_RETURN:
        if (GetSubMenu(now.bar, now.item)) return drop(now.item, true), 0;
        return code == VK_RETURN && usable(now.bar, now.item) ? (int)kit_menu_id(now.bar, now.item) : 0;
    default: return 0;
    }
}

static int key_in_menu(WPARAM code)
{
    const int level = depth - 1, count = GetMenuItemCount(levels[level].menu);
    int row = levels[level].hot;
    const bool opens = usable(levels[level].menu, row) && GetSubMenu(levels[level].menu, row);
    switch (code) {
    case VK_ESCAPE: return level ? close_from(level), 0 : LEAVE;
    case VK_LEFT:
        if (level) return close_from(level), 0;
        return now.item < 0 ? LEAVE : (drop(now.item - 1, true), 0);
    case VK_RIGHT:
        if (opens) return choose(level, row, true);
        if (now.item >= 0) drop(now.item + 1, true);
        return 0;
    case VK_RETURN: return choose(level, row, true);
    case VK_UP:
    case VK_DOWN:
        if (row < 0 && code == VK_UP) row = 0;
        for (int i = 0; i < count; ++i) {
            row = (row + (code == VK_DOWN ? 1 : count - 1)) % count;
            if (!(kit_menu_item(levels[level].menu, (UINT)row, MF_BYPOSITION)->flags & MF_SEPARATOR)) break;
        }
        set_hot(level, row);
        return 0;
    default: return 0;
    }
}

static int key(WPARAM code)
{
    if (code == VK_MENU || code == VK_F10) return LEAVE;
    if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9')) return choose_letter(code);
    return depth ? key_in_menu(code) : key_on_bar(code);
}

static int mouse(UINT message, POINT at)
{
    int row = -1;
    const int level = find(at, &row);
    const bool press = message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_LBUTTONDBLCLK, let_go = message == WM_LBUTTONUP || message == WM_RBUTTONUP;
    if (level >= 0) {
        set_hot(level, row);
        if (level >= depth || !usable(levels[level].menu, row)) return 0;
        open_under(level, row); /* and one of another line goes */
        return let_go && !GetSubMenu(levels[level].menu, row) ? (int)kit_menu_id(levels[level].menu, row) : 0;
    }
    if (now.item < 0) return press ? LEAVE : 0;
    ScreenToClient(now.owner, &at);
    const int over = kit_menu_bar_at(at.x, at.y + kit_menu_height());
    if (over < 0 || (over == now.item && depth)) return press ? LEAVE : 0;
    if (!press && (!depth || !GetSubMenu(now.bar, over))) return 0;
    drop(over, false);
    return !GetSubMenu(now.bar, over) && usable(now.bar, over) ? (int)kit_menu_id(now.bar, over) : 0;
}

/* Until something is chosen, which is its number, or the menu is left. */
static int track(HWND caught)
{
    MSG message;
    int chosen = 0;
    bool told_idle = false;
    SetCapture(caught); /* so that a click anywhere else ends it */
    while (!chosen && !now.leave && GetCapture() == caught) {
        if (now.notify && depth && !told_idle && !PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE)) { /* MFC writes its status bar at such a time */
            told_idle = true;
            SendMessageA(now.owner, WM_ENTERIDLE, MSGF_MENU, (LPARAM)levels[depth - 1].window);
            continue;
        }
        told_idle = false;
        if (!GetMessageA(&message, NULL, 0, 0)) {
            PostQuitMessage((int)message.wParam);
            break;
        }
        switch (message.message) {
        case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_LBUTTONDBLCLK: {
            if (message.hwnd != caught) break;
            POINT at = {(SHORT)LOWORD(message.lParam), (SHORT)HIWORD(message.lParam)};
            ClientToScreen(caught, &at);
            chosen = mouse(message.message, at);
            continue;
        }
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            chosen = key(message.wParam);
            while (PeekMessageA(&message, NULL, WM_CHAR, WM_CHAR, PM_REMOVE)) {} /* the same key once more, as text */
            continue;
        case WM_KEYUP: case WM_SYSKEYUP: case WM_CHAR: case WM_SYSCHAR: continue;
        default: break;
        }
        DispatchMessageA(&message);
    }
    if (GetCapture() == caught) ReleaseCapture();
    close_from(0);
    now.item = -1;
    kit_window_changed();
    if (now.notify && IsWindow(now.owner)) SendMessageA(now.owner, WM_MENUSELECT, MAKEWPARAM(0, 0xffff), 0);
    return max(chosen, 0);
}

void kit_menu_drop(HMENU bar, int item, char letter)
{
    HWND owner = kit_main_window() ? handle_of(kit_main_window()) : NULL;
    if (in_use() || !owner) return;
    if (item >= 0 && !GetSubMenu(bar, item)) {
        if (usable(bar, item)) PostMessageA(owner, WM_COMMAND, kit_menu_id(bar, item), 0);
        return;
    }
    now.owner = owner, now.bar = bar, now.item = max(item, 0), now.notify = true, now.leave = false;
    SendMessageA(owner, WM_ENTERMENULOOP, FALSE, 0);
    SendMessageA(owner, WM_INITMENU, (WPARAM)bar, 0);
    int chosen = 0;
    if (item >= 0) drop(item, false);
    else if (letter) chosen = choose_letter((WPARAM)letter);
    if (chosen) now.leave = true;
    kit_window_changed();
    const int later = track(owner);
    if (IsWindow(owner)) SendMessageA(owner, WM_EXITMENULOOP, FALSE, 0);
    if ((chosen = max(chosen, later))) PostMessageA(owner, WM_COMMAND, (WPARAM)chosen, 0);
}

bool kit_menu_key(HWND hwnd, WPARAM letter)
{
    HMENU bar = kit_menu_shown();
    int found;
    if (!bar || !kit_menu_height() || in_use() || !kit_main_window() || hwnd != handle_of(kit_main_window()) || !IsWindowEnabled(hwnd)) return false;
    if (letter && with_letter(bar, letter, -1, &found) < 0) return false;
    return kit_menu_drop(bar, -1, (char)letter), true;
}

BOOL WINAPI TrackPopupMenuEx(HMENU menu, UINT flags, int x, int y, HWND owner, const TPMPARAMS *params)
{
    (void)params;
    if (in_use() || !IsWindow(owner) || GetMenuItemCount(menu) < 0) return FALSE;
    const bool notify = !(flags & TPM_NONOTIFY);
    now.owner = owner, now.bar = NULL, now.notify = notify, now.leave = false;
    if (notify) SendMessageA(owner, WM_ENTERMENULOOP, TRUE, 0), SendMessageA(owner, WM_INITMENU, (WPARAM)menu, 0);
    if (flags & (TPM_CENTERALIGN | TPM_RIGHTALIGN | TPM_VCENTERALIGN | TPM_BOTTOMALIGN)) kit_menu_measure(menu, owner);
    SIZE size = kit_menu_size(menu);
    if (flags & (TPM_CENTERALIGN | TPM_RIGHTALIGN)) x -= flags & TPM_RIGHTALIGN ? size.cx : size.cx / 2;
    if (flags & (TPM_VCENTERALIGN | TPM_BOTTOMALIGN)) y -= flags & TPM_BOTTOMALIGN ? size.cy : size.cy / 2;
    const bool opened = open_level(menu, x, y, 0);
    const int chosen = opened ? track(levels[0].window) : 0;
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
