/* The menu bar of the main window and the menus that drop from it. The Mac's own menu bar is left alone:
 * the bar is part of the window, where the program's sizes leave room for it. */
#include "window.h"
#include "menu.h"

#include <string.h>

enum { ROW = 17, LINE = 9, SIDE = 8, GUTTER = 20, EDGE = 2, MARK_ROOM = 20 };

static HMENU bar;
static int open_item = -1, hot = -1;
static bool tracking;

/* On screen */

BOOL WINAPI DrawMenuBar(HWND hwnd) { return IsWindow(hwnd) && (kit_window_changed(), TRUE); } /* the window below it stays as it is */

static HWND owner(void) { return kit_main_window() ? handle_of(kit_main_window()) : NULL; }

HMENU kit_menu_shown(void) { return bar; }
void kit_menu_attach(HMENU menu) { kit_menu_close(), bar = kit_menu_of(menu) ? menu : NULL; }
int kit_menu_height(void) { return bar && !kit_display_is_open() ? GetSystemMetrics(SM_CYMENU) : 0; }
bool kit_menu_is_open(void) { return open_item >= 0; }

/* The font Windows uses for menus, at its usual 8 points. The kit's own face is wider than that font at this
 * size; an average width of 6 brings the letters to the same widths. */
static HDC own_dc(void)
{
    static HDC dc;
    static const LOGFONTA font = {.lfHeight = -11, .lfWidth = 6, .lfWeight = FW_NORMAL, .lfFaceName = "MS Shell Dlg"};
    if (!dc && (dc = kit_own_dc())) SelectObject(dc, kit_own_font(&font)), SetBkMode(dc, TRANSPARENT);
    return dc;
}

static int text_width(const char *text)
{
    RECT area = {0, 0, 0, 0};
    DrawTextA(own_dc(), text, -1, &area, DT_SINGLELINE | DT_CALCRECT);
    return area.right;
}

static RECT bar_place(int which)
{
    RECT place = {0, 0, 0, kit_menu_height() - 1};
    for (int i = 0; i <= which; ++i) place.left = place.right, place.right += text_width(kit_menu_text(&kit_menu_of(bar)->items[i])) + 2 * SIDE;
    return place;
}

/* Text after a tab, such as a shortcut, is drawn in the same run. */
SIZE kit_menu_size(HMENU handle)
{
    const struct Menu *menu = kit_menu_of(handle);
    int width = 0, height = 0;
    for (int i = 0; i < menu->count; ++i) {
        width = max(width, text_width(kit_menu_text(&menu->items[i])));
        height += menu->items[i].flags & MF_SEPARATOR ? LINE : ROW;
    }
    return (SIZE){width + GUTTER + MARK_ROOM + 2 * EDGE, height + 2 * EDGE};
}

static RECT menu_place(const struct Menu *menu)
{
    RECT place = bar_place(open_item);
    SIZE size = kit_menu_size((HMENU)(uintptr_t)menu);
    return (RECT){place.left, place.bottom, place.left + size.cx, place.bottom + size.cy};
}

UINT kit_menu_id(HMENU menu, int row) { const MenuItem *item = kit_menu_item(menu, (UINT)row, MF_BYPOSITION); return item ? item->id : 0; }

static struct Menu *open_menu(void) { return bar && open_item >= 0 ? kit_menu_of(kit_menu_of(bar)->items[open_item].sub) : NULL; }

static void draw_text(HDC dc, const char *text, RECT area, bool selected, bool gray, UINT format)
{
    if (selected) kit_fill(dc, area.left, area.top, area.right, area.bottom, RGB(0, 0, 128));
    if (format & DT_LEFT || !(format & DT_CENTER)) area.left += GUTTER;
    SetTextColor(dc, gray ? RGB(128, 128, 128) : selected ? RGB(255, 255, 255) : RGB(0, 0, 0));
    DrawTextA(dc, text, -1, &area, format | DT_VCENTER | DT_SINGLELINE);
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

void kit_menu_paint(HDC dc, HMENU handle, POINT at, int chosen)
{
    const COLORREF face = GetSysColor(COLOR_BTNFACE);
    const struct Menu *menu = kit_menu_of(handle);
    SIZE size = kit_menu_size(handle);
    RECT place = {at.x, at.y, at.x + size.cx, at.y + size.cy};
    HGDIOBJ before = SelectObject(dc, GetCurrentObject(own_dc(), OBJ_FONT));
    SetBkMode(dc, TRANSPARENT);
    kit_fill(dc, place.left, place.top, place.right, place.bottom, RGB(64, 64, 64));
    kit_fill(dc, place.left, place.top, place.right - 1, place.bottom - 1, RGB(255, 255, 255));
    kit_fill(dc, place.left + 1, place.top + 1, place.right - 1, place.bottom - 1, face);
    int top = place.top + EDGE;
    for (int i = 0; i < menu->count; ++i) {
        const MenuItem *item = &menu->items[i];
        if (item->flags & MF_SEPARATOR) {
            kit_fill(dc, place.left + EDGE + 1, top + LINE / 2, place.right - EDGE - 1, top + LINE / 2 + 1, RGB(128, 128, 128));
            top += LINE;
            continue;
        }
        RECT row = {place.left + EDGE, top, place.right - EDGE, top + ROW};
        const COLORREF ink = i == chosen ? RGB(255, 255, 255) : RGB(0, 0, 0);
        draw_text(dc, kit_menu_text(item), row, i == chosen, item->flags & (MF_GRAYED | MF_DISABLED), DT_LEFT);
        if (item->flags & MF_CHECKED && item->flags & MFT_RADIOCHECK) kit_fill(dc, row.left + 7, top + ROW / 2 - 2, row.left + 12, top + ROW / 2 + 3, ink);
        else if (item->flags & MF_CHECKED) draw_check(dc, row.left + 6, top + ROW / 2 + 1, ink);
        if (item->sub) draw_arrow(dc, row.right - 9, top + ROW / 2, ink);
        top += ROW;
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
        draw_text(dc, kit_menu_text(item), bar_place(i), i == open_item, item->flags & (MF_GRAYED | MF_DISABLED), DT_CENTER);
    }
    copy(picture, bitmap, all);
    const struct Menu *menu = open_menu();
    if (menu) {
        RECT place = menu_place(menu);
        kit_menu_paint(dc, (HMENU)(uintptr_t)menu, (POINT){place.left, place.top}, hot);
        copy(picture, bitmap, place);
    }
}

bool kit_menu_close(void)
{
    if (open_item < 0) return false;
    open_item = hot = -1;
    tracking = false;
    kit_window_changed();
    PostMessageA(owner(), WM_NULL, 0, 0); /* wakes the loop below */
    return true;
}

static void open_at(int item)
{
    HWND top = owner();
    open_item = item, hot = -1;
    SendMessageA(top, WM_INITMENUPOPUP, (WPARAM)kit_menu_of(bar)->items[item].sub, MAKELPARAM(item, 0));
    kit_window_changed();
}

RECT kit_menu_row(HMENU handle, int row)
{
    const struct Menu *menu = kit_menu_of(handle);
    int top = EDGE;
    for (int i = 0; i < row && i < menu->count; ++i) top += menu->items[i].flags & MF_SEPARATOR ? LINE : ROW;
    return (RECT){EDGE, top, kit_menu_size(handle).cx - EDGE, top + ROW};
}

int kit_menu_row_at(HMENU handle, int x, int y)
{
    const struct Menu *menu = kit_menu_of(handle);
    if (x < EDGE || x >= kit_menu_size(handle).cx - EDGE) return -1;
    for (int i = 0, top = EDGE; i < menu->count; ++i) {
        int height = menu->items[i].flags & MF_SEPARATOR ? LINE : ROW;
        if (y >= top && y < top + height) return menu->items[i].flags & MF_SEPARATOR ? -1 : i;
        top += height;
    }
    return -1;
}

static int item_at(const struct Menu *menu, int x, int y)
{
    RECT place = menu_place(menu);
    return kit_menu_row_at((HMENU)(uintptr_t)menu, x - place.left, y - place.top);
}

static void choose(const MenuItem *item)
{
    if (item->flags & (MF_GRAYED | MF_DISABLED) || item->sub) return;
    UINT id = item->id;
    kit_menu_close();
    PostMessageA(owner(), WM_COMMAND, id, 0);
}

/* On the screen, as Windows gives it. A menu that is not open has no place, and one that belongs to another window neither. */
BOOL WINAPI GetMenuItemRect(HWND hwnd, HMENU menu, UINT which, LPRECT out)
{
    const struct Menu *of = kit_menu_of(menu), *shown = open_menu();
    HWND top = owner();
    if (!of || !out || (hwnd && hwnd != top) || which >= (UINT)of->count) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    RECT place;
    if (menu == bar && kit_menu_height()) place = bar_place((int)which);
    else if (of == shown) {
        place = menu_place(of);
        place.left += EDGE, place.right -= EDGE, place.top += EDGE;
        for (UINT i = 0; i < which; ++i) place.top += of->items[i].flags & MF_SEPARATOR ? LINE : ROW;
        place.bottom = place.top + (of->items[which].flags & MF_SEPARATOR ? LINE : ROW);
    } else return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    POINT at = {0, -kit_menu_height()}; /* the window's own drawing begins below its bar */
    ClientToScreen(top, &at);
    OffsetRect(&place, at.x, at.y);
    return *out = place, TRUE;
}

bool kit_menu_mouse(UINT message, int x, int y)
{
    HWND top = owner();
    if (!bar || !IsWindowEnabled(top) || (open_item < 0 && y >= kit_menu_height())) return false;
    int over = -1;
    for (int i = 0; y < kit_menu_height() && i < kit_menu_of(bar)->count; ++i) {
        RECT place = bar_place(i);
        if (x >= place.left && x < place.right) over = i;
    }
    const struct Menu *menu = open_menu();
    int row = menu && over < 0 ? item_at(menu, x, y) : -1;
    if (message == WM_LBUTTONDOWN) {
        if (over >= 0 && over != open_item) {
            const MenuItem *item = &kit_menu_of(bar)->items[over];
            if (!item->sub) choose(item);
            else if (tracking) open_at(over);
            else {
                /* The program waits while its menu is open. */
                tracking = true;
                SendMessageA(top, WM_ENTERMENULOOP, FALSE, 0);
                SendMessageA(top, WM_INITMENU, (WPARAM)bar, 0);
                open_at(over);
                kit_run_while(&tracking);
                kit_menu_close();
                SendMessageA(top, WM_EXITMENULOOP, FALSE, 0);
            }
        } else if (row < 0) kit_menu_close();
    } else if (message == WM_LBUTTONUP) {
        if (row >= 0) choose(&menu->items[row]);
    } else if (message == WM_MOUSEMOVE && open_item >= 0) {
        if (over >= 0 && over != open_item && kit_menu_of(bar)->items[over].sub) open_at(over);
        else if (row != hot) hot = row, kit_window_changed();
    }
    return true;
}
