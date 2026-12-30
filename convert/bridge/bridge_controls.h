// What the messages and the notifications of the controls of comctl32.dll and riched32.dll carry.
#ifndef CONVERT_BRIDGE_CONTROLS_H
#define CONVERT_BRIDGE_CONTROLS_H

#include "bridge.h"

#include <commctrl.h>

// A message from the program to a window with this procedure of the kit, if that kind of control has a structure for it. Their numbers mean
// something else to every kind. `direct`: calls the procedure itself, as CallWindowProc does. False when it is a message like any other.
bool control_message(WNDPROC kit, bool direct, HWND hwnd, UINT message, uint32_t w, uint32_t l, uint32_t *result);

uint32_t control_notice(const NMHDR *from); // a new block with what comes with WM_NOTIFY, or 0 when no control of the kit sends this
TBBUTTON tool_button_at(uint32_t in); // a button of a tool bar, which has 20 bytes
void control_notice_back(NMHDR *to, uint32_t from); // what the program answered in it

#endif
