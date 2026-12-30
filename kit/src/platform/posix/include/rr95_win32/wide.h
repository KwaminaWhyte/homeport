/* The 16-bit character versions of the window, drawing and resource functions. With UNICODE defined the
 * plain names mean these. A plain name without a wide version here still means the 8-bit one, and
 * giving it wide text is a compile error. */
#ifndef KIT_WIN32_WIDE_H
#define KIT_WIN32_WIDE_H

#include "user.h"
#include "gdi.h"
#include "kernel.h"
#include "registry.h"

RR95_EXTERN_C_BEGIN

typedef struct tagWNDCLASSW {
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCWSTR lpszMenuName;
    LPCWSTR lpszClassName;
} WNDCLASSW, *PWNDCLASSW, *LPWNDCLASSW;

typedef struct tagWNDCLASSEXW {
    UINT cbSize;
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCWSTR lpszMenuName;
    LPCWSTR lpszClassName;
    HICON hIconSm;
} WNDCLASSEXW, *PWNDCLASSEXW, *LPWNDCLASSEXW;

typedef struct tagLOGFONTW {
    LONG lfHeight;
    LONG lfWidth;
    LONG lfEscapement;
    LONG lfOrientation;
    LONG lfWeight;
    BYTE lfItalic;
    BYTE lfUnderline;
    BYTE lfStrikeOut;
    BYTE lfCharSet;
    BYTE lfOutPrecision;
    BYTE lfClipPrecision;
    BYTE lfQuality;
    BYTE lfPitchAndFamily;
    WCHAR lfFaceName[LF_FACESIZE];
} LOGFONTW, *PLOGFONTW, *LPLOGFONTW;

LRESULT WINAPI DefWindowProcW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
ATOM WINAPI RegisterClassW(const WNDCLASSW *class_info);
ATOM WINAPI RegisterClassExW(const WNDCLASSEXW *class_info);
HWND WINAPI CreateWindowExW(DWORD ex_style, LPCWSTR class_name, LPCWSTR title, DWORD style, int x, int y, int width,
                            int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID parameter);
#define CreateWindowW(c, t, s, x, y, w, h, p, m, i, l) CreateWindowExW(0, c, t, s, x, y, w, h, p, m, i, l)
BOOL WINAPI SetWindowTextW(HWND hwnd, LPCWSTR text);
int WINAPI GetWindowTextW(HWND hwnd, LPWSTR text, int size);
BOOL WINAPI PeekMessageW(LPMSG msg, HWND hwnd, UINT first, UINT last, UINT flags);
BOOL WINAPI GetMessageW(LPMSG msg, HWND hwnd, UINT first, UINT last);
LRESULT WINAPI DispatchMessageW(const MSG *msg);
BOOL WINAPI PostMessageW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT WINAPI SendMessageW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
HCURSOR WINAPI LoadCursorW(HINSTANCE instance, LPCWSTR name);
HICON WINAPI LoadIconW(HINSTANCE instance, LPCWSTR name);
HBITMAP WINAPI LoadBitmapW(HINSTANCE instance, LPCWSTR name);
HMENU WINAPI LoadMenuW(HINSTANCE instance, LPCWSTR name);
INT_PTR WINAPI DialogBoxParamW(HINSTANCE instance, LPCWSTR name, HWND parent, DLGPROC proc, LPARAM parameter);
#define DialogBoxW(i, n, p, f) DialogBoxParamW(i, n, p, f, 0)
BOOL WINAPI SetDlgItemTextW(HWND dialog, int id, LPCWSTR text);
int WINAPI MessageBoxW(HWND hwnd, LPCWSTR text, LPCWSTR caption, UINT type);
int WINAPI wsprintfW(LPWSTR buffer, LPCWSTR format, ...);
int WINAPI wvsprintfW(LPWSTR buffer, LPCWSTR format, va_list args);
int WINAPI DrawTextW(HDC dc, LPCWSTR text, int length, LPRECT rect, UINT format);
int WINAPI DrawTextExW(HDC dc, LPWSTR text, int length, LPRECT rect, UINT format, LPDRAWTEXTPARAMS params);
ATOM WINAPI GlobalAddAtomW(LPCWSTR name);
ATOM WINAPI GlobalFindAtomW(LPCWSTR name);
UINT WINAPI GlobalGetAtomNameW(ATOM atom, LPWSTR out, int size);
ATOM WINAPI AddAtomW(LPCWSTR name);
ATOM WINAPI FindAtomW(LPCWSTR name);
UINT WINAPI GetAtomNameW(ATOM atom, LPWSTR out, int size);
BOOL WINAPI TextOutW(HDC dc, int x, int y, LPCWSTR text, int length);
BOOL WINAPI GetTextExtentPoint32W(HDC dc, LPCWSTR text, int length, LPSIZE size);
HFONT WINAPI CreateFontW(int height, int width, int escapement, int orientation, int weight, DWORD italic,
                         DWORD underline, DWORD strike_out, DWORD charset, DWORD out_precision, DWORD clip_precision,
                         DWORD quality, DWORD pitch_and_family, LPCWSTR face);
HFONT WINAPI CreateFontIndirectW(const LOGFONTW *font);
int WINAPI GetObjectW(HANDLE object, int size, LPVOID out);
HANDLE WINAPI LoadImageW(HINSTANCE instance, LPCWSTR name, UINT type, int width, int height, UINT flags);
UINT WINAPI GetDlgItemTextW(HWND dialog, int id, LPWSTR text, int size);
int WINAPI GetWindowTextLengthW(HWND hwnd);
LPWSTR WINAPI lstrcpyW(LPWSTR out, LPCWSTR text);
LPWSTR WINAPI lstrcatW(LPWSTR out, LPCWSTR text);
int WINAPI lstrcmpW(LPCWSTR a, LPCWSTR b);
int WINAPI lstrcmpiW(LPCWSTR a, LPCWSTR b);
LONG WINAPI RegQueryValueExW(HKEY key, LPCWSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size);
HRSRC WINAPI FindResourceW(HMODULE module, LPCWSTR name, LPCWSTR type);
HRSRC WINAPI FindResourceExW(HMODULE module, LPCWSTR type, LPCWSTR name, WORD language);

RR95_EXTERN_C_END

#ifdef UNICODE
#define WNDCLASS WNDCLASSW
#define WNDCLASSEX WNDCLASSEXW
#define LOGFONT LOGFONTW
#undef DefWindowProc
#define DefWindowProc DefWindowProcW
#undef RegisterClass
#define RegisterClass RegisterClassW
#undef RegisterClassEx
#define RegisterClassEx RegisterClassExW
#undef CreateWindowEx
#define CreateWindowEx CreateWindowExW
#undef CreateWindow
#define CreateWindow CreateWindowW
#undef SetWindowText
#define SetWindowText SetWindowTextW
#undef GetWindowText
#define GetWindowText GetWindowTextW
#undef PeekMessage
#define PeekMessage PeekMessageW
#undef GetMessage
#define GetMessage GetMessageW
#undef DispatchMessage
#define DispatchMessage DispatchMessageW
#undef PostMessage
#define PostMessage PostMessageW
#undef SendMessage
#define SendMessage SendMessageW
#undef LoadCursor
#define LoadCursor LoadCursorW
#undef LoadIcon
#define LoadIcon LoadIconW
#undef LoadBitmap
#define LoadBitmap LoadBitmapW
#undef LoadMenu
#define LoadMenu LoadMenuW
#undef LoadString
#define LoadString LoadStringW
#undef DialogBoxParam
#define DialogBoxParam DialogBoxParamW
#undef DialogBox
#define DialogBox DialogBoxW
#undef SetDlgItemText
#define SetDlgItemText SetDlgItemTextW
#undef MessageBox
#define MessageBox MessageBoxW
#undef wsprintf
#define wsprintf wsprintfW
#undef wvsprintf
#define wvsprintf wvsprintfW
#undef DrawText
#define DrawText DrawTextW
#undef TextOut
#define TextOut TextOutW
#undef GetTextExtentPoint32
#define GetTextExtentPoint32 GetTextExtentPoint32W
#undef CreateFont
#define CreateFont CreateFontW
#undef CreateFontIndirect
#define CreateFontIndirect CreateFontIndirectW
#undef GetObject
#define GetObject GetObjectW
#undef FindResource
#define FindResource FindResourceW
#undef GetModuleHandle
#define GetModuleHandle GetModuleHandleW
#undef lstrlen
#define lstrlen lstrlenW
#undef LoadImage
#define LoadImage LoadImageW
#undef GetDlgItemText
#define GetDlgItemText GetDlgItemTextW
#undef GetWindowTextLength
#define GetWindowTextLength GetWindowTextLengthW
#undef RegQueryValueEx
#define RegQueryValueEx RegQueryValueExW
#undef lstrcpy
#define lstrcpy lstrcpyW
#undef lstrcat
#define lstrcat lstrcatW
#undef lstrcmp
#define lstrcmp lstrcmpW
#undef lstrcmpi
#define lstrcmpi lstrcmpiW
#undef OutputDebugString
#define OutputDebugString OutputDebugStringW
#undef DeleteFile
#define DeleteFile DeleteFileW
#endif

#endif
