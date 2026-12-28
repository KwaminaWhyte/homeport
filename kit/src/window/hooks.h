#ifndef KIT_HOOKS_H
#define KIT_HOOKS_H

#include <stdbool.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Asked for each message a program takes or looks at. False: a hook keeps the message from the program. */
extern bool (*kit_message_hooks)(MSG *message, bool removed);
/* Calls `call` for each kind of hook that this message is for. `data` is the lParam: key data, a MOUSEHOOKSTRUCT or the MSG. */
bool kit_hooks_on_message(MSG *message, bool removed, LRESULT (*call)(int id, int code, WPARAM wparam, void *data));

#ifdef __cplusplus
}
#endif
#endif
