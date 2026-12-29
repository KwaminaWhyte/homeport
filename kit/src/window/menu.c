/* The menu bar of the main window and the menus that drop from it. The Mac's own menu bar is left alone:
 * the bar is part of the window, where the program's sizes leave room for it. */
#include "window.h"
#include "menu.h"

#include <stdlib.h>
#include <string.h>

#include "../platform/posix/internal.h"

enum { ROW = 17, LINE = 9, SIDE = 8, GUTTER = 20, EDGE = 2, MARK_ROOM = 20, DEEPEST = 8 };

typedef struct Item {
    char text[128];
    UINT id, flags;
    struct HMENU__ *sub;
} Item;

struct Menu { uint32_t magic; int count; Item *items; };
#define MENU_OF(handle) ((struct Menu *)(void *)(handle))
#define MENU_MAGIC 0x554e454du

static HMENU bar;
static int open_item = -1, hot = -1;
static bool tracking;

static struct Menu *menu_of(HMENU handle)
{
    struct Menu *menu = MENU_OF(handle);
    return menu && menu->magic == MENU_MAGIC ? menu : NULL;
}

/* A MENU resource: flags, a number unless the item opens another menu, and the text; MF_END marks the last. */
static HMENU read_items(const uint8_t *data, size_t size, size_t *at, int depth)
{
    struct Menu *menu = calloc(1, sizeof *menu);
    if (!menu) return NULL;
    menu->magic = MENU_MAGIC;
    for (UINT flags = 0; !(flags & MF_END);) {
        WORD word, id = 0;
        if (*at + 4 > size || depth > DEEPEST) goto broken;
        memcpy(&word, data + *at, 2), *at += 2;
        flags = word;
        if (!(flags & MF_POPUP)) memcpy(&id, data + *at, 2), *at += 2;
        size_t length = 0;
        while (*at + length * 2 + 2 <= size && (data[*at + length * 2] || data[*at + length * 2 + 1])) ++length;
        if (*at + length * 2 + 2 > size) goto broken;
        Item *grown = realloc(menu->items, (size_t)(menu->count + 1) * sizeof *grown);
        if (!grown) goto broken;
        menu->items = grown;
        Item *item = &menu->items[menu->count++];
        *item = (Item){.id = id, .flags = flags & ~(UINT)MF_END};
        WCHAR wide[sizeof item->text / 2];
        int kept = (int)min(length, sizeof wide / sizeof *wide);
        memcpy(wide, data + *at, (size_t)kept * 2);
        if (kept) rr95_wide_to_acp(wide, kept, item->text, sizeof item->text - 1);
        *at += length * 2 + 2;
        if (!id && !length && !(flags & MF_POPUP)) item->flags |= MF_SEPARATOR;
        if (flags & MF_POPUP && !(item->sub = read_items(data, size, at, depth + 1))) goto broken;
    }
    return (HMENU)(void *)menu;
broken:
    DestroyMenu((HMENU)(void *)menu);
    return NULL;
}

HMENU WINAPI LoadMenuA(HINSTANCE instance, LPCSTR name)
{
    HRSRC found = FindResourceA(instance, name, (LPCSTR)MAKEINTRESOURCEA(4));
    const uint8_t *data = found ? LockResource(LoadResource(instance, found)) : NULL;
    size_t size = found ? SizeofResource(instance, found) : 0;
    WORD head[2];
    if (!data || size < sizeof head) return NULL;
    memcpy(head, data, sizeof head);
    if (head[0]) { /* the later MENUEX form */
        SetLastError(ERROR_NOT_SUPPORTED);
        return NULL;
    }
    size_t at = sizeof head + head[1];
    return read_items(data, size, &at, 0);
}

BOOL WINAPI DestroyMenu(HMENU handle)
{
    struct Menu *menu = menu_of(handle);
    if (!menu) return FALSE;
    if (handle == bar) kit_menu_attach(NULL);
    for (int i = 0; i < menu->count; ++i) DestroyMenu(menu->items[i].sub);
    menu->magic = 0;
    free(menu->items);
    free(menu);
    return TRUE;
}

static Item *find(HMENU handle, UINT which, UINT flags)
{
    struct Menu *menu = menu_of(handle);
    if (!menu) return NULL;
    if (flags & MF_BYPOSITION) return which < (UINT)menu->count ? &menu->items[which] : NULL;
    for (int i = 0; i < menu->count; ++i) {
        Item *item = &menu->items[i];
        Item *found = item->sub ? find(item->sub, which, flags) : item->id == which && !(item->flags & MF_SEPARATOR) ? item : NULL;
        if (found) return found;
    }
    return NULL;
}

static UINT change(HMENU menu, UINT which, UINT flags, UINT mask)
{
    Item *item = find(menu, which, flags);
    if (!item) return (UINT)-1;
    UINT before = item->flags & mask;
    item->flags = (item->flags & ~mask) | (flags & mask);
    return before;
}

DWORD WINAPI CheckMenuItem(HMENU menu, UINT item, UINT flags) { return change(menu, item, flags, MF_CHECKED); }
BOOL WINAPI EnableMenuItem(HMENU menu, UINT item, UINT flags) { return (BOOL)change(menu, item, flags, MF_GRAYED | MF_DISABLED); }
UINT WINAPI GetMenuState(HMENU menu, UINT item, UINT flags) { const Item *found = find(menu, item, flags); return found ? found->flags : (UINT)-1; }
HMENU WINAPI GetSubMenu(HMENU menu, int position) { const Item *item = find(menu, (UINT)position, MF_BYPOSITION); return item ? item->sub : NULL; }
int WINAPI GetMenuItemCount(HMENU menu) { return menu_of(menu) ? menu_of(menu)->count : -1; }

/* Takes an item out, with any menu it opens. */
BOOL WINAPI DeleteMenu(HMENU menu, UINT which, UINT flags)
{
    Item *item = find(menu, which, flags);
    struct Menu *holder = menu_of(menu);
    if (!item) return FALSE;
    /* A number can belong to a menu further down. */
    while (item < holder->items || item >= holder->items + holder->count) {
        struct Menu *next = NULL;
        for (int i = 0; i < holder->count && !next; ++i) {
            if (holder->items[i].sub && find(holder->items[i].sub, which, flags) == item) next = menu_of(holder->items[i].sub);
        }
        holder = next;
    }
    kit_menu_close();
    HMENU gone = item->sub;
    int at = (int)(item - holder->items);
    memmove(item, item + 1, (size_t)(--holder->count - at) * sizeof *item);
    DestroyMenu(gone);
    return TRUE;
}

/* On screen */

BOOL WINAPI DrawMenuBar(HWND hwnd) { return IsWindow(hwnd) && (kit_window_changed(), TRUE); } /* the window below it stays as it is */

static HWND owner(void) { return kit_main_window() ? handle_of(kit_main_window()) : NULL; }

void kit_menu_attach(HMENU menu) { kit_menu_close(), bar = menu_of(menu) ? menu : NULL; }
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
    for (int i = 0; i <= which; ++i) place.left = place.right, place.right += text_width(menu_of(bar)->items[i].text) + 2 * SIDE;
    return place;
}

/* Text after a tab, such as a shortcut, is drawn in the same run. */
SIZE kit_menu_size(HMENU handle)
{
    const struct Menu *menu = menu_of(handle);
    int width = 0, height = 0;
    for (int i = 0; i < menu->count; ++i) {
        width = max(width, text_width(menu->items[i].text));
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

UINT kit_menu_id(HMENU menu, int row) { const Item *item = find(menu, (UINT)row, MF_BYPOSITION); return item ? item->id : 0; }

static struct Menu *open_menu(void) { return bar && open_item >= 0 ? menu_of(menu_of(bar)->items[open_item].sub) : NULL; }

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
    const struct Menu *menu = menu_of(handle);
    SIZE size = kit_menu_size(handle);
    RECT place = {at.x, at.y, at.x + size.cx, at.y + size.cy};
    HGDIOBJ before = SelectObject(dc, GetCurrentObject(own_dc(), OBJ_FONT));
    SetBkMode(dc, TRANSPARENT);
    kit_fill(dc, place.left, place.top, place.right, place.bottom, RGB(64, 64, 64));
    kit_fill(dc, place.left, place.top, place.right - 1, place.bottom - 1, RGB(255, 255, 255));
    kit_fill(dc, place.left + 1, place.top + 1, place.right - 1, place.bottom - 1, face);
    int top = place.top + EDGE;
    for (int i = 0; i < menu->count; ++i) {
        const Item *item = &menu->items[i];
        if (item->flags & MF_SEPARATOR) {
            kit_fill(dc, place.left + EDGE + 1, top + LINE / 2, place.right - EDGE - 1, top + LINE / 2 + 1, RGB(128, 128, 128));
            top += LINE;
            continue;
        }
        RECT row = {place.left + EDGE, top, place.right - EDGE, top + ROW};
        const COLORREF ink = i == chosen ? RGB(255, 255, 255) : RGB(0, 0, 0);
        draw_text(dc, item->text, row, i == chosen, item->flags & (MF_GRAYED | MF_DISABLED), DT_LEFT);
        if (item->flags & MF_CHECKED) draw_check(dc, row.left + 6, top + ROW / 2 + 1, ink);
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
    for (int i = 0; i < menu_of(bar)->count; ++i) {
        const Item *item = &menu_of(bar)->items[i];
        draw_text(dc, item->text, bar_place(i), i == open_item, item->flags & (MF_GRAYED | MF_DISABLED), DT_CENTER);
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
    SendMessageA(top, WM_INITMENUPOPUP, (WPARAM)menu_of(bar)->items[item].sub, MAKELPARAM(item, 0));
    kit_window_changed();
}

RECT kit_menu_row(HMENU handle, int row)
{
    const struct Menu *menu = menu_of(handle);
    int top = EDGE;
    for (int i = 0; i < row && i < menu->count; ++i) top += menu->items[i].flags & MF_SEPARATOR ? LINE : ROW;
    return (RECT){EDGE, top, kit_menu_size(handle).cx - EDGE, top + ROW};
}

int kit_menu_row_at(HMENU handle, int x, int y)
{
    const struct Menu *menu = menu_of(handle);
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

static void choose(const Item *item)
{
    if (item->flags & (MF_GRAYED | MF_DISABLED) || item->sub) return;
    UINT id = item->id;
    kit_menu_close();
    PostMessageA(owner(), WM_COMMAND, id, 0);
}

bool kit_menu_mouse(UINT message, int x, int y)
{
    HWND top = owner();
    if (!bar || !IsWindowEnabled(top) || (open_item < 0 && y >= kit_menu_height())) return false;
    int over = -1;
    for (int i = 0; y < kit_menu_height() && i < menu_of(bar)->count; ++i) {
        RECT place = bar_place(i);
        if (x >= place.left && x < place.right) over = i;
    }
    const struct Menu *menu = open_menu();
    int row = menu && over < 0 ? item_at(menu, x, y) : -1;
    if (message == WM_LBUTTONDOWN) {
        if (over >= 0 && over != open_item) {
            const Item *item = &menu_of(bar)->items[over];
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
        if (over >= 0 && over != open_item && menu_of(bar)->items[over].sub) open_at(over);
        else if (row != hot) hot = row, kit_window_changed();
    }
    return true;
}
