#ifndef _INC_COMMCTRL
#define _INC_COMMCTRL

#include <windows.h>

RR95_EXTERN_C_BEGIN

void WINAPI InitCommonControls(void);
typedef struct tagINITCOMMONCONTROLSEX {
    DWORD dwSize;
    DWORD dwICC;
} INITCOMMONCONTROLSEX, *LPINITCOMMONCONTROLSEX;
BOOL WINAPI InitCommonControlsEx(const INITCOMMONCONTROLSEX *controls);
#define ICC_LISTVIEW_CLASSES 0x00000001
#define ICC_TREEVIEW_CLASSES 0x00000002
#define ICC_BAR_CLASSES 0x00000004
#define ICC_TAB_CLASSES 0x00000008
#define ICC_UPDOWN_CLASS 0x00000010
#define ICC_PROGRESS_CLASS 0x00000020
#define ICC_WIN95_CLASSES 0x000000FF
#define ICC_STANDARD_CLASSES 0x00004000

#define TRACKBAR_CLASSA "msctls_trackbar32"
#define TRACKBAR_CLASS TRACKBAR_CLASSA
#define WC_LISTVIEWA "SysListView32"
#ifdef UNICODE
#define WC_LISTVIEW L"SysListView32"
#else
#define WC_LISTVIEW WC_LISTVIEWA
#endif
#define LVS_ICON 0x0000
#define LVS_REPORT 0x0001
#define LVS_SMALLICON 0x0002
#define LVS_LIST 0x0003
#define LVS_TYPEMASK 0x0003
#define LVS_SINGLESEL 0x0004
#define LVS_SHOWSELALWAYS 0x0008
#define LVS_SHAREIMAGELISTS 0x0040
#define LVS_NOLABELWRAP 0x0080
#define LVS_AUTOARRANGE 0x0100
#define LVS_ALIGNLEFT 0x0800
#define LVS_OWNERDATA 0x1000
#define LVS_NOSCROLL 0x2000
#define LVS_NOCOLUMNHEADER 0x4000
#define LVS_NOSORTHEADER 0x8000
#define LVS_EX_GRIDLINES 0x00000001
#define LVS_EX_CHECKBOXES 0x00000004
#define LVS_EX_FULLROWSELECT 0x00000020
#define TBS_AUTOTICKS 0x0001
#define TBS_VERT 0x0002
#define TBS_HORZ 0x0000
#define TBS_BOTH 0x0008
#define TBS_ENABLESELRANGE 0x0020
#define TBM_GETPOS (WM_USER)
#define TBM_GETRANGEMIN (WM_USER + 1)
#define TBM_GETRANGEMAX (WM_USER + 2)
#define TBM_SETTIC (WM_USER + 4)
#define TBM_SETPOS (WM_USER + 5)
#define TBM_SETRANGE (WM_USER + 6)
#define TBM_SETRANGEMIN (WM_USER + 7)
#define TBM_SETRANGEMAX (WM_USER + 8)
#define TBM_SETSEL (WM_USER + 10)
#define TBM_SETTICFREQ (WM_USER + 20)
#define TBM_SETPAGESIZE (WM_USER + 21)
#define TBM_SETLINESIZE (WM_USER + 23)
#define WC_TABCONTROLA "SysTabControl32"
#ifndef UNICODE
#define WC_TABCONTROL WC_TABCONTROLA
#endif
typedef struct tagTCITEMA {
    UINT mask;
    DWORD dwState;
    DWORD dwStateMask;
    LPSTR pszText;
    int cchTextMax;
    int iImage;
    LPARAM lParam;
} TCITEMA, *LPTCITEMA;
#define TCIF_TEXT 0x0001
#define TCIF_PARAM 0x0008
#define TCM_FIRST 0x1300
#define TCM_GETITEMCOUNT (TCM_FIRST + 4)
#define TCM_GETITEMA (TCM_FIRST + 5)
#define TCM_SETITEMA (TCM_FIRST + 6)
#define TCM_INSERTITEMA (TCM_FIRST + 7)
#define TCM_DELETEALLITEMS (TCM_FIRST + 9)
#define TCM_GETCURSEL (TCM_FIRST + 11)
#define TCM_SETCURSEL (TCM_FIRST + 12)
#define TCM_ADJUSTRECT (TCM_FIRST + 40)
#define TCN_FIRST (0U - 550U)
#define TCN_SELCHANGE (TCN_FIRST - 1)
#define TCN_SELCHANGING (TCN_FIRST - 2)
#define PROGRESS_CLASSA "msctls_progress32"
#define PROGRESS_CLASS PROGRESS_CLASSA
#define PBM_SETRANGE (WM_USER + 1)
#define PBM_SETPOS (WM_USER + 2)
#define PBM_DELTAPOS (WM_USER + 3)
#define PBM_SETSTEP (WM_USER + 4)
#define PBM_STEPIT (WM_USER + 5)
#define PBM_SETRANGE32 (WM_USER + 6)
#define PBM_GETRANGE (WM_USER + 7)
#define PBM_GETPOS (WM_USER + 8)
#define PBM_SETBARCOLOR (WM_USER + 9)
#define PBM_GETSTEP (WM_USER + 13)
#define PBM_SETBKCOLOR 0x2001
#define PBS_SMOOTH 0x01
#define PBS_VERTICAL 0x04
typedef struct { int iLow, iHigh; } PBRANGE, *PPBRANGE;
#define TB_LINEUP 0
#define TB_LINEDOWN 1
#define TB_PAGEUP 2
#define TB_PAGEDOWN 3
#define TB_THUMBPOSITION 4
#define TB_THUMBTRACK 5
#define TB_TOP 6
#define TB_BOTTOM 7
#define TB_ENDTRACK 8

#define NM_FIRST (0U - 0U)
#define NM_OUTOFMEMORY (NM_FIRST - 1)
#define NM_CLICK (NM_FIRST - 2)
#define NM_DBLCLK (NM_FIRST - 3)
#define NM_RETURN (NM_FIRST - 4)
#define NM_RCLICK (NM_FIRST - 5)
#define LVM_FIRST 0x1000
#define LVN_FIRST (0U - 100U)
#define LVM_GETIMAGELIST (LVM_FIRST + 2)
#define LVM_SETIMAGELIST (LVM_FIRST + 3)
#define LVSIL_NORMAL 0
#define LVSIL_SMALL 1
#define LVSIL_STATE 2
#define LVM_GETBKCOLOR (LVM_FIRST + 0)
#define LVM_SETBKCOLOR (LVM_FIRST + 1)
#define LVM_GETCALLBACKMASK (LVM_FIRST + 10)
#define LVM_SETCALLBACKMASK (LVM_FIRST + 11)
#define LVM_GETITEMRECT (LVM_FIRST + 14)
#define LVM_SETITEMPOSITION (LVM_FIRST + 15)
#define LVM_GETITEMPOSITION (LVM_FIRST + 16)
#define LVM_HITTEST (LVM_FIRST + 18)
#define LVM_ARRANGE (LVM_FIRST + 22)
#define LVM_GETCOLUMNA (LVM_FIRST + 25)
#define LVM_SETCOLUMNA (LVM_FIRST + 26)
#define LVM_DELETECOLUMN (LVM_FIRST + 28)
#define LVM_GETTEXTCOLOR (LVM_FIRST + 35)
#define LVM_SETTEXTCOLOR (LVM_FIRST + 36)
#define LVM_GETTEXTBKCOLOR (LVM_FIRST + 37)
#define LVM_SETTEXTBKCOLOR (LVM_FIRST + 38)
#define LVM_GETTOPINDEX (LVM_FIRST + 39)
#define LVM_GETCOUNTPERPAGE (LVM_FIRST + 40)
#define LVM_UPDATE (LVM_FIRST + 42)
#define LVM_SETITEMCOUNT (LVM_FIRST + 47)
#define LVM_SETITEMPOSITION32 (LVM_FIRST + 49)
#define LVM_GETITEMSPACING (LVM_FIRST + 51)
#define LVM_SETICONSPACING (LVM_FIRST + 53)
#define LVM_SUBITEMHITTEST (LVM_FIRST + 57)
#define LVM_GETCOLUMNW (LVM_FIRST + 95)
#define LVM_SETCOLUMNW (LVM_FIRST + 96)
#define LVIR_BOUNDS 0
#define LVIR_ICON 1
#define LVIR_LABEL 2
#define LVIR_SELECTBOUNDS 3
#define LVHT_NOWHERE 0x0001
#define LVHT_ONITEMICON 0x0002
#define LVHT_ONITEMLABEL 0x0004
#define LVHT_ONITEMSTATEICON 0x0008
#define LVHT_ONITEM (LVHT_ONITEMICON | LVHT_ONITEMLABEL | LVHT_ONITEMSTATEICON)
#define LVM_GETITEMCOUNT (LVM_FIRST + 4)
#define LVM_SETITEMA (LVM_FIRST + 6)
#define LVM_INSERTITEMA (LVM_FIRST + 7)
#define LVM_DELETEITEM (LVM_FIRST + 8)
#define LVM_DELETEALLITEMS (LVM_FIRST + 9)
#define LVM_GETNEXTITEM (LVM_FIRST + 12)
#define LVM_FINDITEMA (LVM_FIRST + 13)
#define LVM_ENSUREVISIBLE (LVM_FIRST + 19)
#define LVM_REDRAWITEMS (LVM_FIRST + 21)
#define LVM_INSERTCOLUMNA (LVM_FIRST + 27)
#define LVM_SETITEMSTATE (LVM_FIRST + 43)
#define LVM_SORTITEMS (LVM_FIRST + 48)
#define LVM_SETEXTENDEDLISTVIEWSTYLE (LVM_FIRST + 54)
#define LVM_GETITEMA (LVM_FIRST + 5)
#define LVM_GETCOLUMNWIDTH (LVM_FIRST + 29)
#define LVM_SETCOLUMNWIDTH (LVM_FIRST + 30)
#define LVSCW_AUTOSIZE (-1)
#define LVSCW_AUTOSIZE_USEHEADER (-2)
#define LVM_GETITEMSTATE (LVM_FIRST + 44)
#define LVM_GETITEMTEXTA (LVM_FIRST + 45)
#define LVM_SETITEMTEXTA (LVM_FIRST + 46)
#define LVM_GETSELECTEDCOUNT (LVM_FIRST + 50)
#define LVM_GETEXTENDEDLISTVIEWSTYLE (LVM_FIRST + 55)
#define LVM_GETITEMW (LVM_FIRST + 75)
#define LVM_SETITEMW (LVM_FIRST + 76)
#define LVM_INSERTITEMW (LVM_FIRST + 77)
#define LVM_INSERTCOLUMNW (LVM_FIRST + 97)
#define LVM_GETITEMTEXTW (LVM_FIRST + 115)
#define LVM_SETITEMTEXTW (LVM_FIRST + 116)
#ifdef UNICODE
#define LVM_GETITEM LVM_GETITEMW
#define LVM_SETITEM LVM_SETITEMW
#define LVM_INSERTITEM LVM_INSERTITEMW
#define LVM_INSERTCOLUMN LVM_INSERTCOLUMNW
#define LVM_GETITEMTEXT LVM_GETITEMTEXTW
#define LVM_SETITEMTEXT LVM_SETITEMTEXTW
#else
#define LVM_GETITEM LVM_GETITEMA
#define LVM_SETITEM LVM_SETITEMA
#define LVM_INSERTITEM LVM_INSERTITEMA
#define LVM_FINDITEM LVM_FINDITEMA
#define LVM_INSERTCOLUMN LVM_INSERTCOLUMNA
#define LVM_GETITEMTEXT LVM_GETITEMTEXTA
#define LVM_SETITEMTEXT LVM_SETITEMTEXTA
#endif
#define LVN_ITEMCHANGING (LVN_FIRST - 0)
#define LVN_ITEMCHANGED (LVN_FIRST - 1)
#define LVN_INSERTITEM (LVN_FIRST - 2)
#define LVN_DELETEITEM (LVN_FIRST - 3)
#define LVN_DELETEALLITEMS (LVN_FIRST - 4)
#define LVN_COLUMNCLICK (LVN_FIRST - 8)
#define LVN_GETDISPINFOA (LVN_FIRST - 50)
#define LVN_GETDISPINFOW (LVN_FIRST - 77)
#define LVN_GETDISPINFO LVN_GETDISPINFOA
#define LVN_ITEMACTIVATE (LVN_FIRST - 14)
#define LVN_KEYDOWN (LVN_FIRST - 55)
#define LVCF_FMT 0x0001
#define LVCF_WIDTH 0x0002
#define LVCF_TEXT 0x0004
#define LVCF_SUBITEM 0x0008
#define LVCFMT_LEFT 0x0000
#define LVCFMT_RIGHT 0x0001
#define LVCFMT_CENTER 0x0002
#define LVIF_TEXT 0x0001
#define LVIF_IMAGE 0x0002
#define LVIF_PARAM 0x0004
#define LVIF_STATE 0x0008
#define LVIF_DI_SETITEM 0x1000
#define I_IMAGECALLBACK (-1)
#define I_IMAGENONE (-2)
#define LVIS_FOCUSED 0x0001
#define LVIS_SELECTED 0x0002
#define LVIS_STATEIMAGEMASK 0xF000
#define LVFI_PARAM 0x0001
#define LVFI_STRING 0x0002
#define LVFI_PARTIAL 0x0008
#define LVFI_WRAP 0x0020
#define LVM_FINDITEMW (LVM_FIRST + 83)
#define LVNI_ALL 0x0000
#define LVNI_FOCUSED 0x0001
#define LVNI_SELECTED 0x0002
#define LPSTR_TEXTCALLBACKA ((LPSTR)-1L)
#define LPSTR_TEXTCALLBACK LPSTR_TEXTCALLBACKA

typedef struct tagLVCOLUMNA {
    UINT mask;
    int fmt;
    int cx;
    LPSTR pszText;
    int cchTextMax;
    int iSubItem;
    int iImage;
    int iOrder;
} LVCOLUMNA, *LPLVCOLUMNA;

typedef struct tagLVCOLUMNW {
    UINT mask;
    int fmt;
    int cx;
    LPWSTR pszText;
    int cchTextMax;
    int iSubItem;
    int iImage;
    int iOrder;
} LVCOLUMNW, *LPLVCOLUMNW;

typedef struct tagLVITEMA {
    UINT mask;
    int iItem;
    int iSubItem;
    UINT state;
    UINT stateMask;
    LPSTR pszText;
    int cchTextMax;
    int iImage;
    LPARAM lParam;
    int iIndent;
} LVITEMA, *LPLVITEMA;

typedef struct tagLVITEMW {
    UINT mask;
    int iItem;
    int iSubItem;
    UINT state;
    UINT stateMask;
    LPWSTR pszText;
    int cchTextMax;
    int iImage;
    LPARAM lParam;
    int iIndent;
} LVITEMW, *LPLVITEMW;

#ifdef UNICODE
typedef LVCOLUMNW LVCOLUMN, *LPLVCOLUMN, LV_COLUMN;
typedef LVITEMW LVITEM, *LPLVITEM, LV_ITEM;
#else
typedef LVCOLUMNA LVCOLUMN, *LPLVCOLUMN, LV_COLUMN;
typedef LVITEMA LVITEM, *LPLVITEM, LV_ITEM;
#endif

typedef struct tagLVFINDINFOA {
    UINT flags;
    LPCSTR psz;
    LPARAM lParam;
    POINT pt;
    UINT vkDirection;
} LVFINDINFOA, *LPFINDINFOA, LVFINDINFO, LV_FINDINFO;

typedef struct tagNMLISTVIEW {
    NMHDR hdr;
    int iItem;
    int iSubItem;
    UINT uNewState;
    UINT uOldState;
    UINT uChanged;
    POINT ptAction;
    LPARAM lParam;
} NMLISTVIEW, *LPNMLISTVIEW, NM_LISTVIEW;

typedef struct tagLVDISPINFO {
    NMHDR hdr;
    LVITEMA item;
} NMLVDISPINFOA, *LPNMLVDISPINFOA, NMLVDISPINFO, LV_DISPINFO;

typedef struct tagNMITEMACTIVATE {
    NMHDR hdr;
    int iItem;
    int iSubItem;
    UINT uNewState;
    UINT uOldState;
    UINT uChanged;
    POINT ptAction;
    LPARAM lParam;
    UINT uKeyFlags;
} NMITEMACTIVATE, *LPNMITEMACTIVATE;

#pragma pack(push, 1)
typedef struct tagLVKEYDOWN {
    NMHDR hdr;
    WORD wVKey;
    UINT flags;
} NMLVKEYDOWN, *LPNMLVKEYDOWN, LV_KEYDOWN;
#pragma pack(pop)

typedef struct tagLVHITTESTINFO {
    POINT pt;
    UINT flags;
    int iItem;
    int iSubItem;
} LVHITTESTINFO, *LPLVHITTESTINFO;

typedef int (CALLBACK *PFNLVCOMPARE)(LPARAM, LPARAM, LPARAM);

#define LISTVIEW_SEND(hwnd, message, w, l) SendMessage((hwnd), (message), (WPARAM)(w), (LPARAM)(l))
#define ListView_InsertColumn(hwnd, column, info) ((int)LISTVIEW_SEND(hwnd, LVM_INSERTCOLUMN, (int)(column), (const LV_COLUMN *)(info)))
#define ListView_SetColumnWidth(hwnd, column, width) ((BOOL)LISTVIEW_SEND(hwnd, LVM_SETCOLUMNWIDTH, (int)(column), MAKELPARAM(width, 0)))
#define ListView_GetColumnWidth(hwnd, column) ((int)LISTVIEW_SEND(hwnd, LVM_GETCOLUMNWIDTH, (int)(column), 0))
#define ListView_InsertItem(hwnd, item) ((int)LISTVIEW_SEND(hwnd, LVM_INSERTITEM, 0, (const LV_ITEM *)(item)))
#define ListView_SetItem(hwnd, item) ((BOOL)LISTVIEW_SEND(hwnd, LVM_SETITEM, 0, (const LV_ITEM *)(item)))
#define ListView_GetItem(hwnd, item) ((BOOL)LISTVIEW_SEND(hwnd, LVM_GETITEM, 0, (LV_ITEM *)(item)))
#define ListView_DeleteItem(hwnd, index) ((BOOL)LISTVIEW_SEND(hwnd, LVM_DELETEITEM, (int)(index), 0))
#define ListView_DeleteAllItems(hwnd) ((BOOL)LISTVIEW_SEND(hwnd, LVM_DELETEALLITEMS, 0, 0))
#define ListView_GetItemCount(hwnd) ((int)LISTVIEW_SEND(hwnd, LVM_GETITEMCOUNT, 0, 0))
#define ListView_GetNextItem(hwnd, index, flags) ((int)LISTVIEW_SEND(hwnd, LVM_GETNEXTITEM, (int)(index), MAKELPARAM((flags), 0)))
#define ListView_GetSelectedCount(hwnd) ((UINT)LISTVIEW_SEND(hwnd, LVM_GETSELECTEDCOUNT, 0, 0))
#define ListView_EnsureVisible(hwnd, index, partial) ((BOOL)LISTVIEW_SEND(hwnd, LVM_ENSUREVISIBLE, (int)(index), MAKELPARAM((partial), 0)))
#define ListView_SortItems(hwnd, compare, data) ((BOOL)LISTVIEW_SEND(hwnd, LVM_SORTITEMS, (LPARAM)(data), (PFNLVCOMPARE)(compare)))
#define ListView_SetExtendedListViewStyle(hwnd, style) ((DWORD)LISTVIEW_SEND(hwnd, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, (style)))
#define ListView_GetCheckState(hwnd, index) ((((UINT)LISTVIEW_SEND(hwnd, LVM_GETITEMSTATE, (int)(index), LVIS_STATEIMAGEMASK)) >> 12) - 1)
#define ListView_SetCheckState(hwnd, index, on) ListView_SetItemState(hwnd, index, ((on) ? 2U : 1U) << 12, LVIS_STATEIMAGEMASK)
#define ListView_SetItemState(hwnd, index, value, bits) \
    do { LV_ITEM lvi_; lvi_.stateMask = (bits); lvi_.state = (value); LISTVIEW_SEND(hwnd, LVM_SETITEMSTATE, (int)(index), &lvi_); } while (0)
#define ListView_SetItemText(hwnd, index, column, text) \
    do { LV_ITEM lvi_; lvi_.iSubItem = (column); lvi_.pszText = (text); LISTVIEW_SEND(hwnd, LVM_SETITEMTEXT, (int)(index), &lvi_); } while (0)
#define ListView_GetItemText(hwnd, index, column, text, size) \
    do { LV_ITEM lvi_; lvi_.iSubItem = (column); lvi_.cchTextMax = (size); lvi_.pszText = (text); LISTVIEW_SEND(hwnd, LVM_GETITEMTEXT, (int)(index), &lvi_); } while (0)

#include "commctrl_bars.h"

/* Image lists */
typedef struct _IMAGELIST *HIMAGELIST;
#ifndef CLR_NONE
#define CLR_NONE 0xFFFFFFFF
#define CLR_DEFAULT 0xFF000000
#endif
#define ILC_MASK 0x0001
#define ILC_COLOR 0x0000
#define ILC_COLORDDB 0x00FE
#define ILC_COLOR4 0x0004
#define ILC_COLOR8 0x0008
#define ILC_COLOR16 0x0010
#define ILC_COLOR24 0x0018
#define ILC_COLOR32 0x0020
#define ILD_NORMAL 0x0000
#define ILD_TRANSPARENT 0x0001
#define ILD_BLEND25 0x0002
#define ILD_FOCUS ILD_BLEND25
#define ILD_BLEND50 0x0004
#define ILD_SELECTED ILD_BLEND50
#define ILD_MASK 0x0010
#define ILD_IMAGE 0x0020
#define INDEXTOOVERLAYMASK(i) ((i) << 8)
#define ILCF_MOVE 0x0000
#define ILCF_SWAP 0x0001
typedef struct _IMAGEINFO {
    HBITMAP hbmImage;
    HBITMAP hbmMask;
    int Unused1;
    int Unused2;
    RECT rcImage;
} IMAGEINFO, *LPIMAGEINFO;
typedef struct _IMAGELISTDRAWPARAMS {
    DWORD cbSize;
    HIMAGELIST himl;
    int i;
    HDC hdcDst;
    int x;
    int y;
    int cx;
    int cy;
    int xBitmap;
    int yBitmap;
    COLORREF rgbBk;
    COLORREF rgbFg;
    UINT fStyle;
    DWORD dwRop;
} IMAGELISTDRAWPARAMS, *LPIMAGELISTDRAWPARAMS;
HIMAGELIST WINAPI ImageList_Create(int cx, int cy, UINT flags, int first, int grow);
BOOL WINAPI ImageList_Destroy(HIMAGELIST list);
int WINAPI ImageList_GetImageCount(HIMAGELIST list);
BOOL WINAPI ImageList_SetImageCount(HIMAGELIST list, UINT count);
int WINAPI ImageList_Add(HIMAGELIST list, HBITMAP color, HBITMAP mask);
int WINAPI ImageList_AddMasked(HIMAGELIST list, HBITMAP color, COLORREF key);
int WINAPI ImageList_ReplaceIcon(HIMAGELIST list, int index, HICON icon);
#define ImageList_AddIcon(list, icon) ImageList_ReplaceIcon(list, -1, icon)
BOOL WINAPI ImageList_Replace(HIMAGELIST list, int index, HBITMAP color, HBITMAP mask);
BOOL WINAPI ImageList_Remove(HIMAGELIST list, int index);
#define ImageList_RemoveAll(list) ImageList_Remove(list, -1)
BOOL WINAPI ImageList_Copy(HIMAGELIST to_list, int to, HIMAGELIST from_list, int from, UINT flags);
HIMAGELIST WINAPI ImageList_Duplicate(HIMAGELIST list);
BOOL WINAPI ImageList_GetIconSize(HIMAGELIST list, int *cx, int *cy);
BOOL WINAPI ImageList_SetIconSize(HIMAGELIST list, int cx, int cy);
COLORREF WINAPI ImageList_SetBkColor(HIMAGELIST list, COLORREF color);
COLORREF WINAPI ImageList_GetBkColor(HIMAGELIST list);
BOOL WINAPI ImageList_SetOverlayImage(HIMAGELIST list, int index, int overlay);
BOOL WINAPI ImageList_Draw(HIMAGELIST list, int index, HDC dc, int x, int y, UINT style);
BOOL WINAPI ImageList_DrawEx(HIMAGELIST list, int index, HDC dc, int x, int y, int width, int height, COLORREF back, COLORREF fore, UINT style);
BOOL WINAPI ImageList_DrawIndirect(const IMAGELISTDRAWPARAMS *how);
HICON WINAPI ImageList_GetIcon(HIMAGELIST list, int index, UINT flags);
#define ImageList_ExtractIcon(instance, list, index) ImageList_GetIcon(list, index, 0)
BOOL WINAPI ImageList_GetImageInfo(HIMAGELIST list, int index, IMAGEINFO *out);
HIMAGELIST WINAPI ImageList_LoadImageA(HINSTANCE instance, LPCSTR name, int cx, int grow, COLORREF key, UINT type, UINT flags);
#define ImageList_LoadImage ImageList_LoadImageA
BOOL WINAPI ImageList_BeginDrag(HIMAGELIST list, int index, int hot_x, int hot_y);
void WINAPI ImageList_EndDrag(void);
BOOL WINAPI ImageList_DragEnter(HWND window, int x, int y);
BOOL WINAPI ImageList_DragLeave(HWND window);
BOOL WINAPI ImageList_DragMove(int x, int y);
BOOL WINAPI ImageList_DragShowNolock(BOOL show);
BOOL WINAPI ImageList_SetDragCursorImage(HIMAGELIST list, int index, int hot_x, int hot_y);
HIMAGELIST WINAPI ImageList_GetDragImage(POINT *at, POINT *hot);

RR95_EXTERN_C_END

#include "rr95_win32/tree_view.h"
#include "rr95_win32/tool_tip.h"

#endif
