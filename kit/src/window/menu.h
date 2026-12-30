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
} MenuItem;
struct Menu { struct Menu *next; int count; MenuItem *items; }; /* next: of all menus there are */

/* menu_items.c */
struct Menu *kit_menu_of(HMENU handle); /* NULL when it is none */
MenuItem *kit_menu_item(HMENU menu, UINT which, UINT flags);
const char *kit_menu_text(const MenuItem *item);
HMENU kit_menu_shown(void); /* menu.c: the bar */

SIZE kit_menu_size(HMENU menu);
void kit_menu_paint(HDC dc, HMENU menu, POINT at, int hot);
RECT kit_menu_row(HMENU menu, int row);
int kit_menu_row_at(HMENU menu, int x, int y); /* -1 for a line and for the edge */
UINT kit_menu_id(HMENU menu, int row);

#endif
