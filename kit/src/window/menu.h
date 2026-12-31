/* What the bar's menus and those that open anywhere share: menu.c draws the rows, from the top left corner of the menu. */
#ifndef KIT_MENU_H
#define KIT_MENU_H

#include <windows.h>

/* flags: the MF_ bits, of which MFT_ and MFS_ are the same. */
typedef struct MenuItem {
    char *text;
    UINT id, flags;
    HMENU sub;
    ULONG_PTR data;
    HBITMAP checked, unchecked, bitmap;
    SIZE own; /* what the program said of an item that it draws itself, or its bitmap has */
} MenuItem;
struct Menu { struct Menu *next; int count; MenuItem *items; }; /* next: of all menus there are */

/* menu_items.c */
struct Menu *kit_menu_of(HMENU handle); /* NULL when it is none */
MenuItem *kit_menu_item(HMENU menu, UINT which, UINT flags);
const char *kit_menu_text(const MenuItem *item);
HMENU kit_menu_shown(void); /* menu.c: the bar */

void kit_menu_measure(HMENU menu, HWND owner); /* asks for the sizes, before the menu shows */
SIZE kit_menu_size(HMENU menu);
void kit_menu_paint(HDC dc, HMENU menu, int hot, HWND owner);
RECT kit_menu_row(HMENU menu, int row);
int kit_menu_row_at(HMENU menu, int x, int y); /* -1 for a line and for the edge */
UINT kit_menu_id(HMENU menu, int row);

/* The bar's items. */
RECT kit_menu_bar_item(int which);
int kit_menu_bar_at(int x, int y); /* a point of the whole picture; -1 beside them */

/* popup_menu.c: the menus on the screen */
void kit_menu_drop(HMENU bar, int item, char letter); /* the program waits while the bar is used. No item: by the keyboard, and the letter opens its own. */
int kit_menu_dropped(void); /* the bar's item that is in use, -1 when none is */
bool kit_menu_place(HMENU menu, int row, RECT *out); /* on the screen; false when it is not open */
bool kit_menu_shows(HMENU menu);

#endif
