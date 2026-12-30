#ifndef _IMM_H_
#define _IMM_H_

#include <windows.h>

RR95_EXTERN_C_BEGIN

/* Typing Chinese, Japanese or Korean inside a window. A window has an input
 * context, as on every Windows, and nothing ever writes text into it, as with an English keyboard. */
DECLARE_HANDLE(HIMC);
HIMC WINAPI ImmGetContext(HWND hwnd);
BOOL WINAPI ImmReleaseContext(HWND hwnd, HIMC context);
BOOL WINAPI ImmGetOpenStatus(HIMC context);
BOOL WINAPI ImmSetOpenStatus(HIMC context, BOOL open);
HIMC WINAPI ImmAssociateContext(HWND hwnd, HIMC context); /* the one it had before */
#define IACE_CHILDREN 0x0001
#define IACE_DEFAULT 0x0010
#define IACE_IGNORENOCONTEXT 0x0020
#define NI_COMPOSITIONSTR 0x0015

typedef struct tagCOMPOSITIONFORM { DWORD dwStyle; POINT ptCurrentPos; RECT rcArea; } COMPOSITIONFORM, *LPCOMPOSITIONFORM;
typedef struct tagCANDIDATEFORM { DWORD dwIndex, dwStyle; POINT ptCurrentPos; RECT rcArea; } CANDIDATEFORM, *LPCANDIDATEFORM;
typedef struct tagCANDIDATELIST { DWORD dwSize, dwStyle, dwCount, dwSelection, dwPageStart, dwPageSize, dwOffset[1]; } CANDIDATELIST, *LPCANDIDATELIST;
#ifndef VK_PROCESSKEY
#define VK_PROCESSKEY 0xE5
#endif
BOOL WINAPI ImmAssociateContextEx(HWND hwnd, HIMC context, DWORD flags);
HIMC WINAPI ImmCreateContext(void);
BOOL WINAPI ImmDestroyContext(HIMC context);
HWND WINAPI ImmGetDefaultIMEWnd(HWND hwnd);
BOOL WINAPI ImmNotifyIME(HIMC context, DWORD action, DWORD index, DWORD value);
LONG WINAPI ImmGetCompositionStringA(HIMC context, DWORD what, LPVOID out, DWORD size);
LONG WINAPI ImmGetCompositionStringW(HIMC context, DWORD what, LPVOID out, DWORD size);
BOOL WINAPI ImmSetCompositionStringW(HIMC context, DWORD what, LPVOID text, DWORD size, LPVOID reading, DWORD reading_size);
DWORD WINAPI ImmGetCandidateListW(HIMC context, DWORD index, LPCANDIDATELIST out, DWORD size);
BOOL WINAPI ImmSetCandidateWindow(HIMC context, LPCANDIDATEFORM form);
BOOL WINAPI ImmSetCompositionWindow(HIMC context, LPCOMPOSITIONFORM form);
BOOL WINAPI ImmGetCompositionWindow(HIMC context, LPCOMPOSITIONFORM form);
BOOL WINAPI ImmGetCompositionFontA(HIMC context, LPLOGFONTA font);
BOOL WINAPI ImmSetCompositionFontA(HIMC context, LPLOGFONTA font);
BOOL WINAPI ImmGetCompositionFontW(HIMC context, LPLOGFONTW font);
BOOL WINAPI ImmSetCompositionFontW(HIMC context, LPLOGFONTW font);
BOOL WINAPI ImmGetConversionStatus(HIMC context, LPDWORD mode, LPDWORD sentence);
BOOL WINAPI ImmSetConversionStatus(HIMC context, DWORD mode, DWORD sentence);
DWORD WINAPI ImmGetProperty(HKL layout, DWORD what);
BOOL WINAPI ImmIsIME(HKL layout);
UINT WINAPI ImmGetIMEFileNameA(HKL layout, LPSTR name, UINT size);
UINT WINAPI ImmGetDescriptionW(HKL layout, LPWSTR name, UINT size);
UINT WINAPI ImmGetVirtualKey(HWND hwnd);
BOOL WINAPI ImmDisableIME(DWORD thread);

RR95_EXTERN_C_END

#endif
