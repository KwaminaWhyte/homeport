#ifndef _INC_SHELLAPI
#define _INC_SHELLAPI

#include <windows.h>

RR95_EXTERN_C_BEGIN

#define SE_ERR_FNF 2
#define SE_ERR_NOASSOC 31

/* Opens a web address or document in its own program. Returns more than 32 when that worked. */
HINSTANCE WINAPI ShellExecuteA(HWND hwnd, LPCSTR verb, LPCSTR file, LPCSTR parameters, LPCSTR directory, int show);
#define ShellExecute ShellExecuteA

/* Files dropped on a window. A window here never takes any, so there is never a list to ask about. */
UINT WINAPI DragQueryFileA(HDROP drop, UINT file, LPSTR name, UINT size);
void WINAPI DragFinish(HDROP drop);
void WINAPI DragAcceptFiles(HWND hwnd, BOOL accept);
#define DragQueryFile DragQueryFileA

RR95_EXTERN_C_END

#endif
