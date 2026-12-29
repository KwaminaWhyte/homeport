// What bridge_user.cpp and bridge_dialogs.cpp share.
#ifndef CONVERT_BRIDGE_DIALOGS_H
#define CONVERT_BRIDGE_DIALOGS_H

#include "bridge.h"

INT_PTR guest_dialog_message(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam); // to the program's procedure for this dialog
bool guest_dialog_known(HWND hwnd);
void guest_dialog_is(HWND hwnd, uint32_t procedure);
uint32_t guest_notice(const void *from); // a new block with what comes with WM_NOTIFY

#endif
