#ifndef _INC_WINDOWSX
#define _INC_WINDOWSX

#include <windows.h>

#define GlobalAllocPtr(flags, size) (GlobalLock(GlobalAlloc((flags), (size))))
#define GlobalReAllocPtr(memory, size, flags) \
    (GlobalUnlock(GlobalHandle(memory)), GlobalLock(GlobalReAlloc(GlobalHandle(memory), (size), (flags))))
#define GlobalFreePtr(memory) (GlobalUnlock(GlobalHandle(memory)), (BOOL)(ULONG_PTR)GlobalFree(GlobalHandle(memory)))

#endif
