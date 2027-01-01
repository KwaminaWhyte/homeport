#ifndef KIT_WIN32_WINDOW_MORE_H
#define KIT_WIN32_WINDOW_MORE_H

/* The windows among themselves, their properties, scroll bars and carets, and the menus that a program builds itself. */
#include "menus.h"
#include "user_more.h"

RR95_EXTERN_C_BEGIN

#define SWP_NOCOPYBITS 0x0100
#define SWP_NOSENDCHANGING 0x0400
#define SWP_DEFERERASE 0x2000
#define SWP_ASYNCWINDOWPOS 0x4000

#define GW_HWNDLAST 1
#define GW_HWNDPREV 3
#define GW_OWNER 4
#define GA_PARENT 1
#define GA_ROOT 2
#define GA_ROOTOWNER 3
#define CWP_ALL 0x0000
#define CWP_SKIPINVISIBLE 0x0001
#define CWP_SKIPDISABLED 0x0002
#define CWP_SKIPTRANSPARENT 0x0004
HWND WINAPI GetWindow(HWND hwnd, UINT which);
HWND WINAPI GetTopWindow(HWND hwnd);
HWND WINAPI GetAncestor(HWND hwnd, UINT which);
BOOL WINAPI IsChild(HWND parent, HWND hwnd);
BOOL WINAPI BringWindowToTop(HWND hwnd);
BOOL WINAPI CloseWindow(HWND hwnd);
BOOL WINAPI EnumChildWindows(HWND parent, WNDENUMPROC proc, LPARAM lparam);
BOOL WINAPI EnumThreadWindows(DWORD thread, WNDENUMPROC proc, LPARAM lparam);
HWND WINAPI FindWindowExA(HWND parent, HWND after, LPCSTR class_name, LPCSTR title);
HWND WINAPI ChildWindowFromPoint(HWND parent, POINT at);
HWND WINAPI ChildWindowFromPointEx(HWND parent, POINT at, UINT flags);
BOOL WINAPI ShowOwnedPopups(HWND owner, BOOL show);
BOOL WINAPI IsWindowUnicode(HWND hwnd);
DWORD WINAPI GetMessagePos(void);
int WINAPI SetWindowRgn(HWND hwnd, HRGN region, BOOL redraw);
int WINAPI GetWindowRgn(HWND hwnd, HRGN region);
BOOL WINAPI ValidateRgn(HWND hwnd, HRGN region);
BOOL WINAPI InvalidateRgn(HWND hwnd, HRGN region, BOOL erase);
int WINAPI ExcludeUpdateRgn(HDC dc, HWND hwnd);
HDC WINAPI GetDCEx(HWND hwnd, HRGN clip, DWORD flags);
HWND WINAPI WindowFromDC(HDC dc);
BOOL WINAPI ScrollWindow(HWND hwnd, int dx, int dy, const RECT *rect, const RECT *clip);
#define SW_SCROLLCHILDREN 0x0001
#define SW_INVALIDATE 0x0002
#define SW_ERASE 0x0004
int WINAPI ScrollWindowEx(HWND hwnd, int dx, int dy, const RECT *rect, const RECT *clip, HRGN update, LPRECT box, UINT flags);
BOOL WINAPI GetClassInfoA(HINSTANCE instance, LPCSTR name, WNDCLASSA *out);

HDWP WINAPI BeginDeferWindowPos(int count);
HDWP WINAPI DeferWindowPos(HDWP list, HWND hwnd, HWND after, int x, int y, int width, int height, UINT flags);
BOOL WINAPI EndDeferWindowPos(HDWP list);

LRESULT WINAPI DefFrameProcA(HWND hwnd, HWND client, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT WINAPI DefMDIChildProcA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
BOOL WINAPI TranslateMDISysAccel(HWND client, LPMSG message);
LRESULT WINAPI DefDlgProcA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

typedef BOOL (CALLBACK *PROPENUMPROCA)(HWND, LPCSTR, HANDLE);
BOOL WINAPI SetPropA(HWND hwnd, LPCSTR name, HANDLE value);
HANDLE WINAPI GetPropA(HWND hwnd, LPCSTR name);
HANDLE WINAPI RemovePropA(HWND hwnd, LPCSTR name);
int WINAPI EnumPropsA(HWND hwnd, PROPENUMPROCA proc);

#define SB_LINEUP 0
#define SB_LINELEFT 0
#define SB_LINEDOWN 1
#define SB_LINERIGHT 1
#define SB_PAGEUP 2
#define SB_PAGELEFT 2
#define SB_PAGEDOWN 3
#define SB_PAGERIGHT 3
#define SB_THUMBPOSITION 4
#define SB_THUMBTRACK 5
#define SB_TOP 6
#define SB_LEFT 6
#define SB_BOTTOM 7
#define SB_RIGHT 7
#define SB_ENDSCROLL 8
#define SBM_SETPOS 0x00E0
#define SBM_GETPOS 0x00E1
#define SBM_SETRANGE 0x00E2
#define SBM_GETRANGE 0x00E3
#define SBM_ENABLE_ARROWS 0x00E4
#define SBM_SETRANGEREDRAW 0x00E6
#define SBM_SETSCROLLINFO 0x00E9
#define SBM_GETSCROLLINFO 0x00EA
#define SBS_HORZ 0x0000
#define SBS_VERT 0x0001
#define ESB_ENABLE_BOTH 0x0000
#define ESB_DISABLE_LTUP 0x0001
#define ESB_DISABLE_RTDN 0x0002
#define ESB_DISABLE_BOTH 0x0003
BOOL WINAPI GetScrollInfo(HWND hwnd, int bar, LPSCROLLINFO info);
int WINAPI GetScrollPos(HWND hwnd, int bar);
BOOL WINAPI SetScrollRange(HWND hwnd, int bar, int least, int most, BOOL redraw);
BOOL WINAPI GetScrollRange(HWND hwnd, int bar, LPINT least, LPINT most);
BOOL WINAPI ShowScrollBar(HWND hwnd, int bar, BOOL show);
BOOL WINAPI EnableScrollBar(HWND hwnd, UINT bar, UINT arrows);

BOOL WINAPI CreateCaret(HWND hwnd, HBITMAP bitmap, int width, int height);
BOOL WINAPI DestroyCaret(void);
BOOL WINAPI SetCaretPos(int x, int y);
BOOL WINAPI GetCaretPos(LPPOINT at);
BOOL WINAPI ShowCaret(HWND hwnd);
BOOL WINAPI HideCaret(HWND hwnd);
UINT WINAPI GetCaretBlinkTime(void);
BOOL WINAPI SetCaretBlinkTime(UINT milliseconds);

/* Menus */
#define MF_BITMAP 0x0004
#define MF_MENUBARBREAK 0x0020
#define MF_MENUBREAK 0x0040
#define MF_HILITE 0x0080
#define MF_OWNERDRAW 0x0100
#define MF_USECHECKBITMAPS 0x0200
#define MF_CHANGE 0x0080
#define MF_APPEND 0x0100
#define MF_DELETE 0x0200
#define MF_REMOVE 0x1000
#define MF_DEFAULT 0x1000
#define MFT_STRING 0x0000
#define MFT_BITMAP 0x0004
#define MFT_MENUBARBREAK 0x0020
#define MFT_MENUBREAK 0x0040
#define MFT_OWNERDRAW 0x0100
#define MFT_RADIOCHECK 0x0200
#define MFT_SEPARATOR 0x0800
#define MFS_GRAYED 0x0003
#define MFS_DISABLED MFS_GRAYED
#define MFS_CHECKED 0x0008
#define MFS_HILITE 0x0080
#define MFS_DEFAULT 0x1000
#define MIIM_STATE 0x0001
#define MIIM_ID 0x0002
#define MIIM_SUBMENU 0x0004
#define MIIM_CHECKMARKS 0x0008
#define MIIM_TYPE 0x0010
#define MIIM_DATA 0x0020
#define MIIM_STRING 0x0040
#define MIIM_BITMAP 0x0080
#define MIIM_FTYPE 0x0100
typedef struct tagMENUITEMINFOA {
    UINT cbSize;
    UINT fMask;
    UINT fType;
    UINT fState;
    UINT wID;
    HMENU hSubMenu;
    HBITMAP hbmpChecked;
    HBITMAP hbmpUnchecked;
    ULONG_PTR dwItemData;
    LPSTR dwTypeData;
    UINT cch;
    HBITMAP hbmpItem;
} MENUITEMINFOA, *LPMENUITEMINFOA, MENUITEMINFO, *LPMENUITEMINFO;
typedef const MENUITEMINFOA *LPCMENUITEMINFOA;
HMENU WINAPI CreateMenu(void);
HMENU WINAPI CreatePopupMenu(void);
BOOL WINAPI IsMenu(HMENU menu);
BOOL WINAPI AppendMenuA(HMENU menu, UINT flags, UINT_PTR id, LPCSTR text);
BOOL WINAPI InsertMenuA(HMENU menu, UINT where, UINT flags, UINT_PTR id, LPCSTR text);
BOOL WINAPI ModifyMenuA(HMENU menu, UINT which, UINT flags, UINT_PTR id, LPCSTR text);
BOOL WINAPI RemoveMenu(HMENU menu, UINT which, UINT flags);
BOOL WINAPI InsertMenuItemA(HMENU menu, UINT where, BOOL by_position, LPCMENUITEMINFOA info);
BOOL WINAPI SetMenuItemInfoA(HMENU menu, UINT which, BOOL by_position, LPCMENUITEMINFOA info);
BOOL WINAPI GetMenuItemInfoA(HMENU menu, UINT which, BOOL by_position, LPMENUITEMINFOA info);
UINT WINAPI GetMenuItemID(HMENU menu, int position);
BOOL WINAPI GetMenuItemRect(HWND hwnd, HMENU menu, UINT which, LPRECT out);
int WINAPI GetMenuStringA(HMENU menu, UINT which, LPSTR out, int size, UINT flags);
BOOL WINAPI SetMenuDefaultItem(HMENU menu, UINT which, UINT by_position);
UINT WINAPI GetMenuDefaultItem(HMENU menu, UINT by_position, UINT flags);
BOOL WINAPI CheckMenuRadioItem(HMENU menu, UINT first, UINT last, UINT chosen, UINT flags);
BOOL WINAPI SetMenuItemBitmaps(HMENU menu, UINT which, UINT flags, HBITMAP unchecked, HBITMAP checked);
LONG WINAPI GetMenuCheckMarkDimensions(void);
BOOL WINAPI HiliteMenuItem(HWND hwnd, HMENU menu, UINT which, UINT flags);

/* Keyboard layouts: one, whose text SDL has already made */
#define HKL_PREV 0
#define HKL_NEXT 1
int WINAPI GetKeyboardType(int which);
HKL WINAPI LoadKeyboardLayoutA(LPCSTR name, UINT flags);
HKL WINAPI LoadKeyboardLayoutW(LPCWSTR name, UINT flags);
BOOL WINAPI GetKeyboardLayoutNameW(LPWSTR name);
HKL WINAPI ActivateKeyboardLayout(HKL layout, UINT flags);
BOOL WINAPI UnloadKeyboardLayout(HKL layout);
int WINAPI GetKeyboardLayoutList(int size, HKL *out);
UINT WINAPI MapVirtualKeyExA(UINT code, UINT type, HKL layout);
int WINAPI ToAsciiEx(UINT key, UINT scan, const BYTE *state, LPWORD out, UINT flags, HKL layout);
int WINAPI ToUnicode(UINT key, UINT scan, const BYTE *state, LPWSTR out, int size, UINT flags);
SHORT WINAPI VkKeyScanA(CHAR text);
SHORT WINAPI VkKeyScanExA(CHAR text, HKL layout);
BOOL WINAPI RegisterHotKey(HWND hwnd, int id, UINT modifiers, UINT key);
BOOL WINAPI UnregisterHotKey(HWND hwnd, int id);
BOOL WINAPI SwapMouseButton(BOOL swap);
BOOL WINAPI WinHelpA(HWND hwnd, LPCSTR file, UINT command, ULONG_PTR data);
BOOL WINAPI CharToOemA(LPCSTR in, LPSTR out);
BOOL WINAPI OemToCharA(LPCSTR in, LPSTR out);
BOOL WINAPI CharToOemBuffA(LPCSTR in, LPSTR out, DWORD count);
BOOL WINAPI OemToCharBuffA(LPCSTR in, LPSTR out, DWORD count);
BOOL WINAPI CharToOemW(LPCWSTR in, LPSTR out);
BOOL WINAPI OemToCharW(LPCSTR in, LPWSTR out);
DWORD WINAPI GetInputState(void);
DWORD WINAPI GetDialogBaseUnits(void);

/* The PC: window/odds.c */
LONG WINAPI RegQueryInfoKeyA(HKEY key, LPSTR class_name, LPDWORD class_size, LPDWORD reserved, LPDWORD keys, LPDWORD longest_key, LPDWORD longest_class, LPDWORD values,
                             LPDWORD longest_name, LPDWORD largest_value, LPDWORD security, PFILETIME written);
LONG WINAPI RegQueryInfoKeyW(HKEY key, LPWSTR class_name, LPDWORD class_size, LPDWORD reserved, LPDWORD keys, LPDWORD longest_key, LPDWORD longest_class, LPDWORD values,
                             LPDWORD longest_name, LPDWORD largest_value, LPDWORD security, PFILETIME written);
#define RegQueryInfoKey RegQueryInfoKeyA
BOOL WINAPI FileTimeToDosDateTime(const FILETIME *time, LPWORD date, LPWORD clock);
BOOL WINAPI DosDateTimeToFileTime(WORD date, WORD clock, LPFILETIME time);
typedef struct _SYSTEM_POWER_STATUS {
    BYTE ACLineStatus, BatteryFlag, BatteryLifePercent, SystemStatusFlag;
    DWORD BatteryLifeTime, BatteryFullLifeTime;
} SYSTEM_POWER_STATUS, *LPSYSTEM_POWER_STATUS;
BOOL WINAPI GetSystemPowerStatus(LPSYSTEM_POWER_STATUS out);

#define FindWindowEx FindWindowExA
#define GetClassInfo GetClassInfoA
#define SetProp SetPropA
#define GetProp GetPropA
#define RemoveProp RemovePropA
#define AppendMenu AppendMenuA
#define InsertMenu InsertMenuA
#define ModifyMenu ModifyMenuA
#define InsertMenuItem InsertMenuItemA
#define SetMenuItemInfo SetMenuItemInfoA
#define GetMenuItemInfo GetMenuItemInfoA
#define GetMenuString GetMenuStringA
#define LoadKeyboardLayout LoadKeyboardLayoutA
#define VkKeyScan VkKeyScanA
#define CharToOem CharToOemA
#define OemToChar OemToCharA

RR95_EXTERN_C_END

#endif
