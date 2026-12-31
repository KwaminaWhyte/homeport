/* The menu bar of the main window, and how the items of every menu look. The Mac's own menu bar is left alone:
 * the bar is part of the window, where the program's sizes leave room for it. popup_menu.c opens the menus. */
#include "window.h"
#include "menu.h"

#include <string.h>

enum { ROW = 17, LINE = 9, SIDE = 8, GUTTER = 20, EDGE = 2, MARK_ROOM = 20, BETWEEN = 16 };

static HMENU bar;

/* On screen */

BOOL WINAPI DrawMenuBar(HWND hwnd) { return IsWindow(hwnd) && (kit_window_changed(), TRUE); } /* the window below it stays as it is */

static HWND owner(void) { return kit_main_window() ? handle_of(kit_main_window()) : NULL; }

HMENU kit_menu_shown(void) { return bar; }
void kit_menu_attach(HMENU menu) { if (menu != bar) kit_menu_close(); bar = kit_menu_of(menu) ? menu : NULL; }
int kit_menu_height(void) { return bar && !kit_display_is_open() ? GetSystemMetrics(SM_CYMENU) : 0; }

/* The font Windows uses for menus, at its usual 8 points. The kit's own face is wider than that font at this
 * size; an average width of 6 brings the letters to the same widths. */
static HDC own_dc(void)
{
    static HDC dc;
    static const LOGFONTA font = {.lfHeight = -11, .lfWidth = 6, .lfWeight = FW_NORMAL, .lfFaceName = "MS Shell Dlg"};
    if (!dc && (dc = kit_own_dc())) SelectObject(dc, kit_own_font(&font)), SetBkMode(dc, TRANSPARENT);
    return dc;
}

/* What stands after a tab is the shortcut, which has a column of its own. */
static int label_length(const char *text) { return (int)strcspn(text, "\t"); }
static const char *shortcut_of(const char *text) { return text[label_length(text)] ? text + label_length(text) + 1 : ""; }

static int text_width(const char *text, int length)
{
    RECT area = {0, 0, 0, 0};
    if (length) DrawTextA(own_dc(), text, length, &area, DT_SINGLELINE | DT_CALCRECT);
    return area.right;
}

RECT kit_menu_bar_item(int which)
{
    RECT place = {0, 0, 0, kit_menu_height() - 1};
    for (int i = 0; i <= which; ++i) place.left = place.right, place.right += text_width(kit_menu_text(&kit_menu_of(bar)->items[i]), -1) + 2 * SIDE;
    return place;
}

int kit_menu_bar_at(int x, int y)
{
    for (int i = 0; bar && y >= 0 && y < kit_menu_height() && i < kit_menu_of(bar)->count; ++i) {
        RECT place = kit_menu_bar_item(i);
        if (x >= place.left && x < place.right) return i;
    }
    return -1;
}

static int height_of_item(const MenuItem *item) { return item->own.cy ? item->own.cy : item->flags & MF_SEPARATOR ? LINE : ROW; }

void kit_menu_measure(HMENU handle, HWND owner)
{
    for (int i = 0; i < GetMenuItemCount(handle); ++i) { /* the program may change its menu meanwhile */
        const MenuItem *item = &kit_menu_of(handle)->items[i];
        MEASUREITEMSTRUCT size = {.CtlType = ODT_MENU, .itemID = item->id, .itemHeight = ROW, .itemData = item->data};
        BITMAP about = {0};
        if (item->flags & MFT_OWNERDRAW) SendMessageA(owner, WM_MEASUREITEM, 0, (LPARAM)&size);
        else if (item->flags & MFT_BITMAP && GetObjectA(item->bitmap, sizeof about, &about)) size.itemWidth = (UINT)about.bmWidth, size.itemHeight = (UINT)max(about.bmHeight + 2, ROW);
        else size.itemHeight = 0;
        MenuItem *now = kit_menu_item(handle, (UINT)i, MF_BYPOSITION);
        if (now) now->own = (SIZE){(LONG)min(size.itemWidth, 4096u), (LONG)min(size.itemHeight, 4096u)};
    }
}

/* Where the column of the shortcuts begins, inside the menu: 0 when there are none. */
static int columns(const struct Menu *menu, int *width)
{
    int labels = 0, shortcuts = 0;
    for (int i = 0; menu && i < menu->count; ++i) {
        const MenuItem *item = &menu->items[i];
        const char *text = kit_menu_text(item);
        labels = max(labels, item->own.cy ? item->own.cx : text_width(text, label_length(text)));
        shortcuts = max(shortcuts, item->own.cy ? 0 : text_width(shortcut_of(text), -1 + !*shortcut_of(text)));
    }
    *width = labels + (shortcuts ? BETWEEN + shortcuts : 0);
    return shortcuts ? labels + BETWEEN : 0;
}

SIZE kit_menu_size(HMENU handle)
{
    const struct Menu *menu = kit_menu_of(handle);
    int width = 0, height = 0;
    for (int i = 0; menu && i < menu->count; ++i) height += height_of_item(&menu->items[i]);
    columns(menu, &width);
    return (SIZE){width + GUTTER + MARK_ROOM + 2 * EDGE, height + 2 * EDGE};
}

UINT kit_menu_id(HMENU menu, int row) { const MenuItem *item = kit_menu_item(menu, (UINT)row, MF_BYPOSITION); return item ? item->id : 0; }

/* The shortcut stands so far from the text, 0 for none. */
static void draw_text(HDC dc, const char *text, RECT area, bool selected, bool gray, UINT format, int column)
{
    if (selected) kit_fill(dc, area.left, area.top, area.right, area.bottom, RGB(0, 0, 128));
    if (format & DT_LEFT || !(format & DT_CENTER)) area.left += GUTTER;
    SetTextColor(dc, gray ? RGB(128, 128, 128) : selected ? RGB(255, 255, 255) : RGB(0, 0, 0));
    DrawTextA(dc, text, column ? label_length(text) : -1, &area, format | DT_VCENTER | DT_SINGLELINE);
    area.left += column;
    if (column && *shortcut_of(text)) DrawTextA(dc, shortcut_of(text), -1, &area, format | DT_VCENTER | DT_SINGLELINE);
}

static void draw_check(HDC dc, int left, int middle, COLORREF color)
{
    for (int i = 0; i < 7; ++i) {
        int y = middle + (i < 3 ? i : 4 - i);
        kit_fill(dc, left + i, y - 1, left + i + 1, y + 2, color);
    }
}

/* The mark of a row that opens another menu. */
static void draw_arrow(HDC dc, int left, int middle, COLORREF color)
{
    for (int i = 0; i < 4; ++i) kit_fill(dc, left + i, middle - 3 + i, left + i + 1, middle + 4 - i, color);
}

/* The program's own drawing, in the DC as it was given: what it selects does not reach the next item. */
static void let_draw(HDC dc, HMENU handle, int which, RECT place, bool chosen, HWND owner)
{
    const MenuItem *item = &kit_menu_of(handle)->items[which];
    const UINT flags = item->flags;
    const DRAWITEMSTRUCT all = {.CtlType = ODT_MENU, .itemID = item->id, .itemAction = ODA_DRAWENTIRE,
        .itemState = (chosen ? ODS_SELECTED : 0) | (flags & MF_GRAYED ? ODS_GRAYED : 0) | (flags & MF_DISABLED ? ODS_DISABLED : 0) |
                     (flags & MF_CHECKED ? ODS_CHECKED : 0) | (flags & MFS_DEFAULT ? ODS_DEFAULT : 0),
        .hwndItem = (HWND)(void *)handle, .hDC = dc, .rcItem = place, .itemData = item->data};
    const int saved = SaveDC(dc);
    SendMessageA(owner, WM_DRAWITEM, 0, (LPARAM)&all);
    RestoreDC(dc, saved);
}

static void draw_bitmap(HDC dc, const MenuItem *item, RECT row, bool chosen)
{
    HDC from = CreateCompatibleDC(dc);
    HGDIOBJ before = SelectObject(from, item->bitmap);
    if (chosen) kit_fill(dc, row.left, row.top, row.right, row.bottom, RGB(0, 0, 128));
    if (before) BitBlt(dc, row.left + GUTTER, row.top + 1, item->own.cx, item->own.cy - 2, from, 0, 0, SRCCOPY), SelectObject(from, before);
    DeleteDC(from);
}

/* Into a window of the menu's size. */
void kit_menu_paint(HDC dc, HMENU handle, int chosen, HWND owner)
{
    const COLORREF face = GetSysColor(COLOR_BTNFACE);
    SIZE size = kit_menu_size(handle);
    int width;
    const int column = columns(kit_menu_of(handle), &width);
    HGDIOBJ before = SelectObject(dc, GetCurrentObject(own_dc(), OBJ_FONT));
    SetBkMode(dc, TRANSPARENT);
    kit_fill(dc, 0, 0, size.cx, size.cy, RGB(64, 64, 64));
    kit_fill(dc, 0, 0, size.cx - 1, size.cy - 1, RGB(255, 255, 255));
    kit_fill(dc, 1, 1, size.cx - 1, size.cy - 1, face);
    for (int i = 0; i < GetMenuItemCount(handle); ++i) {
        const MenuItem *item = &kit_menu_of(handle)->items[i];
        const RECT row = kit_menu_row(handle, i);
        const int middle = (row.top + row.bottom) / 2;
        if (item->flags & MFT_OWNERDRAW) {
            let_draw(dc, handle, i, row, i == chosen, owner);
            continue;
        }
        if (item->flags & MF_SEPARATOR) {
            kit_fill(dc, row.left + 1, row.top + LINE / 2, row.right - 1, row.top + LINE / 2 + 1, RGB(128, 128, 128));
            continue;
        }
        const COLORREF ink = i == chosen ? RGB(255, 255, 255) : RGB(0, 0, 0);
        if (item->own.cy) draw_bitmap(dc, item, row, i == chosen);
        else draw_text(dc, kit_menu_text(item), row, i == chosen, item->flags & (MF_GRAYED | MF_DISABLED), DT_LEFT, column);
        if (item->flags & MF_CHECKED && item->flags & MFT_RADIOCHECK) kit_fill(dc, row.left + 7, middle - 2, row.left + 12, middle + 3, ink);
        else if (item->flags & MF_CHECKED) draw_check(dc, row.left + 6, middle + 1, ink);
        if (item->sub) draw_arrow(dc, row.right - 9, middle, ink);
    }
    SelectObject(dc, before);
}

static void copy(SDL_Surface *picture, HBITMAP bitmap, RECT part)
{
    uint32_t *pixels;
    int width, height, stride;
    if (!kit_bitmap_pixels(bitmap, &pixels, &width, &height, &stride)) return;
    part.right = min(part.right, width), part.bottom = min(part.bottom, height);
    for (int y = part.top; y < part.bottom && part.left < part.right; ++y)
        memcpy((uint32_t *)((uint8_t *)picture->pixels + y * picture->pitch) + part.left, pixels + y * stride + part.left, (size_t)(part.right - part.left) * 4);
}

void kit_menu_draw(SDL_Surface *picture)
{
    static HBITMAP bitmap;
    static int width, height;
    HDC dc = own_dc();
    if (!dc) return;
    if (!bitmap || width != picture->w || height != picture->h) {
        HBITMAP before = bitmap;
        if (!(bitmap = kit_own_bitmap(width = picture->w, height = picture->h))) return;
        SelectObject(dc, bitmap);
        if (before) DeleteObject(before);
    }
    RECT all = {0, 0, width, kit_menu_height()};
    kit_fill(dc, 0, 0, width, all.bottom, GetSysColor(COLOR_BTNFACE));
    for (int i = 0; i < kit_menu_of(bar)->count; ++i) {
        const MenuItem *item = &kit_menu_of(bar)->items[i];
        draw_text(dc, kit_menu_text(item), kit_menu_bar_item(i), i == kit_menu_dropped(), item->flags & (MF_GRAYED | MF_DISABLED), DT_CENTER, 0);
    }
    copy(picture, bitmap, all);
}

RECT kit_menu_row(HMENU handle, int row)
{
    const struct Menu *menu = kit_menu_of(handle);
    int top = EDGE;
    for (int i = 0; menu && i < row && i < menu->count; ++i) top += height_of_item(&menu->items[i]);
    return (RECT){EDGE, top, kit_menu_size(handle).cx - EDGE, top + (menu && row < menu->count ? height_of_item(&menu->items[row]) : 0)};
}

int kit_menu_row_at(HMENU handle, int x, int y)
{
    const struct Menu *menu = kit_menu_of(handle);
    if (x < EDGE || x >= kit_menu_size(handle).cx - EDGE) return -1;
    for (int i = 0, top = EDGE; menu && i < menu->count; ++i) {
        int height = height_of_item(&menu->items[i]);
        if (y >= top && y < top + height) return menu->items[i].flags & MF_SEPARATOR ? -1 : i;
        top += height;
    }
    return -1;
}

/* On the screen, as Windows gives it. A menu that is not open has no place, and one that belongs to another window neither. */
BOOL WINAPI GetMenuItemRect(HWND hwnd, HMENU menu, UINT which, LPRECT out)
{
    HWND top = owner();
    if (!kit_menu_of(menu) || !out || (hwnd && hwnd != top) || which >= (UINT)GetMenuItemCount(menu)) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    if (menu != bar || !kit_menu_height()) return kit_menu_place(menu, (int)which, out) || (SetLastError(ERROR_INVALID_PARAMETER), FALSE);
    POINT at = {0, -kit_menu_height()}; /* the window's own drawing begins below its bar */
    ClientToScreen(top, &at);
    *out = kit_menu_bar_item((int)which);
    return OffsetRect(out, at.x, at.y);
}

bool kit_menu_mouse(UINT message, int x, int y)
{
    if (!bar || !IsWindowEnabled(owner()) || y >= kit_menu_height()) return false;
    const int over = kit_menu_bar_at(x, y);
    if (message == WM_LBUTTONDOWN && over >= 0) kit_menu_drop(bar, over, 0);
    return true;
}
