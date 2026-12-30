#include <windows.h>
/* Small helpers of the shell, from Microsoft's documentation: what the kit has of them. */
#ifndef _INC_SHLWAPI
#define _INC_SHLWAPI

#include <objidl.h>

RR95_EXTERN_C_BEGIN
IStream *WINAPI SHCreateMemStream(const BYTE *data, UINT bytes); /* number 12 before Windows Vista */
RR95_EXTERN_C_END

#endif
