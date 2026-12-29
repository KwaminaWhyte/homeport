/* What the bar's menus and those that open anywhere share: menu.c draws the rows, from the top left corner of the menu. */
#ifndef KIT_MENU_H
#define KIT_MENU_H

#include <windows.h>

SIZE kit_menu_size(HMENU menu);
void kit_menu_paint(HDC dc, HMENU menu, POINT at, int hot);
RECT kit_menu_row(HMENU menu, int row);
int kit_menu_row_at(HMENU menu, int x, int y); /* -1 for a line and for the edge */
UINT kit_menu_id(HMENU menu, int row);

#endif
