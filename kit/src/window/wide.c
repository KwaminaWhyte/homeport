/* The wide window and drawing functions: text is turned into the 8-bit Western code page the rest of the
 * kit and its fonts use, so a character outside that page is drawn as a question mark. */
#include "kit.h"

#include <stdlib.h>
#include <string.h>

#include "../platform/posix/internal.h"

/* A copy the caller frees; NULL stays NULL and a resource number stays a number. */
char *kit_narrow(const WCHAR *text, int count)
{
    if (IS_INTRESOURCE(text)) return (char *)(uintptr_t)text;
    if (count < 0) count = lstrlenW(text);
    char *out = malloc((size_t)count * 2 + 1);
    if (!out) return NULL;
    int made = count ? rr95_wide_to_acp(text, count, out, count * 2) : 0;
    out[max(made, 0)] = 0;
    return out;
}

void kit_narrow_free(char *text) { if (!IS_INTRESOURCE(text)) free(text); }

LRESULT WINAPI DefWindowProcW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }
BOOL WINAPI PeekMessageW(LPMSG msg, HWND hwnd, UINT first, UINT last, UINT flags) { return PeekMessageA(msg, hwnd, first, last, flags); }
BOOL WINAPI GetMessageW(LPMSG msg, HWND hwnd, UINT first, UINT last) { return GetMessageA(msg, hwnd, first, last); }
LRESULT WINAPI DispatchMessageW(const MSG *msg) { return DispatchMessageA(msg); }
BOOL WINAPI PostMessageW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return PostMessageA(hwnd, message, wparam, lparam); }

LRESULT WINAPI SendMessageW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    return message == WM_SETTEXT ? SetWindowTextW(hwnd, (LPCWSTR)lparam) : SendMessageA(hwnd, message, wparam, lparam);
}

ATOM WINAPI RegisterClassW(const WNDCLASSW *class)
{
    char *menu = kit_narrow(class->lpszMenuName, -1), *name = kit_narrow(class->lpszClassName, -1);
    WNDCLASSA plain = {class->style, class->lpfnWndProc, class->cbClsExtra, class->cbWndExtra, class->hInstance, class->hIcon,
                       class->hCursor, class->hbrBackground, menu, name};
    ATOM atom = RegisterClassA(&plain); /* copies both names */
    kit_narrow_free(menu), kit_narrow_free(name);
    return atom;
}

ATOM WINAPI RegisterClassExW(const WNDCLASSEXW *class)
{
    WNDCLASSW plain = {class->style, class->lpfnWndProc, class->cbClsExtra, class->cbWndExtra, class->hInstance, class->hIcon,
                       class->hCursor, class->hbrBackground, class->lpszMenuName, class->lpszClassName};
    if (class->cbSize == sizeof *class) return RegisterClassW(&plain);
    SetLastError(ERROR_INVALID_PARAMETER);
    return 0;
}

HWND WINAPI CreateWindowExW(DWORD ex_style, LPCWSTR class_name, LPCWSTR title, DWORD style, int x, int y, int width,
                            int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID parameter)
{
    char *name = kit_narrow(class_name, -1), *text = kit_narrow(title, -1);
    HWND hwnd = CreateWindowExA(ex_style, name, text, style, x, y, width, height, parent, menu, instance, parameter);
    kit_narrow_free(name), kit_narrow_free(text);
    return hwnd;
}

BOOL WINAPI SetWindowTextW(HWND hwnd, LPCWSTR text)
{
    char *plain = kit_narrow(text, -1);
    BOOL done = SetWindowTextA(hwnd, plain);
    kit_narrow_free(plain);
    return done;
}

int WINAPI GetWindowTextW(HWND hwnd, LPWSTR text, int size)
{
    char plain[256];
    if (!text || size <= 0) return 0;
    int length = min(GetWindowTextA(hwnd, plain, sizeof plain), size - 1);
    int made = length > 0 ? rr95_acp_to_wide(plain, length, text, size - 1) : 0;
    text[max(made, 0)] = 0;
    return max(made, 0);
}

int kit_wide_copy(const char *text, WCHAR *out, int size)
{
    if (!out || size <= 0) return 0;
    int length = min((int)strlen(text), size - 1), made = length ? rr95_acp_to_wide(text, length, out, size - 1) : 0;
    out[max(made, 0)] = 0;
    return max(made, 0);
}

int WINAPI GetWindowTextLengthW(HWND hwnd) { return GetWindowTextLengthA(hwnd); }

UINT WINAPI GetDlgItemTextW(HWND dialog, int id, LPWSTR text, int size) { return (UINT)GetWindowTextW(GetDlgItem(dialog, id), text, size); }

HANDLE WINAPI LoadImageW(HINSTANCE instance, LPCWSTR name, UINT type, int width, int height, UINT flags)
{
    char *plain = kit_narrow(name, -1);
    HANDLE image = LoadImageA(instance, plain, type, width, height, flags);
    kit_narrow_free(plain);
    return image;
}

HCURSOR WINAPI LoadCursorW(HINSTANCE instance, LPCWSTR name)
{
    char *plain = kit_narrow(name, -1);
    HCURSOR cursor = LoadCursorA(instance, plain);
    kit_narrow_free(plain);
    return cursor;
}

HICON WINAPI LoadIconW(HINSTANCE instance, LPCWSTR name)
{
    char *plain = kit_narrow(name, -1);
    HICON icon = LoadIconA(instance, plain);
    kit_narrow_free(plain);
    return icon;
}

HBITMAP WINAPI LoadBitmapW(HINSTANCE instance, LPCWSTR name)
{
    char *plain = kit_narrow(name, -1);
    HBITMAP bitmap = LoadBitmapA(instance, plain);
    kit_narrow_free(plain);
    return bitmap;
}

HMENU WINAPI LoadMenuW(HINSTANCE instance, LPCWSTR name)
{
    char *plain = kit_narrow(name, -1);
    HMENU menu = LoadMenuA(instance, plain);
    kit_narrow_free(plain);
    return menu;
}

HRSRC WINAPI FindResourceW(HMODULE module, LPCWSTR name, LPCWSTR type)
{
    char *plain = kit_narrow(name, -1), *kind = kit_narrow(type, -1);
    HRSRC found = FindResourceA(module, plain, kind);
    kit_narrow_free(plain), kit_narrow_free(kind);
    return found;
}

HRSRC WINAPI FindResourceExW(HMODULE module, LPCWSTR type, LPCWSTR name, WORD language)
{
    (void)language; /* as FindResourceExA */
    return FindResourceW(module, name, type);
}

INT_PTR WINAPI DialogBoxParamW(HINSTANCE instance, LPCWSTR name, HWND parent, DLGPROC proc, LPARAM parameter)
{
    char *plain = kit_narrow(name, -1);
    INT_PTR result = DialogBoxParamA(instance, plain, parent, proc, parameter);
    kit_narrow_free(plain);
    return result;
}

BOOL WINAPI SetDlgItemTextW(HWND dialog, int id, LPCWSTR text) { return SetWindowTextW(GetDlgItem(dialog, id), text); }

int WINAPI MessageBoxW(HWND hwnd, LPCWSTR text, LPCWSTR caption, UINT type)
{
    char *plain = kit_narrow(text, -1), *title = kit_narrow(caption, -1);
    int answer = MessageBoxA(hwnd, plain, title, type);
    kit_narrow_free(plain), kit_narrow_free(title);
    return answer;
}

int WINAPI DrawTextW(HDC dc, LPCWSTR text, int length, LPRECT rect, UINT format)
{
    if (!text || format & DT_MODIFYSTRING) return 0;
    char *plain = kit_narrow(text, length);
    int height = DrawTextA(dc, plain, -1, rect, format);
    kit_narrow_free(plain);
    return height;
}

int WINAPI DrawTextExW(HDC dc, LPWSTR text, int length, LPRECT rect, UINT format, LPDRAWTEXTPARAMS params)
{
    if (!text || format & DT_MODIFYSTRING) return 0;
    char *plain = kit_narrow(text, length);
    int height = DrawTextExA(dc, plain, -1, rect, format, params);
    if (params && length >= 0 && params->uiLengthDrawn > (UINT)length) params->uiLengthDrawn = (UINT)length;
    kit_narrow_free(plain);
    return height;
}

BOOL WINAPI TextOutW(HDC dc, int x, int y, LPCWSTR text, int length)
{
    if (!text || length < 0) return FALSE;
    char *plain = kit_narrow(text, length);
    BOOL done = plain && TextOutA(dc, x, y, plain, (int)strlen(plain));
    kit_narrow_free(plain);
    return done;
}

BOOL WINAPI GetTextExtentPoint32W(HDC dc, LPCWSTR text, int length, LPSIZE size)
{
    if (!text || length < 0) return FALSE;
    char *plain = kit_narrow(text, length);
    BOOL done = plain && GetTextExtentPoint32A(dc, plain, (int)strlen(plain), size);
    kit_narrow_free(plain);
    return done;
}

/* LOGFONTW and LOGFONTA are the same up to the face name. */
HFONT WINAPI CreateFontIndirectW(const LOGFONTW *font)
{
    if (!font) return NULL;
    LOGFONTA plain;
    memset(&plain, 0, sizeof plain);
    memcpy(&plain, font, offsetof(LOGFONTA, lfFaceName));
    int length = 0;
    while (length < LF_FACESIZE - 1 && font->lfFaceName[length]) ++length;
    if (length) rr95_wide_to_acp(font->lfFaceName, length, plain.lfFaceName, LF_FACESIZE - 1);
    return CreateFontIndirectA(&plain);
}

HFONT WINAPI CreateFontW(int height, int width, int escapement, int orientation, int weight, DWORD italic, DWORD underline,
                         DWORD strike_out, DWORD charset, DWORD out_precision, DWORD clip_precision, DWORD quality,
                         DWORD pitch_and_family, LPCWSTR face)
{
    char *plain = kit_narrow(face, -1);
    HFONT font = CreateFontA(height, width, escapement, orientation, weight, italic, underline, strike_out, charset,
                             out_precision, clip_precision, quality, pitch_and_family, plain);
    kit_narrow_free(plain);
    return font;
}

int WINAPI GetObjectW(HANDLE object, int size, LPVOID out)
{
    if (GetObjectType(object) != OBJ_FONT) return GetObjectA(object, size, out);
    LOGFONTA plain;
    LOGFONTW font;
    if (!out) return sizeof font;
    if (GetObjectA(object, sizeof plain, &plain) != (int)sizeof plain || size < 0) return 0;
    memset(&font, 0, sizeof font);
    memcpy(&font, &plain, offsetof(LOGFONTA, lfFaceName));
    rr95_acp_to_wide(plain.lfFaceName, (int)strnlen(plain.lfFaceName, LF_FACESIZE - 1), font.lfFaceName, LF_FACESIZE - 1);
    size = min(size, (int)sizeof font);
    memcpy(out, &font, (size_t)size);
    return size;
}

/* The same atoms as those with plain names. A small number in place of a name stays what it is. */
static ATOM with_name(ATOM (WINAPI *call)(LPCSTR), LPCWSTR name)
{
    char *plain = kit_narrow(name, -1);
    ATOM atom = call(plain);
    kit_narrow_free(plain);
    return atom;
}
ATOM WINAPI GlobalAddAtomW(LPCWSTR name) { return with_name(GlobalAddAtomA, name); }
ATOM WINAPI GlobalFindAtomW(LPCWSTR name) { return with_name(GlobalFindAtomA, name); }
ATOM WINAPI AddAtomW(LPCWSTR name) { return with_name(AddAtomA, name); }
ATOM WINAPI FindAtomW(LPCWSTR name) { return with_name(FindAtomA, name); }

static UINT atom_name(UINT (WINAPI *call)(ATOM, LPSTR, int), ATOM atom, LPWSTR out, int size)
{
    char plain[1024]; /* a name has 255 letters at most */
    if (!out || size <= 0) return call(atom, NULL, 0);
    *out = 0;
    return call(atom, plain, sizeof plain) ? (UINT)kit_wide_copy(plain, out, size) : 0;
}
UINT WINAPI GlobalGetAtomNameW(ATOM atom, LPWSTR out, int size) { return atom_name(GlobalGetAtomNameA, atom, out, size); }
UINT WINAPI GetAtomNameW(ATOM atom, LPWSTR out, int size) { return atom_name(GetAtomNameA, atom, out, size); }
