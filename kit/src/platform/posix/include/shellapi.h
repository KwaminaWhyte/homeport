#ifndef _INC_SHELLAPI
#define _INC_SHELLAPI

#include <windows.h>

RR95_EXTERN_C_BEGIN

#define SE_ERR_FNF 2
#define SE_ERR_NOASSOC 31

/* Opens a web address or document in its own program. Returns more than 32 when that worked. */
HINSTANCE WINAPI ShellExecuteA(HWND hwnd, LPCSTR verb, LPCSTR file, LPCSTR parameters, LPCSTR directory, int show);
#define ShellExecute ShellExecuteA

/* Files and folders, copied, moved, renamed or deleted; 0 when all of it was done. */
#define FO_MOVE 1
#define FO_COPY 2
#define FO_DELETE 3
#define FO_RENAME 4
#define FOF_MULTIDESTFILES 0x0001
#define FOF_SILENT 0x0004
#define FOF_RENAMEONCOLLISION 0x0008
#define FOF_NOCONFIRMATION 0x0010
#define FOF_ALLOWUNDO 0x0040
#define FOF_FILESONLY 0x0080
#define FOF_NOCONFIRMMKDIR 0x0200
#define FOF_NOERRORUI 0x0400
typedef struct _SHFILEOPSTRUCTA {
    HWND hwnd;
    UINT wFunc;
    LPCSTR pFrom; /* each name with a zero, and one zero more */
    LPCSTR pTo;
    WORD fFlags;
    BOOL fAnyOperationsAborted;
    LPVOID hNameMappings;
    LPCSTR lpszProgressTitle;
} SHFILEOPSTRUCTA, *LPSHFILEOPSTRUCTA, SHFILEOPSTRUCT, *LPSHFILEOPSTRUCT;
int WINAPI SHFileOperationA(LPSHFILEOPSTRUCTA about);
typedef struct _SHFILEOPSTRUCTW {
    HWND hwnd;
    UINT wFunc;
    LPCWSTR pFrom, pTo;
    WORD fFlags;
    BOOL fAnyOperationsAborted;
    LPVOID hNameMappings;
    LPCWSTR lpszProgressTitle;
} SHFILEOPSTRUCTW, *LPSHFILEOPSTRUCTW;
int WINAPI SHFileOperationW(LPSHFILEOPSTRUCTW about);
#define SHFileOperation SHFileOperationA

/* Files dropped on a window. A window here never takes any, so there is never a list to ask about. */
UINT WINAPI DragQueryFileA(HDROP drop, UINT file, LPSTR name, UINT size);
void WINAPI DragFinish(HDROP drop);
void WINAPI DragAcceptFiles(HWND hwnd, BOOL accept);
#define DragQueryFile DragQueryFileA

RR95_EXTERN_C_END

#endif
