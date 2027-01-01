/* What a program asks about the keyboard itself: its kind, its layouts and what its keys are called. There is one layout, US English,
 * as SDL has already used the player's own for the text that comes in. */
#include "window.h"
#include "../platform/posix/internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define US_ENGLISH ((HKL)(uintptr_t)0x04090409)

/* An enhanced one with 101 or 102 keys and 12 function keys. */
int WINAPI GetKeyboardType(int which)
{
    if (which < 0 || which > 2) SetLastError(ERROR_INVALID_PARAMETER);
    return which == 0 ? 4 : which == 2 ? 12 : 0;
}

HKL WINAPI GetKeyboardLayout(DWORD thread) { (void)thread; return US_ENGLISH; }

/* Windows gives the one it has when it cannot find another. */
HKL WINAPI LoadKeyboardLayoutA(LPCSTR name, UINT flags)
{
    (void)flags;
    if (!name) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    if (strtoul(name, NULL, 16) != 0x409) kit_trace("keyboard", "the layout %s is not here: US English in its place", name);
    return US_ENGLISH;
}

HKL WINAPI LoadKeyboardLayoutW(LPCWSTR name, UINT flags)
{
    char plain[9] = ""; /* eight digits */
    if (name) WideCharToMultiByte(CP_ACP, 0, name, -1, plain, sizeof plain, NULL, NULL);
    return LoadKeyboardLayoutA(name ? plain : NULL, flags);
}

BOOL WINAPI GetKeyboardLayoutNameW(LPWSTR name)
{
    char plain[9] = "";
    return name && GetKeyboardLayoutNameA(plain) && MultiByteToWideChar(CP_ACP, 0, plain, -1, name, sizeof plain) > 0;
}

HKL WINAPI ActivateKeyboardLayout(HKL layout, UINT flags)
{
    (void)flags;
    if ((uintptr_t)layout > HKL_NEXT && layout != US_ENGLISH) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    return US_ENGLISH;
}

BOOL WINAPI UnloadKeyboardLayout(HKL layout) { (void)layout; return SetLastError(ERROR_INVALID_PARAMETER), FALSE; } /* nobody can take away the last */

int WINAPI GetKeyboardLayoutList(int size, HKL *out)
{
    if (size > 0 && out) *out = US_ENGLISH;
    return 1;
}

UINT WINAPI MapVirtualKeyExA(UINT code, UINT type, HKL layout) { (void)layout; return MapVirtualKeyA(code, type); }
int WINAPI ToAsciiEx(UINT key, UINT scan, const BYTE *state, LPWORD out, UINT flags, HKL layout) { (void)layout; return ToAscii(key, scan, state, out, flags); }

int WINAPI ToUnicode(UINT key, UINT scan, const BYTE *state, LPWSTR out, int size, UINT flags)
{
    WORD text = 0;
    int count = scan & 0x8000 ? 0 : ToAscii(key, scan, state, &text, flags);
    if (count <= 0 || !out || size < 1) return 0;
    out[0] = (WCHAR)text;
    if (size > 1) out[1] = 0;
    return 1;
}

/* The key in the low byte and in the high one 1 for Shift and 2 for Control. */
SHORT WINAPI VkKeyScanA(CHAR text)
{
    for (int shift = 0; shift < 2; ++shift) {
        for (UINT key = VK_BACK; key <= VK_OEM_7; ++key) {
            BYTE state[256] = {0};
            WORD made = 0;
            state[VK_SHIFT] = shift ? 0x80 : 0;
            if (key >= VK_NUMPAD0 && key <= VK_DIVIDE) continue;
            if (ToAscii(key, 0, state, &made, 0) == 1 && (CHAR)made == text) return (SHORT)(key | (UINT)shift << 8);
        }
    }
    if (text > 0 && text <= 26) return (SHORT)(0x200 | ('A' + text - 1));
    return -1;
}
SHORT WINAPI VkKeyScanExA(CHAR text, HKL layout) { (void)layout; return VkKeyScanA(text); }

/* The names that Windows' US layout has, by scan code. */
int WINAPI GetKeyNameTextA(LONG lparam, LPSTR out, int size)
{
    static const char *const names[] = {[1] = "Esc", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "Backspace", "Tab", "Q", "W", "E", "R", "T",
        "Y", "U", "I", "O", "P", "[", "]", "Enter", "Ctrl", "A", "S", "D", "F", "G", "H", "J", "K", "L", ";", "'", "`", "Shift", "\\", "Z", "X", "C", "V",
        "B", "N", "M", ",", ".", "/", "Right Shift", "Num *", "Alt", "Space", "Caps Lock", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10",
        "Pause", "Scroll Lock", "Num 7", "Num 8", "Num 9", "Num -", "Num 4", "Num 5", "Num 6", "Num +", "Num 1", "Num 2", "Num 3", "Num 0", "Num Del",
        "Sys Req", [0x56] = "\\", "F11", "F12"};
    static const struct { BYTE scan; const char *name; } extended[] = {{0x1c, "Num Enter"}, {0x1d, "Right Ctrl"}, {0x35, "Num /"}, {0x37, "Prnt Scrn"},
        {0x38, "Right Alt"}, {0x45, "Num Lock"}, {0x46, "Break"}, {0x47, "Home"}, {0x48, "Up"}, {0x49, "Page Up"}, {0x4b, "Left"}, {0x4d, "Right"},
        {0x4f, "End"}, {0x50, "Down"}, {0x51, "Page Down"}, {0x52, "Insert"}, {0x53, "Delete"}, {0x5b, "Left Windows"}, {0x5c, "Right Windows"},
        {0x5d, "Application"}};
    UINT scan = (UINT)lparam >> 16 & 0xff;
    const char *name = NULL;
    bool either = lparam & 1 << 25; /* the program does not care whether it is the left or the right one */
    if (lparam & 1 << 24) {
        for (size_t i = 0; i < SDL_arraysize(extended); ++i) {
            if (extended[i].scan == scan) name = extended[i].name;
        }
        if (either && (scan == 0x1d || scan == 0x38)) name = names[scan];
    } else if (scan < SDL_arraysize(names)) name = either && scan == 0x36 ? names[0x2a] : names[scan];
    if (!out || size <= 0 || !name) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    snprintf(out, (size_t)size, "%s", name);
    return (int)strlen(out);
}

/* Keys that work while another program is in front belong to the Mac. */
BOOL WINAPI RegisterHotKey(HWND hwnd, int id, UINT modifiers, UINT key)
{
    (void)hwnd, (void)id;
    kit_trace("keyboard", "the hot key 0x%x with 0x%x is the Mac's", key, modifiers);
    return SetLastError(ERROR_HOTKEY_ALREADY_REGISTERED), FALSE;
}
BOOL WINAPI UnregisterHotKey(HWND hwnd, int id) { (void)hwnd, (void)id; return SetLastError(ERROR_HOTKEY_NOT_REGISTERED), FALSE; }

/* The Mac decides which button is which: the program is told that nothing was swapped, and it stays so. */
BOOL WINAPI SwapMouseButton(BOOL swap) { (void)swap; return FALSE; }

/* Windows' own help program is not here. */
BOOL WINAPI WinHelpA(HWND hwnd, LPCSTR file, UINT command, ULONG_PTR data)
{
    enum { HELP_QUIT = 2 };
    (void)hwnd, (void)data;
    if (command == HELP_QUIT) return TRUE;
    kit_trace("help", "no help program for %s", file ? file : "?");
    return SetLastError(ERROR_FILE_NOT_FOUND), FALSE;
}

BOOL WINAPI ExitWindowsEx(UINT flags, DWORD reason) { (void)flags, (void)reason; return SetLastError(ERROR_PRIVILEGE_NOT_HELD), FALSE; }

/* The system font's average width and height, for templates in dialog units. */
DWORD WINAPI GetDialogBaseUnits(void) { return MAKELONG(8, 16); }

static BOOL between(UINT from, UINT to, LPCSTR in, LPSTR out, DWORD count)
{
    if (!in || !out) return FALSE;
    for (DWORD i = 0; i < count;) {
        WCHAR wide;
        const int size = kit_letter_size(in + i, (int)(count - i)); /* the pages for letters of two bytes are the same on both sides */
        char letter[2] = {in[i], size > 1 ? in[i + 1] : 0};
        if (size == 1 && in[i] & 0x80 && MultiByteToWideChar(from, 0, in + i, 1, &wide, 1) == 1 && WideCharToMultiByte(to, 0, &wide, 1, letter, 1, NULL, NULL) != 1) letter[0] = '?';
        memcpy(out + i, letter, (size_t)size), i += (DWORD)size;
    }
    return TRUE;
}
BOOL WINAPI CharToOemBuffA(LPCSTR in, LPSTR out, DWORD count) { return between(CP_ACP, CP_OEMCP, in, out, count); }
BOOL WINAPI OemToCharBuffA(LPCSTR in, LPSTR out, DWORD count) { return between(CP_OEMCP, CP_ACP, in, out, count); }
BOOL WINAPI CharToOemA(LPCSTR in, LPSTR out) { return in && CharToOemBuffA(in, out, (DWORD)strlen(in) + 1); }
BOOL WINAPI OemToCharA(LPCSTR in, LPSTR out) { return in && OemToCharBuffA(in, out, (DWORD)strlen(in) + 1); }
BOOL WINAPI CharToOemW(LPCWSTR in, LPSTR out) { return in && out && WideCharToMultiByte(CP_OEMCP, 0, in, -1, out, WideCharToMultiByte(CP_OEMCP, 0, in, -1, NULL, 0, NULL, NULL), NULL, NULL) > 0; }
BOOL WINAPI OemToCharW(LPCSTR in, LPWSTR out) { return in && out && MultiByteToWideChar(CP_OEMCP, 0, in, -1, out, MultiByteToWideChar(CP_OEMCP, 0, in, -1, NULL, 0)) > 0; }
