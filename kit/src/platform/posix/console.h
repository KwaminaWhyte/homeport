#ifndef KIT_CONSOLE_H
#define KIT_CONSOLE_H

#include <windows.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif
/* Which console a path names: 1 for CONIN$, 2 for CONOUT$, by any case. 0: it is no console. */
int kit_console_named(const char *path);
HANDLE kit_console_handle(int which); /* 1 or 2; INVALID_HANDLE_VALUE without a console */
bool kit_is_console(HANDLE handle);
int kit_console_typed(HANDLE handle); /* the descriptor to wait for before a read, or -1 when it is no CONIN$ */
void kit_console_shows(const char *text, size_t size); /* what WriteFile has written to it */
#ifdef __cplusplus
}
#endif

#endif
