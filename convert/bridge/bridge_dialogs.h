// Dialogs of the program, whose procedures answer for a window of the kit.
#ifndef CONVERT_BRIDGE_DIALOGS_H
#define CONVERT_BRIDGE_DIALOGS_H

#include "bridge.h"

INT_PTR guest_dialog_message(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam); // to the program's procedure for this dialog
bool guest_dialog_known(HWND hwnd);
uint32_t guest_dialog_procedure(HWND hwnd); // or 0
void guest_dialog_is(HWND hwnd, uint32_t procedure);
uint32_t guest_notice(const void *from); // a new block with what comes with WM_NOTIFY

#endif
