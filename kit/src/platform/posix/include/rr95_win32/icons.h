#ifndef KIT_WIN32_ICONS_H
#define KIT_WIN32_ICONS_H

#include "gdi.h"
#include "user.h"

RR95_EXTERN_C_BEGIN

#define IDC_UPARROW MAKEINTRESOURCE(32516)
#define IDC_SIZENWSE MAKEINTRESOURCE(32642)
#define IDC_SIZENESW MAKEINTRESOURCE(32643)
#define IDC_SIZEWE MAKEINTRESOURCE(32644)
#define IDC_SIZENS MAKEINTRESOURCE(32645)
#define IDC_SIZEALL MAKEINTRESOURCE(32646)
#define IDC_NO MAKEINTRESOURCE(32648)
#define IDC_APPSTARTING MAKEINTRESOURCE(32650)
#define IDC_HELP MAKEINTRESOURCE(32651)
#define IDI_HAND MAKEINTRESOURCE(32513)
#define IDI_QUESTION MAKEINTRESOURCE(32514)
#define IDI_EXCLAMATION MAKEINTRESOURCE(32515)
#define IDI_ASTERISK MAKEINTRESOURCE(32516)
#define IDI_INFORMATION IDI_ASTERISK
#define IDI_WINLOGO MAKEINTRESOURCE(32517)

typedef struct _ICONINFO {
    BOOL fIcon;
    DWORD xHotspot;
    DWORD yHotspot;
    HBITMAP hbmMask;
    HBITMAP hbmColor;
} ICONINFO, *PICONINFO;

#define DI_MASK 0x0001
#define DI_IMAGE 0x0002
#define DI_NORMAL 0x0003
#define DI_COMPAT 0x0004
#define DI_DEFAULTSIZE 0x0008
BOOL WINAPI DrawIconEx(HDC dc, int x, int y, HICON icon, int width, int height, UINT step, HBRUSH brush, UINT flags);
BOOL WINAPI GetIconInfo(HICON icon, PICONINFO out);
HICON WINAPI CreateIconIndirect(PICONINFO from);
HICON WINAPI CreateIcon(HINSTANCE instance, int width, int height, BYTE planes, BYTE depth, const BYTE *clear, const BYTE *color);
HCURSOR WINAPI CreateCursor(HINSTANCE instance, int hot_x, int hot_y, int width, int height, const void *clear, const void *color);
HICON WINAPI CreateIconFromResource(PBYTE data, DWORD size, BOOL is_icon, DWORD version);
HICON WINAPI CreateIconFromResourceEx(PBYTE data, DWORD size, BOOL is_icon, DWORD version, int width, int height, UINT flags);
int WINAPI LookupIconIdFromDirectory(PBYTE group, BOOL is_icon);
int WINAPI LookupIconIdFromDirectoryEx(PBYTE group, BOOL is_icon, int width, int height, UINT flags);
HICON WINAPI CopyIcon(HICON icon);
#define CopyCursor(cursor) ((HCURSOR)CopyIcon((HICON)(cursor)))
HANDLE WINAPI CopyImage(HANDLE image, UINT type, int width, int height, UINT flags);
HCURSOR WINAPI LoadCursorFromFileA(LPCSTR name);

#define LR_MONOCHROME 0x0001
#define LR_COPYRETURNORG 0x0004
#define LR_COPYDELETEORG 0x0008
#define LR_LOADTRANSPARENT 0x0020
#define LR_VGACOLOR 0x0080
#define LR_LOADMAP3DCOLORS 0x1000
#define LR_CREATEDIBSECTION 0x2000

typedef struct tagCURSORINFO {
    DWORD cbSize;
    DWORD flags;
    HCURSOR hCursor;
    POINT ptScreenPos;
} CURSORINFO, *PCURSORINFO, *LPCURSORINFO;
#define CURSOR_SHOWING 0x0001
BOOL WINAPI GetCursorInfo(PCURSORINFO info);

#define DFC_CAPTION 1
#define DFC_MENU 2
#define DFC_SCROLL 3
#define DFC_BUTTON 4
#define DFCS_CAPTIONCLOSE 0x0000
#define DFCS_CAPTIONMIN 0x0001
#define DFCS_CAPTIONMAX 0x0002
#define DFCS_CAPTIONRESTORE 0x0003
#define DFCS_CAPTIONHELP 0x0004
#define DFCS_MENUARROW 0x0000
#define DFCS_MENUCHECK 0x0001
#define DFCS_MENUBULLET 0x0002
#define DFCS_SCROLLUP 0x0000
#define DFCS_SCROLLDOWN 0x0001
#define DFCS_SCROLLLEFT 0x0002
#define DFCS_SCROLLRIGHT 0x0003
#define DFCS_SCROLLCOMBOBOX 0x0005
#define DFCS_BUTTONCHECK 0x0000
#define DFCS_BUTTONRADIO 0x0004
#define DFCS_BUTTON3STATE 0x0008
#define DFCS_BUTTONPUSH 0x0010
#define DFCS_INACTIVE 0x0100
#define DFCS_PUSHED 0x0200
#define DFCS_CHECKED 0x0400
#define DFCS_ADJUSTRECT 0x2000
#define DFCS_FLAT 0x4000
#define DFCS_MONO 0x8000
BOOL WINAPI DrawFrameControl(HDC dc, LPRECT rect, UINT kind, UINT state);

#define LoadCursorFromFile LoadCursorFromFileA

RR95_EXTERN_C_END

#endif
