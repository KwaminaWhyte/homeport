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
#define LVS_LIST 0x0003
#define LVS_SINGLESEL 0x0004
#define LVS_SHOWSELALWAYS 0x0008
#define LVS_NOCOLUMNHEADER 0x4000
#define LVS_NOSORTHEADER 0x8000
#define LVS_EX_GRIDLINES 0x00000001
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
#define LVN_GETDISPINFO LVN_GETDISPINFOA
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
#define LVIS_FOCUSED 0x0001
#define LVIS_SELECTED 0x0002
#define LVFI_PARAM 0x0001
#define LVFI_STRING 0x0002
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
#define ListView_SetItemState(hwnd, index, value, bits) \
    do { LV_ITEM lvi_; lvi_.stateMask = (bits); lvi_.state = (value); LISTVIEW_SEND(hwnd, LVM_SETITEMSTATE, (int)(index), &lvi_); } while (0)
#define ListView_SetItemText(hwnd, index, column, text) \
    do { LV_ITEM lvi_; lvi_.iSubItem = (column); lvi_.pszText = (text); LISTVIEW_SEND(hwnd, LVM_SETITEMTEXT, (int)(index), &lvi_); } while (0)
#define ListView_GetItemText(hwnd, index, column, text, size) \
    do { LV_ITEM lvi_; lvi_.iSubItem = (column); lvi_.cchTextMax = (size); lvi_.pszText = (text); LISTVIEW_SEND(hwnd, LVM_GETITEMTEXT, (int)(index), &lvi_); } while (0)

RR95_EXTERN_C_END

#endif
