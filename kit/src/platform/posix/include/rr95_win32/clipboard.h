/* The clipboard (winuser.h). */
#ifndef RR95_WIN32_CLIPBOARD_H
#define RR95_WIN32_CLIPBOARD_H

#include "user.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WM_RENDERFORMAT 0x0305
#define WM_RENDERALLFORMATS 0x0306
#define WM_DESTROYCLIPBOARD 0x0307
#define WM_DRAWCLIPBOARD 0x0308
#define WM_CHANGECBCHAIN 0x030D
#define WM_CLIPBOARDUPDATE 0x031D
#define CF_TEXT 1
#define CF_BITMAP 2
#define CF_METAFILEPICT 3
#define CF_OEMTEXT 7
#define CF_DIB 8
#define CF_PALETTE 9
#define CF_UNICODETEXT 13
#define CF_ENHMETAFILE 14
#define CF_HDROP 15
#define CF_LOCALE 16
#define CF_DIBV5 17

BOOL WINAPI OpenClipboard(HWND hwnd);
BOOL WINAPI CloseClipboard(void);
BOOL WINAPI EmptyClipboard(void);
HANDLE WINAPI SetClipboardData(UINT format, HANDLE data);
HANDLE WINAPI GetClipboardData(UINT format);
BOOL WINAPI IsClipboardFormatAvailable(UINT format);
UINT WINAPI EnumClipboardFormats(UINT format);
int WINAPI CountClipboardFormats(void);
int WINAPI GetPriorityClipboardFormat(UINT *formats, int count);
DWORD WINAPI GetClipboardSequenceNumber(void);
HWND WINAPI GetClipboardOwner(void);
HWND WINAPI GetOpenClipboardWindow(void);
HWND WINAPI GetClipboardViewer(void);
HWND WINAPI SetClipboardViewer(HWND hwnd);
BOOL WINAPI ChangeClipboardChain(HWND hwnd, HWND next);
BOOL WINAPI AddClipboardFormatListener(HWND hwnd);
BOOL WINAPI RemoveClipboardFormatListener(HWND hwnd);
UINT WINAPI RegisterClipboardFormatA(LPCSTR name);
UINT WINAPI RegisterClipboardFormatW(LPCWSTR name);
int WINAPI GetClipboardFormatNameA(UINT format, LPSTR name, int size);
int WINAPI GetClipboardFormatNameW(UINT format, LPWSTR name, int size);

#ifdef __cplusplus
}
#endif

#endif
