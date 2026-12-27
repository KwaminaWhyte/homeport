#ifndef _IMM_H_
#define _IMM_H_

#include <windows.h>

RR95_EXTERN_C_BEGIN

/* Typing Chinese, Japanese or Korean inside a window. A window here has none of it, as on an English Windows. */
DECLARE_HANDLE(HIMC);
HIMC WINAPI ImmGetContext(HWND hwnd);
BOOL WINAPI ImmReleaseContext(HWND hwnd, HIMC context);
BOOL WINAPI ImmGetOpenStatus(HIMC context);
BOOL WINAPI ImmSetOpenStatus(HIMC context, BOOL open);

RR95_EXTERN_C_END

#endif
