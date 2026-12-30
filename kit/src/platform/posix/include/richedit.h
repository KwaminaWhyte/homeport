#ifndef _RICHEDIT_
#define _RICHEDIT_

/* The rich edit controls of riched32.dll (RICHEDIT), riched20.dll and msftedit.dll. */
#include <windows.h>

#define RICHEDIT_CLASS10A "RICHEDIT"
#define RICHEDIT_CLASSA "RichEdit20A"

#define EM_CANPASTE (WM_USER + 50)
#define EM_DISPLAYBAND (WM_USER + 51)
#define EM_EXGETSEL (WM_USER + 52)
#define EM_EXLIMITTEXT (WM_USER + 53)
#define EM_EXLINEFROMCHAR (WM_USER + 54)
#define EM_EXSETSEL (WM_USER + 55)
#define EM_FINDTEXT (WM_USER + 56)
#define EM_FORMATRANGE (WM_USER + 57)
#define EM_GETCHARFORMAT (WM_USER + 58)
#define EM_GETEVENTMASK (WM_USER + 59)
#define EM_GETOLEINTERFACE (WM_USER + 60)
#define EM_GETPARAFORMAT (WM_USER + 61)
#define EM_GETSELTEXT (WM_USER + 62)
#define EM_HIDESELECTION (WM_USER + 63)
#define EM_PASTESPECIAL (WM_USER + 64)
#define EM_REQUESTRESIZE (WM_USER + 65)
#define EM_SELECTIONTYPE (WM_USER + 66)
#define EM_SETBKGNDCOLOR (WM_USER + 67)
#define EM_SETCHARFORMAT (WM_USER + 68)
#define EM_SETEVENTMASK (WM_USER + 69)
#define EM_SETOLECALLBACK (WM_USER + 70)
#define EM_SETPARAFORMAT (WM_USER + 71)
#define EM_SETTARGETDEVICE (WM_USER + 72)
#define EM_STREAMIN (WM_USER + 73)
#define EM_STREAMOUT (WM_USER + 74)
#define EM_GETTEXTRANGE (WM_USER + 75)
#define EM_FINDWORDBREAK (WM_USER + 76)
#define EM_SETOPTIONS (WM_USER + 77)
#define EM_GETOPTIONS (WM_USER + 78)
#define EM_FINDTEXTEX (WM_USER + 79)
#define EM_SETUNDOLIMIT (WM_USER + 82)
#define EM_SETTEXTMODE (WM_USER + 89)
#define EM_GETTEXTMODE (WM_USER + 90)
#define EM_AUTOURLDETECT (WM_USER + 91)
#define EM_GETAUTOURLDETECT (WM_USER + 92)
#define EM_GETTEXTEX (WM_USER + 94)
#define EM_GETTEXTLENGTHEX (WM_USER + 95)
#define EM_SHOWSCROLLBAR (WM_USER + 96)
#define EM_SETTEXTEX (WM_USER + 97)
#define EM_FINDTEXTW (WM_USER + 123)
#define EM_FINDTEXTEXW (WM_USER + 124)

#define EN_MSGFILTER 0x0700
#define EN_REQUESTRESIZE 0x0701
#define EN_SELCHANGE 0x0702
#define ENM_NONE 0x00000000
#define ENM_CHANGE 0x00000001
#define ENM_UPDATE 0x00000002
#define ENM_KEYEVENTS 0x00010000
#define ENM_MOUSEEVENTS 0x00020000
#define ENM_SELCHANGE 0x00080000

#define ECOOP_SET 1
#define ECOOP_OR 2
#define ECOOP_AND 3
#define ECOOP_XOR 4

#define SF_TEXT 0x0001
#define SF_RTF 0x0002
#define SF_UNICODE 0x0010
#define SFF_PLAINRTF 0x4000
#define SFF_SELECTION 0x8000

#define SCF_DEFAULT 0x0000
#define SCF_SELECTION 0x0001
#define SCF_WORD 0x0002
#define SCF_ALL 0x0004

#define CFM_BOLD 0x00000001
#define CFM_ITALIC 0x00000002
#define CFM_UNDERLINE 0x00000004
#define CFM_STRIKEOUT 0x00000008
#define CFM_CHARSET 0x08000000
#define CFM_FACE 0x20000000
#define CFM_COLOR 0x40000000
#define CFM_SIZE 0x80000000
#define CFE_BOLD CFM_BOLD
#define CFE_ITALIC CFM_ITALIC
#define CFE_UNDERLINE CFM_UNDERLINE
#define CFE_STRIKEOUT CFM_STRIKEOUT
#define CFE_AUTOCOLOR 0x40000000

#define PFM_ALIGNMENT 0x00000008
#define PFA_LEFT 1

#define FR_DOWN 0x00000001
#define FR_WHOLEWORD 0x00000002
#define FR_MATCHCASE 0x00000004
#define SEL_EMPTY 0
#define SEL_TEXT 1
#define SEL_MULTICHAR 4
#define TM_PLAINTEXT 1
#define TM_RICHTEXT 2
#define GTL_USECRLF 1
#define GTL_NUMBYTES 16
#define GT_USECRLF 1
#define GT_SELECTION 2
#define ST_SELECTION 2

/* With a 64-bit pointer inside, these are packed in fours. */
#pragma pack(push, 4)
typedef DWORD (CALLBACK *EDITSTREAMCALLBACK)(DWORD_PTR cookie, LPBYTE buffer, LONG size, LONG *done);
typedef struct _editstream { DWORD_PTR dwCookie; DWORD dwError; EDITSTREAMCALLBACK pfnCallback; } EDITSTREAM;
typedef struct _charrange { LONG cpMin, cpMax; } CHARRANGE;
typedef struct _textrangea { CHARRANGE chrg; LPSTR lpstrText; } TEXTRANGEA;
typedef struct _textrangew { CHARRANGE chrg; LPWSTR lpstrText; } TEXTRANGEW;
typedef struct _findtexta { CHARRANGE chrg; LPCSTR lpstrText; } FINDTEXTA;
typedef struct _findtextexa { CHARRANGE chrg; LPCSTR lpstrText; CHARRANGE chrgText; } FINDTEXTEXA;
typedef struct _findtextexw { CHARRANGE chrg; LPCWSTR lpstrText; CHARRANGE chrgText; } FINDTEXTEXW;
typedef struct _charformata {
    UINT cbSize;
    DWORD dwMask, dwEffects;
    LONG yHeight, yOffset; /* in twentieths of a point */
    COLORREF crTextColor;
    BYTE bCharSet, bPitchAndFamily;
    char szFaceName[LF_FACESIZE];
} CHARFORMATA;
typedef struct _charformatw {
    UINT cbSize;
    DWORD dwMask, dwEffects;
    LONG yHeight, yOffset;
    COLORREF crTextColor;
    BYTE bCharSet, bPitchAndFamily;
    WCHAR szFaceName[LF_FACESIZE];
} CHARFORMATW;
typedef struct _paraformat {
    UINT cbSize;
    DWORD dwMask;
    WORD wNumbering, wReserved;
    LONG dxStartIndent, dxRightIndent, dxOffset;
    WORD wAlignment;
    SHORT cTabCount;
    LONG rgxTabs[32];
} PARAFORMAT;
typedef struct _msgfilter { NMHDR nmhdr; UINT msg; WPARAM wParam; LPARAM lParam; } MSGFILTER;
typedef struct _selchange { NMHDR nmhdr; CHARRANGE chrg; WORD seltyp; } SELCHANGE;
typedef struct _gettextex { DWORD cb, flags; UINT codepage; LPCSTR lpDefaultChar; LPBOOL lpUsedDefChar; } GETTEXTEX;
typedef struct _gettextlengthex { DWORD flags; UINT codepage; } GETTEXTLENGTHEX;
typedef struct _settextex { DWORD flags; UINT codepage; } SETTEXTEX;
#pragma pack(pop)

#endif
