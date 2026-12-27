/* Windows' typing help for Chinese, Japanese and Korean: not there, as on an English Windows. */
#include <imm.h>

HIMC WINAPI ImmGetContext(HWND hwnd) { (void)hwnd; return NULL; }
BOOL WINAPI ImmReleaseContext(HWND hwnd, HIMC context) { (void)hwnd, (void)context; return FALSE; }
BOOL WINAPI ImmGetOpenStatus(HIMC context) { (void)context; return FALSE; }
BOOL WINAPI ImmSetOpenStatus(HIMC context, BOOL open) { (void)context, (void)open; return FALSE; }
