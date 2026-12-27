/* SysListView32 in report view: columns with a header, rows of text, selection, sorting and a scroll bar.
 * Pictures, the other views, editing in place and text given on request are not done. */
#include "window.h"

#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { COLUMNS = 16, PADDING = 6, BAR = 17 };

typedef struct Row { char *text[COLUMNS]; LPARAM data; UINT state; } Row;

typedef struct List {
    HFONT font;
    struct { char text[128]; int width, format; } columns[COLUMNS];
    int column_count, row_count, room, top;
    Row *rows;
    DWORD extended;
    bool dragging;
} List;

static List *list_of(HWND hwnd) { return window_of(hwnd)->data; }
static bool has_style(HWND hwnd, LONG_PTR style) { return (GetWindowLongPtrA(hwnd, GWL_STYLE) & style) != 0; }

static LRESULT notify(HWND hwnd, UINT code, int row, int column, UINT after, UINT before, POINT point)
{
    List *list = list_of(hwnd);
    UINT id = (UINT)GetWindowLongPtrA(hwnd, GWLP_ID);
    NMLISTVIEW info = {{hwnd, id, code}, row, column, after, before, code == LVN_ITEMCHANGED ? LVIF_STATE : 0, point,
                       row >= 0 && row < list->row_count ? list->rows[row].data : 0};
    return SendMessageA(GetParent(hwnd), WM_NOTIFY, id, (LPARAM)&info);
}

/* Heights of a row and of the header, from the font, and how many rows fit. */
static void measure(HWND hwnd, int *row, int *header, int *fit)
{
    HDC dc = GetDC(hwnd);
    TEXTMETRICA metrics;
    RECT area;
    SelectObject(dc, list_of(hwnd)->font ? (HGDIOBJ)list_of(hwnd)->font : GetStockObject(SYSTEM_FONT));
    GetTextMetricsA(dc, &metrics);
    ReleaseDC(hwnd, dc);
    GetClientRect(hwnd, &area);
    *row = metrics.tmHeight + 1;
    *header = has_style(hwnd, LVS_NOCOLUMNHEADER) ? 0 : metrics.tmHeight + 4;
    *fit = max((area.bottom - *header) / *row, 1);
}

static void scroll_to(HWND hwnd, int top)
{
    int row, header, fit;
    measure(hwnd, &row, &header, &fit);
    list_of(hwnd)->top = max(0, min(top, list_of(hwnd)->row_count - fit));
    InvalidateRect(hwnd, NULL, TRUE);
}

static void show_row(HWND hwnd, int index)
{
    int row, header, fit, top = list_of(hwnd)->top;
    measure(hwnd, &row, &header, &fit);
    scroll_to(hwnd, index < top ? index : index >= top + fit ? index - fit + 1 : top);
}

static void set_state(HWND hwnd, int index, UINT state, UINT mask)
{
    List *list = list_of(hwnd);
    if (index < 0) {
        for (int i = 0; i < list->row_count; ++i) set_state(hwnd, i, state, mask);
        return;
    }
    if (index >= list->row_count) return;
    /* One row has the focus, and with LVS_SINGLESEL one the selection. */
    UINT only = (state & mask & LVIS_FOCUSED) | (has_style(hwnd, LVS_SINGLESEL) ? state & mask & LVIS_SELECTED : 0);
    for (int i = 0; only && i < list->row_count; ++i) {
        if (i != index && list->rows[i].state & only) set_state(hwnd, i, 0, only);
    }
    UINT before = list->rows[index].state, after = (before & ~mask) | (state & mask);
    if (after == before) return;
    list->rows[index].state = after;
    InvalidateRect(hwnd, NULL, TRUE);
    notify(hwnd, LVN_ITEMCHANGED, index, 0, after, before, (POINT){0, 0});
}

static void choose(HWND hwnd, int index)
{
    List *list = list_of(hwnd);
    for (int i = 0; i < list->row_count; ++i) {
        if (i != index) set_state(hwnd, i, 0, LVIS_SELECTED | LVIS_FOCUSED);
    }
    if (index < 0 || index >= list->row_count) return;
    set_state(hwnd, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    show_row(hwnd, index);
}

static int next_row(const List *list, int after, UINT flags)
{
    UINT state = (flags & LVNI_FOCUSED ? LVIS_FOCUSED : 0) | (flags & LVNI_SELECTED ? LVIS_SELECTED : 0);
    for (int i = after + 1; i < list->row_count; ++i) {
        if ((list->rows[i].state & state) == state) return i;
    }
    return -1;
}

static void set_text(Row *row, int column, const char *text)
{
    if (column < 0 || column >= COLUMNS) return;
    char *copy = text && text != LPSTR_TEXTCALLBACKA ? strdup(text) : NULL;
    free(row->text[column]);
    row->text[column] = copy;
}

static bool set_item(HWND hwnd, int index, const LVITEMA *item)
{
    List *list = list_of(hwnd);
    if (index < 0 || index >= list->row_count) return false;
    if (item->mask & LVIF_TEXT) set_text(&list->rows[index], item->iSubItem, item->pszText);
    if (item->mask & LVIF_PARAM) list->rows[index].data = item->lParam;
    if (item->mask & LVIF_STATE) set_state(hwnd, index, item->state, item->stateMask);
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
}

static int insert_item(HWND hwnd, const LVITEMA *item)
{
    List *list = list_of(hwnd);
    if (item->iSubItem) return -1;
    if (list->row_count == list->room) {
        Row *grown = realloc(list->rows, (size_t)(list->room * 2 + 16) * sizeof *grown);
        if (!grown) return -1;
        list->rows = grown;
        list->room = list->room * 2 + 16;
    }
    int index = max(0, min(item->iItem, list->row_count));
    memmove(&list->rows[index + 1], &list->rows[index], (size_t)(list->row_count++ - index) * sizeof *list->rows);
    memset(&list->rows[index], 0, sizeof *list->rows);
    set_item(hwnd, index, item);
    notify(hwnd, LVN_INSERTITEM, index, 0, 0, 0, (POINT){0, 0});
    return index;
}

static bool delete_item(HWND hwnd, int index)
{
    List *list = list_of(hwnd);
    if (index < 0 || index >= list->row_count) return false;
    notify(hwnd, LVN_DELETEITEM, index, 0, 0, 0, (POINT){0, 0});
    for (int i = 0; i < COLUMNS; ++i) free(list->rows[index].text[i]);
    memmove(&list->rows[index], &list->rows[index + 1], (size_t)(--list->row_count - index) * sizeof *list->rows);
    scroll_to(hwnd, list->top);
    return true;
}

static bool get_item(const List *list, LVITEMA *item)
{
    if (item->iItem < 0 || item->iItem >= list->row_count) return false;
    const Row *row = &list->rows[item->iItem];
    const char *text = item->iSubItem >= 0 && item->iSubItem < COLUMNS ? row->text[item->iSubItem] : NULL;
    if (item->mask & LVIF_TEXT && item->pszText && item->cchTextMax > 0) snprintf(item->pszText, (size_t)item->cchTextMax, "%s", text ? text : "");
    if (item->mask & LVIF_PARAM) item->lParam = row->data;
    if (item->mask & LVIF_STATE) item->state = row->state & item->stateMask;
    return true;
}

static int insert_column(HWND hwnd, int index, const LVCOLUMNA *column)
{
    List *list = list_of(hwnd);
    if (list->column_count == COLUMNS) return -1;
    index = max(0, min(index, list->column_count));
    memmove(&list->columns[index + 1], &list->columns[index], (size_t)(list->column_count++ - index) * sizeof *list->columns);
    memset(&list->columns[index], 0, sizeof *list->columns);
    if (column->mask & LVCF_TEXT && column->pszText) snprintf(list->columns[index].text, sizeof list->columns[index].text, "%s", column->pszText);
    list->columns[index].width = column->mask & LVCF_WIDTH ? column->cx : 50;
    /* The first column is always to the left. */
    list->columns[index].format = index && column->mask & LVCF_FMT ? column->fmt & 3 : LVCFMT_LEFT;
    InvalidateRect(hwnd, NULL, TRUE);
    return index;
}

/* A sort that keeps equal rows in order. */
static void sort_rows(List *list, PFNLVCOMPARE compare, LPARAM data)
{
    for (int i = 1; i < list->row_count; ++i) {
        Row row = list->rows[i];
        int place = i;
        for (; place && compare(list->rows[place - 1].data, row.data, data) > 0; --place) list->rows[place] = list->rows[place - 1];
        list->rows[place] = row;
    }
}

/* The wide messages, turned into the narrow ones above. */
static LRESULT wide_message(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;
    if (message == LVM_INSERTCOLUMNW) {
        LVCOLUMNA column;
        memcpy(&column, (void *)lparam, sizeof column);
        column.pszText = column.mask & LVCF_TEXT ? kit_narrow(((LVCOLUMNW *)lparam)->pszText, -1) : NULL;
        result = SendMessageA(hwnd, LVM_INSERTCOLUMNA, wparam, (LPARAM)&column);
        kit_narrow_free(column.pszText);
        return result;
    }
    LVITEMW *wide = (LVITEMW *)lparam;
    LVITEMA item;
    memcpy(&item, wide, sizeof item);
    if (message == LVM_GETITEMW || message == LVM_GETITEMTEXTW) {
        bool has_text = message == LVM_GETITEMTEXTW || wide->mask & LVIF_TEXT;
        char text[1024] = "";
        item.pszText = text, item.cchTextMax = (int)sizeof text;
        result = SendMessageA(hwnd, message == LVM_GETITEMW ? LVM_GETITEMA : LVM_GETITEMTEXTA, wparam, (LPARAM)&item);
        if (message == LVM_GETITEMW) wide->state = item.state, wide->lParam = item.lParam;
        if (has_text && wide->pszText) result = kit_wide_copy(text, wide->pszText, wide->cchTextMax) || message == LVM_GETITEMW ? result : 0;
        return result;
    }
    bool has_text = (message == LVM_SETITEMTEXTW || wide->mask & LVIF_TEXT) && wide->pszText != (LPWSTR)-1;
    item.pszText = has_text ? kit_narrow(wide->pszText, -1) : NULL;
    result = SendMessageA(hwnd, message == LVM_SETITEMTEXTW ? LVM_SETITEMTEXTA : message == LVM_SETITEMW ? LVM_SETITEMA : LVM_INSERTITEMA, wparam, (LPARAM)&item);
    kit_narrow_free(item.pszText);
    return result;
}

/* Drawing and the mouse */

static void draw_text(HDC dc, const char *text, RECT cell, int format)
{
    cell.left += PADDING, cell.right -= PADDING;
    UINT align = format == LVCFMT_RIGHT ? DT_RIGHT : format == LVCFMT_CENTER ? DT_CENTER : DT_LEFT;
    if (text && cell.left < cell.right) DrawTextA(dc, text, -1, &cell, align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

/* The bar's thumb, or an empty rectangle when every row fits. */
static RECT thumb(const List *list, RECT area, int header, int fit)
{
    RECT out = {0, 0, 0, 0};
    if (list->row_count <= fit) return out;
    int length = area.bottom - header, size = max(length * fit / list->row_count, 8);
    out = (RECT){area.right - BAR, header + (length - size) * list->top / (list->row_count - fit), area.right, 0};
    out.bottom = out.top + size;
    return out;
}

static void draw(HWND hwnd, HDC dc)
{
    List *list = list_of(hwnd);
    int height, header, fit, right = 0;
    RECT area;
    bool focused = GetFocus() == hwnd, show = focused || has_style(hwnd, LVS_SHOWSELALWAYS);
    measure(hwnd, &height, &header, &fit);
    GetClientRect(hwnd, &area);
    FillRect(dc, &area, GetSysColorBrush(COLOR_WINDOW));
    if (list->font) SelectObject(dc, list->font);
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < list->column_count; ++i) right += list->columns[i].width;
    for (int i = list->top; i < list->row_count && i <= list->top + fit; ++i) {
        const Row *row = &list->rows[i];
        int y = header + (i - list->top) * height, x = 0;
        bool chosen = show && row->state & LVIS_SELECTED;
        for (int c = 0; c < list->column_count; x += list->columns[c++].width) {
            RECT cell = {x, y, x + list->columns[c].width, y + height};
            bool lit = chosen && (!c || list->extended & LVS_EX_FULLROWSELECT);
            if (lit) FillRect(dc, &cell, GetSysColorBrush(focused ? COLOR_HIGHLIGHT : COLOR_BTNFACE));
            SetTextColor(dc, GetSysColor(lit && focused ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
            draw_text(dc, row->text[c], cell, list->columns[c].format);
        }
        RECT whole = {0, y, right, y + height - 1};
        if (focused && row->state & LVIS_FOCUSED) DrawFocusRect(dc, &whole);
    }
    if (list->extended & LVS_EX_GRIDLINES) {
        for (int y = header + height - 1; y < area.bottom; y += height) FillRect(dc, &(RECT){0, y, area.right, y + 1}, GetSysColorBrush(COLOR_BTNFACE));
        for (int c = 0, x = 0; c < list->column_count; ++c) {
            x += list->columns[c].width;
            FillRect(dc, &(RECT){x - 1, header, x, area.bottom}, GetSysColorBrush(COLOR_BTNFACE));
        }
    }
    if (header) {
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        for (int c = 0, x = 0; c <= list->column_count; ++c) {
            RECT cell = {x, 0, c < list->column_count ? x + list->columns[c].width : max(area.right + 2, x), header};
            DrawEdge(dc, &cell, EDGE_RAISED, BF_RECT | BF_SOFT | BF_MIDDLE);
            if (c < list->column_count) draw_text(dc, list->columns[c].text, cell, list->columns[c].format), x = cell.right;
        }
    }
    RECT slider = thumb(list, area, header, fit);
    if (!IsRectEmpty(&slider)) {
        FillRect(dc, &(RECT){area.right - BAR, header, area.right, area.bottom}, GetSysColorBrush(COLOR_SCROLLBAR));
        DrawEdge(dc, &slider, EDGE_RAISED, BF_RECT | BF_MIDDLE);
    }
}

static void mouse_down(HWND hwnd, POINT point)
{
    List *list = list_of(hwnd);
    int height, header, fit;
    RECT area;
    SetFocus(hwnd);
    measure(hwnd, &height, &header, &fit);
    GetClientRect(hwnd, &area);
    RECT slider = thumb(list, area, header, fit);
    if (!IsRectEmpty(&slider) && point.x >= slider.left && point.y >= header) {
        if (PtInRect(&slider, point)) list->dragging = true, SetCapture(hwnd);
        else scroll_to(hwnd, list->top + (point.y < slider.top ? -fit : fit));
        return;
    }
    int right = 0, first = list->column_count ? list->columns[0].width : 0;
    if (point.y < header) {
        for (int c = 0; c < list->column_count; ++c) {
            right += list->columns[c].width;
            if (point.x < right) {
                if (!has_style(hwnd, LVS_NOSORTHEADER)) notify(hwnd, LVN_COLUMNCLICK, -1, c, 0, 0, point);
                return;
            }
        }
        return;
    }
    for (int c = 0; c < list->column_count; ++c) right += list->columns[c].width;
    int row = list->top + (point.y - header) / height;
    if (row >= list->row_count || point.x >= (list->extended & LVS_EX_FULLROWSELECT ? right : first)) row = -1;
    choose(hwnd, row);
    notify(hwnd, NM_CLICK, row, 0, 0, 0, point);
}

static void drag_bar(HWND hwnd, int y)
{
    List *list = list_of(hwnd);
    int height, header, fit;
    RECT area;
    measure(hwnd, &height, &header, &fit);
    GetClientRect(hwnd, &area);
    RECT slider = thumb(list, area, header, fit);
    int size = slider.bottom - slider.top, length = area.bottom - header - size;
    if (length > 0) scroll_to(hwnd, (y - header - size / 2) * (list->row_count - fit) / length);
}

static void key(HWND hwnd, WPARAM code)
{
    List *list = list_of(hwnd);
    int row, header, fit, now = next_row(list, -1, LVNI_FOCUSED);
    measure(hwnd, &row, &header, &fit);
    switch (code) {
    case VK_UP: --now; break;
    case VK_DOWN: ++now; break;
    case VK_PRIOR: now -= fit; break;
    case VK_NEXT: now += fit; break;
    case VK_HOME: now = 0; break;
    case VK_END: now = list->row_count; break;
    default: return;
    }
    if (list->row_count) choose(hwnd, max(0, min(now, list->row_count - 1)));
}

LRESULT CALLBACK kit_list_view_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    List *list = list_of(hwnd);
    PAINTSTRUCT paint;
    POINT point = {(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)};
    LVITEMA item;
    int index = (int)wparam;
    DWORD before;
    switch (message) {
    case WM_NCCREATE:
        if (!(list = calloc(1, sizeof *list))) return FALSE;
        window_of(hwnd)->data = list;
        return TRUE;
    case WM_NCDESTROY:
        for (int i = 0; i < list->row_count; ++i) {
            for (int c = 0; c < COLUMNS; ++c) free(list->rows[i].text[c]);
        }
        free(list->rows), free(list);
        window_of(hwnd)->data = NULL;
        return 0;
    case WM_SETFONT: list->font = (HFONT)wparam; InvalidateRect(hwnd, NULL, TRUE); return 0;
    case WM_GETFONT: return (LRESULT)list->font;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_ERASEBKGND: return TRUE;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE: InvalidateRect(hwnd, NULL, TRUE); return 0;
    case WM_LBUTTONDOWN: mouse_down(hwnd, point); return 0;
    case WM_MOUSEMOVE:
        if (list->dragging) drag_bar(hwnd, point.y);
        return 0;
    case WM_LBUTTONUP:
        if (list->dragging) list->dragging = false, ReleaseCapture();
        return 0;
    case WM_MOUSEWHEEL: scroll_to(hwnd, list->top - 3 * (SHORT)HIWORD(wparam) / 120); return 0;
    case WM_KEYDOWN: key(hwnd, wparam); return 0;
    case WM_PAINT:
        if (!BeginPaint(hwnd, &paint)) return 0;
        draw(hwnd, paint.hdc);
        EndPaint(hwnd, &paint);
        return 0;
    case LVM_GETITEMW:
    case LVM_SETITEMW:
    case LVM_INSERTITEMW:
    case LVM_INSERTCOLUMNW:
    case LVM_GETITEMTEXTW:
    case LVM_SETITEMTEXTW: return wide_message(hwnd, message, wparam, lparam);
    case LVM_INSERTCOLUMNA: return insert_column(hwnd, index, (const LVCOLUMNA *)lparam);
    case LVM_GETCOLUMNWIDTH: return index >= 0 && index < list->column_count ? list->columns[index].width : 0;
    case LVM_SETCOLUMNWIDTH:
        if (index < 0 || index >= list->column_count || (short)lparam < 0) return FALSE;
        list->columns[index].width = (short)lparam;
        InvalidateRect(hwnd, NULL, TRUE);
        return TRUE;
    case LVM_INSERTITEMA: return insert_item(hwnd, (const LVITEMA *)lparam);
    case LVM_SETITEMA: return set_item(hwnd, ((const LVITEMA *)lparam)->iItem, (const LVITEMA *)lparam);
    case LVM_GETITEMA: return get_item(list, (LVITEMA *)lparam);
    /* These two look only at the column and the text. */
    case LVM_SETITEMTEXTA:
        item = (LVITEMA){.mask = LVIF_TEXT, .iSubItem = ((LVITEMA *)lparam)->iSubItem, .pszText = ((LVITEMA *)lparam)->pszText};
        return set_item(hwnd, index, &item);
    case LVM_GETITEMTEXTA:
        item = (LVITEMA){.mask = LVIF_TEXT, .iItem = index, .iSubItem = ((LVITEMA *)lparam)->iSubItem, .pszText = ((LVITEMA *)lparam)->pszText,
                         .cchTextMax = ((LVITEMA *)lparam)->cchTextMax};
        return get_item(list, &item) && item.pszText ? (LRESULT)strlen(item.pszText) : 0;
    case LVM_DELETEITEM: return delete_item(hwnd, index);
    case LVM_DELETEALLITEMS:
        while (list->row_count) delete_item(hwnd, list->row_count - 1);
        return TRUE;
    case LVM_GETITEMCOUNT: return list->row_count;
    case LVM_GETNEXTITEM: return next_row(list, index, LOWORD(lparam));
    case LVM_GETSELECTEDCOUNT:
        for (index = -1, before = 0; (index = next_row(list, index, LVNI_SELECTED)) >= 0;) ++before;
        return before;
    case LVM_SETITEMSTATE: set_state(hwnd, index, ((LVITEMA *)lparam)->state, ((LVITEMA *)lparam)->stateMask); return TRUE;
    case LVM_GETITEMSTATE: return index >= 0 && index < list->row_count ? list->rows[index].state & (UINT)lparam : 0;
    case LVM_SORTITEMS: sort_rows(list, (PFNLVCOMPARE)lparam, (LPARAM)wparam); InvalidateRect(hwnd, NULL, TRUE); return TRUE;
    case LVM_ENSUREVISIBLE: show_row(hwnd, index); return TRUE;
    case LVM_GETEXTENDEDLISTVIEWSTYLE: return list->extended;
    case LVM_SETEXTENDEDLISTVIEWSTYLE:
        before = list->extended;
        list->extended = wparam ? (before & ~(DWORD)wparam) | ((DWORD)lparam & (DWORD)wparam) : (DWORD)lparam;
        InvalidateRect(hwnd, NULL, TRUE);
        return before;
    }
    return kit_default(hwnd, message, wparam, lparam);
}
