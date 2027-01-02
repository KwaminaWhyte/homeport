#ifndef KIT_DIRECT_WINDOWS_H
#define KIT_DIRECT_WINDOWS_H

#include "window.h"

void kit_direct_add(HWND hwnd);
bool kit_direct_gone(HWND hwnd); /* whether that was the last one */
/* In an order from kit_in_order, the place of the first window above all that Direct3D draws on. */
int kit_direct_above(Window *const *order, int count);
/* The one to show in place of the main window, when Direct3D does not draw on that one: a program may still show its title picture
 * while Direct3D starts on the window of the game. NULL when the main window is to stay. */
Window *kit_direct_next(const Window *main);

#endif
