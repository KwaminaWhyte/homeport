/* Menus and their items: from resources and as a program builds them. */
#include "window.h"
#include "menu.h"
#include "../platform/posix/internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { DEEPEST = 16, STATES = MFS_GRAYED | MFS_CHECKED | MFS_HILITE | MFS_DEFAULT,
       TYPES = MFT_BITMAP | MFT_MENUBARBREAK | MFT_MENUBREAK | MFT_OWNERDRAW | MFT_RADIOCHECK | MFT_SEPARATOR };
static struct Menu *menus;

struct Menu *kit_menu_of(HMENU handle)
{
    struct Menu *menu = menus; /* a handle may be of a menu that is gone, or a child window's number */
    while (menu && (HMENU)(void *)menu != handle) menu = menu->next;
    return menu;
}

const char *kit_menu_text(const MenuItem *item) { return item->text ? item->text : ""; }

HMENU WINAPI CreateMenu(void)
{
    struct Menu *menu = calloc(1, sizeof *menu);
    if (menu) menu->next = menus, menus = menu;
    return (HMENU)(void *)menu;
}
HMENU WINAPI CreatePopupMenu(void) { return CreateMenu(); }
BOOL WINAPI IsMenu(HMENU menu) { return kit_menu_of(menu) != NULL; }

BOOL WINAPI DestroyMenu(HMENU handle)
{
    struct Menu *menu = kit_menu_of(handle);
    if (!menu) return SetLastError(ERROR_INVALID_MENU_HANDLE), FALSE;
    if (kit_menu_shows(handle)) kit_menu_close();
    if (handle == kit_menu_shown()) kit_menu_attach(NULL);
    struct Menu **at = &menus;
    while (*at != menu) at = &(*at)->next;
    *at = menu->next;
    for (int i = 0; i < menu->count; ++i) free(menu->items[i].text), kit_menu_of(menu->items[i].sub) ? DestroyMenu(menu->items[i].sub) : 0;
    free(menu->items);
    free(menu);
    return TRUE;
}

/* Items by number are looked for in the menus below too. The one that holds the item comes back, with its place. */
static struct Menu *holder_of(HMENU handle, UINT which, bool by_position, int *place)
{
    struct Menu *menu = kit_menu_of(handle), *found = NULL;
    if (!menu) return SetLastError(ERROR_INVALID_MENU_HANDLE), NULL;
    if (by_position) return which < (UINT)menu->count ? *place = (int)which, menu : NULL;
    for (int i = 0; i < menu->count && !found; ++i) {
        const MenuItem *item = &menu->items[i];
        if (item->id == which && !(item->flags & MF_SEPARATOR) && !item->sub) return *place = i, menu;
        if (item->sub) found = holder_of(item->sub, which, false, place);
        if (!found && item->sub && item->id == which && which) return *place = i, menu;
    }
    return found;
}

MenuItem *kit_menu_item(HMENU menu, UINT which, UINT flags)
{
    int place;
    struct Menu *holder = holder_of(menu, which, (flags & MF_BYPOSITION) != 0, &place);
    if (!holder && kit_menu_of(menu)) SetLastError(ERROR_MENU_ITEM_NOT_FOUND);
    return holder ? &holder->items[place] : NULL;
}

/* A new item before another one, or at the end. */
static MenuItem *make_room(HMENU handle, UINT before, bool by_position)
{
    int place;
    struct Menu *menu = kit_menu_of(handle), *holder = holder_of(handle, before, by_position, &place);
    if (!menu) return NULL;
    if (!holder) holder = menu, place = menu->count;
    MenuItem *grown = realloc(holder->items, (size_t)(holder->count + 1) * sizeof *grown);
    if (!grown) return NULL;
    if (kit_menu_shows((HMENU)(void *)holder)) kit_menu_close();
    holder->items = grown;
    memmove(grown + place + 1, grown + place, (size_t)(holder->count++ - place) * sizeof *grown);
    grown[place] = (MenuItem){0};
    kit_window_changed();
    return &grown[place];
}

static void set_text(MenuItem *item, const char *text)
{
    free(item->text);
    item->text = text ? strdup(text) : NULL;
}

/* A MENU resource: flags, a number unless the item opens another menu, and the text; MF_END marks the last. */
typedef struct Reader { const uint8_t *data; size_t size, at; bool failed; } Reader;

static DWORD number(Reader *in, size_t bytes)
{
    DWORD value = 0;
    if (in->failed || in->size - in->at < bytes) return in->failed = true, 0;
    memcpy(&value, in->data + in->at, bytes);
    in->at += bytes;
    return value;
}

static void read_text(Reader *in, MenuItem *item)
{
    WCHAR wide[256];
    char text[sizeof wide];
    int length = 0;
    for (DWORD unit = number(in, 2); unit && !in->failed; unit = number(in, 2)) {
        if (length < (int)SDL_arraysize(wide)) wide[length++] = (WCHAR)unit;
    }
    int made = length ? rr95_wide_to_acp(wide, length, text, sizeof text - 1) : 0;
    text[max(made, 0)] = 0;
    set_text(item, text);
}

static MenuItem *add(HMENU menu) { return make_room(menu, (UINT)-1, true); }

static HMENU read_items(Reader *in, int depth)
{
    HMENU menu = CreateMenu();
    for (UINT flags = 0; menu && !(flags & MF_END);) {
        flags = number(in, 2);
        MenuItem *item = in->failed || depth > DEEPEST ? NULL : add(menu);
        if (!item) return DestroyMenu(menu), NULL;
        item->flags = flags & ~(UINT)MF_END;
        if (!(flags & MF_POPUP)) item->id = number(in, 2);
        read_text(in, item);
        if (!item->id && !*kit_menu_text(item) && !(flags & MF_POPUP)) item->flags |= MF_SEPARATOR;
        if (flags & MF_POPUP && !(item->sub = read_items(in, depth + 1))) in->failed = true;
        if (in->failed) return DestroyMenu(menu), NULL;
    }
    return menu;
}

/* The later MENUEX: type, state, number, what else is to come, the text, and a help number before the items of a menu below. */
static HMENU read_extended(Reader *in, int depth)
{
    HMENU menu = CreateMenu();
    for (UINT more = 0; menu && !(more & MF_END);) {
        DWORD type = number(in, 4), state = number(in, 4), id = number(in, 4);
        more = number(in, 2);
        MenuItem *item = in->failed || depth > DEEPEST ? NULL : add(menu);
        if (!item) return DestroyMenu(menu), NULL;
        item->flags = (type & TYPES) | (state & STATES), item->id = id;
        read_text(in, item);
        in->at = min((in->at + 3) & ~(size_t)3, in->size);
        if (more & 1) number(in, 4), item->flags |= MF_POPUP, item->sub = read_extended(in, depth + 1);
        if (in->failed || (more & 1 && !item->sub)) return DestroyMenu(menu), NULL;
    }
    return menu;
}

HMENU WINAPI LoadMenuA(HINSTANCE instance, LPCSTR name)
{
    HRSRC found = FindResourceA(instance, name, (LPCSTR)RT_MENU);
    Reader in = {.data = found ? LockResource(LoadResource(instance, found)) : NULL, .size = found ? SizeofResource(instance, found) : 0};
    if (!in.data) return NULL;
    DWORD version = number(&in, 2), skip = number(&in, 2);
    if (in.failed || version > 1 || skip > in.size - in.at) return SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND), NULL;
    in.at += skip;
    return version ? read_extended(&in, 0) : read_items(&in, 0);
}

/* Items by their flags */

static BOOL fill(MenuItem *item, UINT flags, UINT_PTR id, LPCSTR text)
{
    if (!item) return FALSE;
    item->flags = flags & (UINT)(TYPES | STATES | MF_POPUP) & ~(UINT)MF_HILITE;
    if (flags & MF_POPUP) item->sub = (HMENU)id;
    item->id = (UINT)id;
    if (flags & MF_SEPARATOR) return set_text(item, NULL), TRUE;
    if (flags & MF_BITMAP) item->bitmap = (HBITMAP)(uintptr_t)text;
    else if (flags & MF_OWNERDRAW) item->data = (ULONG_PTR)text;
    else set_text(item, text);
    if (!(flags & (MF_BITMAP | MF_OWNERDRAW)) && !text) item->flags |= MF_SEPARATOR;
    return TRUE;
}

BOOL WINAPI InsertMenuA(HMENU menu, UINT where, UINT flags, UINT_PTR id, LPCSTR text)
{
    return fill(make_room(menu, where, (flags & MF_BYPOSITION) != 0), flags, id, text);
}
BOOL WINAPI AppendMenuA(HMENU menu, UINT flags, UINT_PTR id, LPCSTR text) { return fill(add(menu), flags, id, text); }

BOOL WINAPI ModifyMenuA(HMENU menu, UINT which, UINT flags, UINT_PTR id, LPCSTR text)
{
    MenuItem *item = kit_menu_item(menu, which, flags);
    if (!item) return FALSE;
    if (item->sub && item->sub != (HMENU)id) DestroyMenu(item->sub);
    item->sub = NULL;
    kit_window_changed();
    return fill(item, flags, id, text);
}

static BOOL take_out(HMENU menu, UINT which, UINT flags, bool destroy)
{
    int place;
    struct Menu *holder = holder_of(menu, which, (flags & MF_BYPOSITION) != 0, &place);
    if (!holder) return SetLastError(ERROR_MENU_ITEM_NOT_FOUND), FALSE;
    if (kit_menu_shows((HMENU)(void *)holder)) kit_menu_close();
    HMENU below = holder->items[place].sub;
    free(holder->items[place].text);
    memmove(holder->items + place, holder->items + place + 1, (size_t)(--holder->count - place) * sizeof *holder->items);
    if (destroy && below) DestroyMenu(below);
    kit_window_changed();
    return TRUE;
}
BOOL WINAPI DeleteMenu(HMENU menu, UINT which, UINT flags) { return take_out(menu, which, flags, true); }
BOOL WINAPI RemoveMenu(HMENU menu, UINT which, UINT flags) { return take_out(menu, which, flags, false); }

/* Items by a structure. The one from before Windows 98 lacks its last field. */

static bool whole(const MENUITEMINFOA *info)
{
    bool good = info && (info->cbSize == sizeof *info || info->cbSize == offsetof(MENUITEMINFOA, hbmpItem));
    if (!good) SetLastError(ERROR_INVALID_PARAMETER);
    return good;
}

static BOOL set(MenuItem *item, const MENUITEMINFOA *info)
{
    UINT mask = info->fMask;
    if (!item) return FALSE;
    if (mask & (MIIM_TYPE | MIIM_FTYPE)) item->flags = (item->flags & ~(UINT)TYPES) | (info->fType & TYPES);
    if (mask & MIIM_STATE) item->flags = (item->flags & ~(UINT)STATES) | (info->fState & STATES);
    if (mask & MIIM_ID) item->id = info->wID;
    if (mask & MIIM_DATA) item->data = info->dwItemData;
    if (mask & MIIM_CHECKMARKS) item->checked = info->hbmpChecked, item->unchecked = info->hbmpUnchecked;
    if (mask & MIIM_BITMAP && info->cbSize == sizeof *info) item->bitmap = info->hbmpItem;
    if (mask & MIIM_SUBMENU) {
        if (item->sub && item->sub != info->hSubMenu) DestroyMenu(item->sub);
        item->sub = info->hSubMenu;
        item->flags = item->sub ? item->flags | MF_POPUP : item->flags & ~(UINT)MF_POPUP;
    }
    if (mask & MIIM_TYPE && info->fType & MFT_BITMAP) item->bitmap = (HBITMAP)(void *)info->dwTypeData;
    else if ((mask & MIIM_TYPE && !(info->fType & (MFT_SEPARATOR | MFT_OWNERDRAW))) || mask & MIIM_STRING) set_text(item, info->dwTypeData);
    kit_window_changed();
    return TRUE;
}

BOOL WINAPI InsertMenuItemA(HMENU menu, UINT where, BOOL by_position, LPCMENUITEMINFOA info)
{
    return whole(info) && set(make_room(menu, where, by_position != 0), info);
}

BOOL WINAPI SetMenuItemInfoA(HMENU menu, UINT which, BOOL by_position, LPCMENUITEMINFOA info)
{
    return whole(info) && set(kit_menu_item(menu, which, by_position ? MF_BYPOSITION : 0), info);
}

BOOL WINAPI GetMenuItemInfoA(HMENU menu, UINT which, BOOL by_position, LPMENUITEMINFOA info)
{
    const MenuItem *item = whole(info) ? kit_menu_item(menu, which, by_position ? MF_BYPOSITION : 0) : NULL;
    if (!item) return FALSE;
    UINT mask = info->fMask;
    if (mask & (MIIM_TYPE | MIIM_FTYPE)) info->fType = item->flags & TYPES;
    if (mask & MIIM_STATE) info->fState = item->flags & STATES;
    if (mask & MIIM_ID) info->wID = item->id;
    if (mask & MIIM_DATA) info->dwItemData = item->data;
    if (mask & MIIM_CHECKMARKS) info->hbmpChecked = item->checked, info->hbmpUnchecked = item->unchecked;
    if (mask & MIIM_SUBMENU) info->hSubMenu = item->sub;
    if (mask & MIIM_BITMAP && info->cbSize == sizeof *info) info->hbmpItem = item->bitmap;
    if (mask & MIIM_TYPE && item->flags & MFT_BITMAP) info->dwTypeData = (LPSTR)(void *)item->bitmap;
    else if (mask & (MIIM_TYPE | MIIM_STRING) && !(mask & MIIM_TYPE && item->flags & (MFT_SEPARATOR | MFT_OWNERDRAW))) {
        if (info->dwTypeData && info->cch) snprintf(info->dwTypeData, info->cch, "%s", kit_menu_text(item));
        info->cch = (UINT)strlen(kit_menu_text(item));
    }
    return TRUE;
}

/* Questions and marks */

static UINT change(HMENU menu, UINT which, UINT flags, UINT mask)
{
    MenuItem *item = kit_menu_item(menu, which, flags);
    if (!item) return (UINT)-1;
    UINT before = item->flags & mask;
    item->flags = (item->flags & ~mask) | (flags & mask);
    return before;
}

DWORD WINAPI CheckMenuItem(HMENU menu, UINT item, UINT flags) { return change(menu, item, flags, MF_CHECKED); }
BOOL WINAPI EnableMenuItem(HMENU menu, UINT item, UINT flags) { return (BOOL)change(menu, item, flags, MF_GRAYED | MF_DISABLED); }
HMENU WINAPI GetSubMenu(HMENU menu, int position) { const MenuItem *item = kit_menu_item(menu, (UINT)position, MF_BYPOSITION); return item ? item->sub : NULL; }
int WINAPI GetMenuItemCount(HMENU menu) { return kit_menu_of(menu) ? kit_menu_of(menu)->count : -1; }

/* For an item that opens another menu, the number of that one's items stands above the flags' lowest byte. */
UINT WINAPI GetMenuState(HMENU menu, UINT which, UINT flags)
{
    const MenuItem *item = kit_menu_item(menu, which, flags);
    if (!item) return (UINT)-1;
    return item->sub ? (item->flags & 0xff) | MF_POPUP | (UINT)max(GetMenuItemCount(item->sub), 0) << 8 : item->flags;
}

UINT WINAPI GetMenuItemID(HMENU menu, int position)
{
    const MenuItem *item = kit_menu_item(menu, (UINT)position, MF_BYPOSITION);
    return !item || item->sub ? (UINT)-1 : item->id;
}

int WINAPI GetMenuStringA(HMENU menu, UINT which, LPSTR out, int size, UINT flags)
{
    const MenuItem *item = kit_menu_item(menu, which, flags);
    if (out && size > 0) snprintf(out, (size_t)size, "%s", item ? kit_menu_text(item) : "");
    int length = item ? (int)strlen(kit_menu_text(item)) : 0;
    return out && size > 0 ? min(length, size - 1) : length;
}

/* No item: -1. */
BOOL WINAPI SetMenuDefaultItem(HMENU handle, UINT which, UINT by_position)
{
    struct Menu *menu = kit_menu_of(handle);
    MenuItem *item = which == (UINT)-1 ? NULL : kit_menu_item(handle, which, by_position ? MF_BYPOSITION : 0);
    if (!menu || (!item && which != (UINT)-1)) return FALSE;
    for (int i = 0; i < menu->count; ++i) menu->items[i].flags &= ~(UINT)MFS_DEFAULT;
    if (item) item->flags |= MFS_DEFAULT;
    return TRUE;
}

UINT WINAPI GetMenuDefaultItem(HMENU handle, UINT by_position, UINT flags)
{
    const struct Menu *menu = kit_menu_of(handle);
    (void)flags;
    for (int i = 0; menu && i < menu->count; ++i) {
        if (menu->items[i].flags & MFS_DEFAULT) return by_position ? (UINT)i : menu->items[i].id;
    }
    return (UINT)-1;
}

BOOL WINAPI CheckMenuRadioItem(HMENU menu, UINT first, UINT last, UINT chosen, UINT flags)
{
    bool found = false;
    for (UINT i = first; i <= last && i - first < 0x10000; ++i) {
        MenuItem *item = kit_menu_item(menu, i, flags);
        if (!item || item->flags & MF_SEPARATOR) continue;
        item->flags &= ~(UINT)MF_CHECKED;
        if (i == chosen) item->flags |= MF_CHECKED | MFT_RADIOCHECK, found = true;
    }
    return found;
}

/* The marks are kept for the program to ask; the menus here have their own. */
BOOL WINAPI SetMenuItemBitmaps(HMENU menu, UINT which, UINT flags, HBITMAP unchecked, HBITMAP checked)
{
    MenuItem *item = kit_menu_item(menu, which, flags);
    return item && (item->unchecked = unchecked, item->checked = checked, TRUE);
}
LONG WINAPI GetMenuCheckMarkDimensions(void) { return MAKELONG(13, 13); }

BOOL WINAPI HiliteMenuItem(HWND hwnd, HMENU menu, UINT which, UINT flags)
{
    return IsWindow(hwnd) && change(menu, which, flags, MF_HILITE) != (UINT)-1;
}

/* A copy of the menu on the title bar's corner, which the Mac's window does not have. */
HMENU WINAPI GetSystemMenu(HWND hwnd, BOOL revert)
{
    static const struct { UINT id; const char *text; } items[] = {{SC_RESTORE, "&Restore"}, {SC_MOVE, "&Move"}, {SC_SIZE, "&Size"},
        {SC_MINIMIZE, "Mi&nimize"}, {SC_MAXIMIZE, "Ma&ximize"}, {0, NULL}, {SC_CLOSE, "&Close\tAlt+F4"}};
    Window *window = window_of(hwnd);
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), NULL;
    if (revert) {
        if (window->system) DestroyMenu(window->system);
        return window->system = NULL;
    }
    if (!window->system && (window->system = CreatePopupMenu())) {
        for (size_t i = 0; i < SDL_arraysize(items); ++i) AppendMenuA(window->system, items[i].text ? MF_STRING : MF_SEPARATOR, items[i].id, items[i].text);
    }
    return window->system;
}
