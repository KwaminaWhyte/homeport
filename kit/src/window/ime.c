/* Windows' typing help for Chinese, Japanese and Korean: not there, as on an English Windows. */
#include <imm.h>

HIMC WINAPI ImmGetContext(HWND hwnd) { (void)hwnd; return NULL; }
BOOL WINAPI ImmReleaseContext(HWND hwnd, HIMC context) { (void)hwnd, (void)context; return FALSE; }
BOOL WINAPI ImmGetOpenStatus(HIMC context) { (void)context; return FALSE; }
BOOL WINAPI ImmSetOpenStatus(HIMC context, BOOL open) { (void)context, (void)open; return FALSE; }
HIMC WINAPI ImmAssociateContext(HWND hwnd, HIMC context) { (void)hwnd, (void)context; return NULL; }
BOOL WINAPI ImmAssociateContextEx(HWND hwnd, HIMC context, DWORD flags) { (void)hwnd, (void)context, (void)flags; return FALSE; }
HIMC WINAPI ImmCreateContext(void) { return NULL; }
BOOL WINAPI ImmDestroyContext(HIMC context) { (void)context; return FALSE; }
HWND WINAPI ImmGetDefaultIMEWnd(HWND hwnd) { (void)hwnd; return NULL; }
BOOL WINAPI ImmNotifyIME(HIMC context, DWORD action, DWORD index, DWORD value) { (void)context, (void)action, (void)index, (void)value; return FALSE; }
LONG WINAPI ImmGetCompositionStringA(HIMC context, DWORD what, LPVOID out, DWORD size) { (void)context, (void)what, (void)out, (void)size; return 0; }
LONG WINAPI ImmGetCompositionStringW(HIMC context, DWORD what, LPVOID out, DWORD size) { (void)context, (void)what, (void)out, (void)size; return 0; }
BOOL WINAPI ImmSetCompositionStringW(HIMC context, DWORD what, LPVOID text, DWORD size, LPVOID reading, DWORD reading_size)
{
    (void)context, (void)what, (void)text, (void)size, (void)reading, (void)reading_size;
    return FALSE;
}
DWORD WINAPI ImmGetCandidateListW(HIMC context, DWORD index, LPCANDIDATELIST out, DWORD size) { (void)context, (void)index, (void)out, (void)size; return 0; }
BOOL WINAPI ImmSetCandidateWindow(HIMC context, LPCANDIDATEFORM form) { (void)context, (void)form; return FALSE; }
BOOL WINAPI ImmSetCompositionWindow(HIMC context, LPCOMPOSITIONFORM form) { (void)context, (void)form; return FALSE; }
BOOL WINAPI ImmGetCompositionFontW(HIMC context, LPLOGFONTW font) { (void)context, (void)font; return FALSE; }
BOOL WINAPI ImmSetCompositionFontW(HIMC context, LPLOGFONTW font) { (void)context, (void)font; return FALSE; }
BOOL WINAPI ImmGetConversionStatus(HIMC context, LPDWORD mode, LPDWORD sentence) { (void)context, (void)mode, (void)sentence; return FALSE; }
BOOL WINAPI ImmSetConversionStatus(HIMC context, DWORD mode, DWORD sentence) { (void)context, (void)mode, (void)sentence; return FALSE; }
DWORD WINAPI ImmGetProperty(HKL layout, DWORD what) { (void)layout, (void)what; return 0; }
BOOL WINAPI ImmIsIME(HKL layout) { (void)layout; return FALSE; }
UINT WINAPI ImmGetIMEFileNameA(HKL layout, LPSTR name, UINT size) { (void)layout, (void)name, (void)size; return 0; }
UINT WINAPI ImmGetDescriptionW(HKL layout, LPWSTR name, UINT size) { (void)layout, (void)name, (void)size; return 0; }
UINT WINAPI ImmGetVirtualKey(HWND hwnd) { (void)hwnd; return VK_PROCESSKEY; }
BOOL WINAPI ImmDisableIME(DWORD thread) { (void)thread; return TRUE; }
