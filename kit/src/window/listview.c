/* SysListView32: rows of text with columns, or icons with a name, in the four views of the old library. What the program does not
 * give at once it is asked for (LVN_GETDISPINFO), and with LVS_OWNERDATA that is everything.
 * Not done: changing a name in place, dragging, moving a column's edge, groups and tiles, pictures in other columns than the first. */
#include "list.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

List *kit_list_of(HWND hwnd)
{
    Window *window = window_of(hwnd);
    return window ? window->data : NULL;
}
static List *list_of(HWND hwnd) { return kit_list_of(hwnd); }
static bool has_style(HWND hwnd, DWORD style) { return (window_of(hwnd)->style & style) != 0; }

/* Telling and asking the program. Any of these may take the rows or the whole list away. */

static LRESULT send_notice(HWND hwnd, UINT code, void *data)
{
    const Window *window = window_of(hwnd);
    *(NMHDR *)data = (NMHDR){hwnd, (UINT_PTR)window->id, code};
    return SendMessageA(window->parent, WM_NOTIFY, (WPARAM)window->id, (LPARAM)data);
}
static LRESULT notify(HWND hwnd, UINT code, int row, int column, UINT after, UINT before, POINT point)
{
    const List *list = list_of(hwnd);
    if (!list) return 0;
    NMITEMACTIVATE info = {.iItem = row, .iSubItem = column, .uNewState = after, .uOldState = before, .ptAction = point,
                           .uChanged = code == LVN_ITEMCHANGED || code == LVN_ITEMCHANGING ? LVIF_STATE : 0,
                           .lParam = row >= 0 && row < list->row_count ? list->rows[row].data : 0};
    return send_notice(hwnd, code, &info);
}
static void ask_letters(HWND hwnd, HWND parent)
{
    LRESULT kind = SendMessageA(parent, WM_NOTIFYFORMAT, (WPARAM)hwnd, NF_QUERY);
    if (list_of(hwnd)) list_of(hwnd)->wide = kind == NFR_UNICODE;
}

static void set_text(Row *row, int column, const char *text)
{
    if (column < 0 || column >= COLUMNS) return;
    bool asks = text == LPSTR_TEXTCALLBACKA;
    char *copy = text && !asks ? strdup(text) : NULL;
    free(row->text[column]);
    row->text[column] = copy;
    row->asks = asks ? row->asks | 1u << column : row->asks & ~(1u << column);
}

/* `item` says what is wanted and gets it. Its text is a buffer of LIST_TEXT bytes. */
static void ask(HWND hwnd, LVITEMA *item)
{
    const List *list = list_of(hwnd);
    WCHAR letters[LIST_TEXT] = {0};
    char *room = item->pszText;
    NMLVDISPINFOA about = {.item = *item};
    bool wide = list->wide;
    if (item->iItem < 0 || item->iItem >= list->row_count) return;
    about.item.lParam = list->rows[item->iItem].data;
    if (wide) about.item.pszText = (char *)letters;
    about.item.cchTextMax = room ? wide ? LIST_TEXT / 3 : LIST_TEXT : 0;
    send_notice(hwnd, wide ? LVN_GETDISPINFOW : LVN_GETDISPINFOA, &about);
    item->iImage = about.item.iImage, item->state = about.item.state;
    if (item->mask & LVIF_TEXT && room) {
        char *narrow = wide && about.item.pszText ? kit_narrow((const WCHAR *)(const void *)about.item.pszText, -1) : NULL;
        const char *text = wide ? narrow : about.item.pszText; /* its own, or in our buffer */
        if (text && text != room) snprintf(room, LIST_TEXT, "%s", text);
        kit_narrow_free(narrow);
    }
    list = list_of(hwnd);
    if (!list || !(about.item.mask & LVIF_DI_SETITEM) || item->iItem >= list->row_count || has_style(hwnd, LVS_OWNERDATA)) return;
    Row *row = &list->rows[item->iItem]; /* it is to be kept */
    if (item->mask & LVIF_TEXT && room) set_text(row, item->iSubItem, room);
    if (item->mask & LVIF_IMAGE) row->image = item->iImage;
}

const char *kit_list_text(HWND hwnd, int index, int column, char *room)
{
    const List *list = list_of(hwnd);
    room[0] = 0;
    if (!list || index < 0 || index >= list->row_count || column < 0 || column >= COLUMNS) return room;
    const Row *row = &list->rows[index];
    if (row->text[column]) return row->text[column];
    if (row->asks >> column & 1) ask(hwnd, &(LVITEMA){.mask = LVIF_TEXT, .iItem = index, .iSubItem = column, .pszText = room});
    return room;
}

int kit_list_image(HWND hwnd, int index)
{
    const List *list = list_of(hwnd);
    if (!list || index < 0 || index >= list->row_count) return I_IMAGENONE;
    LVITEMA item = {.mask = LVIF_IMAGE, .iItem = index, .iImage = list->rows[index].image};
    if (item.iImage == I_IMAGECALLBACK) ask(hwnd, &item);
    return item.iImage;
}

UINT kit_list_state(HWND hwnd, int index)
{
    const List *list = list_of(hwnd);
    if (!list || index < 0 || index >= list->row_count) return 0;
    UINT state = list->rows[index].state, asked = list->asked_states;
    LVITEMA item = {.mask = LVIF_STATE, .iItem = index, .stateMask = asked};
    if (asked) ask(hwnd, &item), state = (state & ~asked) | (item.state & asked);
    return state;
}

/* Rows */

static void set_state(HWND hwnd, int index, UINT state, UINT mask)
{
    List *list = list_of(hwnd);
    if (index < 0) {
        for (int i = 0; list_of(hwnd) && i < list->row_count; ++i) set_state(hwnd, i, state, mask);
        return;
    }
    if (index >= list->row_count) return;
    /* One row has the focus, and with LVS_SINGLESEL one the selection. */
    UINT only = (state & mask & LVIS_FOCUSED) | (has_style(hwnd, LVS_SINGLESEL) ? state & mask & LVIS_SELECTED : 0);
    for (int i = 0; only && i < list->row_count; ++i) {
        if (i != index && list->rows[i].state & only) set_state(hwnd, i, 0, only);
        if (!list_of(hwnd)) return;
    }
    UINT before = list->rows[index].state, after = (before & ~mask) | (state & mask);
    if (after == before || notify(hwnd, LVN_ITEMCHANGING, index, 0, after, before, (POINT){0, 0})) return;
    if (!(list = list_of(hwnd)) || index >= list->row_count) return;
    list->rows[index].state = after;
    InvalidateRect(hwnd, NULL, TRUE);
    notify(hwnd, LVN_ITEMCHANGED, index, 0, after, before, (POINT){0, 0});
}

enum { ONLY = 0, SWITCHED = 1 /* with Ctrl */, UP_TO = 2 /* with Shift: from the last one chosen without it */ };
static void choose(HWND hwnd, int index, int how)
{
    static int from; /* one mouse and one keyboard, so one list at a time */
    enum { BOTH = LVIS_SELECTED | LVIS_FOCUSED };
    List *list = list_of(hwnd);
    if (has_style(hwnd, LVS_SINGLESEL)) how = ONLY;
    if (how != UP_TO) from = index;
    int first = how == UP_TO ? min(from, index) : index, last = how == UP_TO ? max(from, index) : index;
    for (int i = 0; how != SWITCHED && list_of(hwnd) && i < list->row_count; ++i) {
        if (i < first || i > last) set_state(hwnd, i, 0, BOTH);
        else if (i != index) set_state(hwnd, i, LVIS_SELECTED, BOTH);
    }
    if (!list_of(hwnd) || index < 0 || index >= list->row_count) return;
    set_state(hwnd, index, BOTH & ~(how == SWITCHED ? list->rows[index].state & LVIS_SELECTED : 0u), BOTH);
    if (list_of(hwnd)) kit_list_show(hwnd, index);
}

static int next_row(const List *list, int after, UINT flags)
{
    UINT state = (flags & LVNI_FOCUSED ? LVIS_FOCUSED : 0) | (flags & LVNI_SELECTED ? LVIS_SELECTED : 0);
    for (int i = after + 1; i < list->row_count; ++i) {
        if ((list->rows[i].state & state) == state) return i;
    }
    return -1;
}

/* The first row after that one with this value, or with this text at its start. */
static int find_row(HWND hwnd, int after, const LVFINDINFOA *what)
{
    const List *list = list_of(hwnd);
    char room[LIST_TEXT];
    size_t length = what->psz ? strlen(what->psz) : 0;
    for (int i = 1; list_of(hwnd) && i <= list->row_count; ++i) {
        int row = after + i;
        if (row >= list->row_count && !(what->flags & LVFI_WRAP)) break;
        const Row *at = &list->rows[row % list->row_count];
        if (what->flags & LVFI_PARAM && at->data == what->lParam) return row % list->row_count;
        const char *text = what->flags & LVFI_PARAM ? NULL : kit_list_text(hwnd, row % list->row_count, 0, room);
        if (text && list_of(hwnd) && what->flags & (LVFI_STRING | LVFI_PARTIAL) && what->psz &&
            (what->flags & LVFI_PARTIAL ? !strncasecmp(text, what->psz, length) : !strcasecmp(text, what->psz))) return row % list->row_count;
    }
    return -1;
}

static bool set_item(HWND hwnd, int index, const LVITEMA *item)
{
    List *list = list_of(hwnd);
    if (index < 0 || index >= list->row_count) return false;
    if (item->mask & LVIF_TEXT) set_text(&list->rows[index], item->iSubItem, item->pszText);
    if (item->mask & LVIF_PARAM) list->rows[index].data = item->lParam;
    if (item->mask & LVIF_IMAGE && !item->iSubItem) list->rows[index].image = item->iImage;
    if (item->mask & LVIF_TEXT && !item->iSubItem) list->widest = 0;
    if (item->mask & LVIF_STATE) set_state(hwnd, index, item->state, item->stateMask);
    if (list_of(hwnd)) InvalidateRect(hwnd, NULL, TRUE);
    return true;
}

static bool make_room(List *list, int rows)
{
    if (rows <= list->room) return true;
    int room = max(rows, list->room * 2 + 16);
    Row *grown = realloc(list->rows, (size_t)room * sizeof *grown);
    if (!grown) return false;
    list->rows = grown, list->room = room;
    return true;
}
static UINT first_state(const List *list) { return list->extended & LVS_EX_CHECKBOXES ? 1 << 12 : 0; } /* an empty box */

static int insert_item(HWND hwnd, const LVITEMA *item)
{
    List *list = list_of(hwnd);
    if (item->iSubItem || has_style(hwnd, LVS_OWNERDATA) || !make_room(list, list->row_count + 1)) return -1;
    int index = max(0, min(item->iItem, list->row_count));
    memmove(&list->rows[index + 1], &list->rows[index], (size_t)(list->row_count++ - index) * sizeof *list->rows);
    list->rows[index] = (Row){.state = first_state(list)};
    set_item(hwnd, index, item);
    notify(hwnd, LVN_INSERTITEM, index, 0, 0, 0, (POINT){0, 0});
    return index;
}

/* With LVS_OWNERDATA the list knows only how many rows there are, and which ones are chosen. */
static bool set_count(HWND hwnd, int count)
{
    List *list = list_of(hwnd);
    if (count < 0 || !has_style(hwnd, LVS_OWNERDATA)) return count >= 0; /* only a hint how many will come */
    if (!make_room(list, count)) return false;
    for (int i = list->row_count; i < count; ++i) list->rows[i] = (Row){.asks = ~0u, .image = I_IMAGECALLBACK, .state = first_state(list)};
    list->row_count = count, list->widest = 0;
    kit_list_scroll(hwnd, list->top);
    return true;
}

static bool delete_item(HWND hwnd, int index, bool tell)
{
    List *list = list_of(hwnd);
    if (index < 0 || index >= list->row_count) return false;
    if (tell) notify(hwnd, LVN_DELETEITEM, index, 0, 0, 0, (POINT){0, 0});
    if (!list_of(hwnd) || index >= list->row_count) return true;
    for (int i = 0; i < COLUMNS; ++i) free(list->rows[index].text[i]);
    memmove(&list->rows[index], &list->rows[index + 1], (size_t)(--list->row_count - index) * sizeof *list->rows);
    kit_list_scroll(hwnd, list->top);
    return true;
}
static void delete_all(HWND hwnd)
{
    List *list = list_of(hwnd);
    bool each = !notify(hwnd, LVN_DELETEALLITEMS, -1, 0, 0, 0, (POINT){0, 0});
    list = list_of(hwnd);
    if (list && !has_style(hwnd, LVS_OWNERDATA)) while (list_of(hwnd) && list->row_count) delete_item(hwnd, list->row_count - 1, each);
    if (list_of(hwnd)) list->row_count = 0, list->widest = 0, kit_list_scroll(hwnd, 0);
}

static bool get_item(HWND hwnd, LVITEMA *item)
{
    const List *list = list_of(hwnd);
    if (item->iItem < 0 || item->iItem >= list->row_count) return false;
    const Row *row = &list->rows[item->iItem];
    char room[LIST_TEXT];
    if (item->mask & LVIF_PARAM) item->lParam = row->data;
    if (item->mask & LVIF_TEXT && item->pszText && item->cchTextMax > 0) snprintf(item->pszText, (size_t)item->cchTextMax, "%s", kit_list_text(hwnd, item->iItem, item->iSubItem, room));
    if (item->mask & LVIF_IMAGE) item->iImage = item->iSubItem ? 0 : kit_list_image(hwnd, item->iItem);
    if (item->mask & LVIF_STATE) item->state = kit_list_state(hwnd, item->iItem) & item->stateMask;
    return true;
}

/* Columns */

static void fill_column(List *list, int index, const LVCOLUMNA *column)
{
    if (column->mask & LVCF_TEXT && column->pszText) snprintf(list->columns[index].text, sizeof list->columns[index].text, "%s", column->pszText);
    if (column->mask & LVCF_WIDTH) list->columns[index].width = column->cx;
    /* The first column is always to the left. */
    if (column->mask & LVCF_FMT) list->columns[index].format = index ? column->fmt & 3 : LVCFMT_LEFT;
}
static int insert_column(HWND hwnd, int index, const LVCOLUMNA *column)
{
    List *list = list_of(hwnd);
    if (list->column_count == COLUMNS) return -1;
    index = max(0, min(index, list->column_count));
    memmove(&list->columns[index + 1], &list->columns[index], (size_t)(list->column_count++ - index) * sizeof *list->columns);
    memset(&list->columns[index], 0, sizeof *list->columns);
    list->columns[index].width = 50, list->columns[index].format = LVCFMT_LEFT;
    fill_column(list, index, column);
    InvalidateRect(hwnd, NULL, TRUE);
    return index;
}
static bool set_column(HWND hwnd, int index, const LVCOLUMNA *column)
{
    List *list = list_of(hwnd);
    if (index < 0 || index >= list->column_count) return false;
    fill_column(list, index, column);
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
}
static bool get_column(const List *list, int index, LVCOLUMNA *column)
{
    if (index < 0 || index >= list->column_count) return false;
    if (column->mask & LVCF_FMT) column->fmt = list->columns[index].format;
    if (column->mask & LVCF_WIDTH) column->cx = list->columns[index].width;
    if (column->mask & LVCF_SUBITEM) column->iSubItem = index;
    if (column->mask & LVCF_TEXT && column->pszText && column->cchTextMax > 0) snprintf(column->pszText, (size_t)column->cchTextMax, "%s", list->columns[index].text);
    return true;
}
static bool delete_column(HWND hwnd, int index)
{
    List *list = list_of(hwnd);
    if (index < 0 || index >= list->column_count) return false;
    memmove(&list->columns[index], &list->columns[index + 1], (size_t)(--list->column_count - index) * sizeof *list->columns);
    for (int i = 0; i < list->row_count && !has_style(hwnd, LVS_OWNERDATA); ++i) {
        Row *row = &list->rows[i];
        const UINT below = (1u << index) - 1;
        free(row->text[index]);
        memmove(&row->text[index], &row->text[index + 1], (size_t)(COLUMNS - 1 - index) * sizeof *row->text);
        row->text[COLUMNS - 1] = NULL, row->asks = (row->asks & below) | (row->asks >> 1 & ~below);
    }
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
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
    if (message == LVM_FINDITEMW) {
        LVFINDINFOA what = *(const LVFINDINFOA *)lparam;
        char *text = what.flags & (LVFI_STRING | LVFI_PARTIAL) ? kit_narrow((const WCHAR *)(const void *)what.psz, -1) : NULL;
        what.psz = text;
        result = kit_list_view_proc(hwnd, LVM_FINDITEMA, wparam, (LPARAM)&what);
        kit_narrow_free(text);
        return result;
    }
    if (message == LVM_GETCOLUMNW) {
        LVCOLUMNW *wide = (LVCOLUMNW *)lparam;
        LVCOLUMNA column;
        char text[128] = "";
        memcpy(&column, wide, sizeof column);
        column.pszText = text, column.cchTextMax = (int)sizeof text;
        result = kit_list_view_proc(hwnd, LVM_GETCOLUMNA, wparam, (LPARAM)&column);
        wide->fmt = column.fmt, wide->cx = column.cx, wide->iSubItem = column.iSubItem;
        if (result && wide->mask & LVCF_TEXT && wide->pszText) kit_wide_copy(text, wide->pszText, wide->cchTextMax);
        return result;
    }
    if (message == LVM_INSERTCOLUMNW || message == LVM_SETCOLUMNW) {
        LVCOLUMNA column;
        memcpy(&column, (void *)lparam, sizeof column);
        column.pszText = column.mask & LVCF_TEXT ? kit_narrow(((LVCOLUMNW *)lparam)->pszText, -1) : NULL;
        result = kit_list_view_proc(hwnd, message == LVM_SETCOLUMNW ? LVM_SETCOLUMNA : LVM_INSERTCOLUMNA, wparam, (LPARAM)&column);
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
        result = kit_list_view_proc(hwnd, message == LVM_GETITEMW ? LVM_GETITEMA : LVM_GETITEMTEXTA, wparam, (LPARAM)&item);
        if (message == LVM_GETITEMW) wide->state = item.state, wide->iImage = item.iImage, wide->lParam = item.lParam;
        if (has_text && wide->pszText) result = kit_wide_copy(text, wide->pszText, wide->cchTextMax) || message == LVM_GETITEMW ? result : 0;
        return result;
    }
    bool asks = wide->pszText == (LPWSTR)-1, has_text = (message == LVM_SETITEMTEXTW || wide->mask & LVIF_TEXT) && !asks;
    char *narrow = has_text ? kit_narrow(wide->pszText, -1) : NULL;
    item.pszText = asks ? LPSTR_TEXTCALLBACKA : narrow;
    result = kit_list_view_proc(hwnd, message == LVM_SETITEMTEXTW ? LVM_SETITEMTEXTA : message == LVM_SETITEMW ? LVM_SETITEMA : LVM_INSERTITEMA, wparam, (LPARAM)&item);
    kit_narrow_free(narrow);
    return result;
}

/* The mouse and the keyboard */

static void switch_box(HWND hwnd, int index)
{
    set_state(hwnd, index, kit_list_state(hwnd, index) >> 12 == 2 ? 1 << 12 : 2 << 12, LVIS_STATEIMAGEMASK);
}

static void mouse_down(HWND hwnd, POINT point, WPARAM held, bool twice, bool right)
{
    Look look = kit_list_look(hwnd);
    List *list = list_of(hwnd);
    SetFocus(hwnd);
    if (!list_of(hwnd)) return;
    if (!right && PtInRect(&look.bar, point)) {
        int at = look.sideways ? point.x : point.y, start = look.sideways ? look.thumb.left : look.thumb.top;
        if (PtInRect(&look.thumb, point)) list->dragging = true, SetCapture(hwnd);
        else kit_list_scroll(hwnd, list->top + (at < start ? -look.fit : look.fit));
        return;
    }
    UINT part;
    int column, index = kit_list_hit(hwnd, &look, point, &part, &column);
    if (!list_of(hwnd)) return;
    if (point.y < look.header) {
        for (int c = 0, end = 0; c < list->column_count && !right; ++c) {
            end += list->columns[c].width;
            if (point.x >= end) continue;
            if (!has_style(hwnd, LVS_NOSORTHEADER)) notify(hwnd, LVN_COLUMNCLICK, -1, c, 0, 0, point);
            return;
        }
        return;
    }
    if (part == LVHT_NOWHERE) index = -1;
    if (index >= 0 && part == LVHT_ONITEMSTATEICON && list->extended & LVS_EX_CHECKBOXES && !right) switch_box(hwnd, index);
    else if (!right || index < 0 || !(list->rows[index].state & LVIS_SELECTED)) choose(hwnd, index, held & MK_SHIFT ? UP_TO : held & MK_CONTROL ? SWITCHED : ONLY);
    if (right || !list_of(hwnd)) return;
    notify(hwnd, twice ? NM_DBLCLK : NM_CLICK, index, index < 0 ? 0 : column, 0, 0, point);
    if (twice && index >= 0) notify(hwnd, LVN_ITEMACTIVATE, index, column, 0, 0, point);
}

static void drag_bar(HWND hwnd, POINT point)
{
    Look look = kit_list_look(hwnd);
    int start = look.sideways ? look.bar.left : look.bar.top, size = look.sideways ? look.thumb.right - look.thumb.left : look.thumb.bottom - look.thumb.top;
    int length = (look.sideways ? look.bar.right : look.bar.bottom) - start - size;
    if (length > 0) kit_list_scroll(hwnd, ((look.sideways ? point.x : point.y) - start - size / 2) * (look.lines - look.fit) / length);
}

static void key(HWND hwnd, WPARAM code)
{
    NMLVKEYDOWN about = {.wVKey = (WORD)code};
    send_notice(hwnd, LVN_KEYDOWN, &about);
    List *list = list_of(hwnd);
    if (!list) return;
    Look look = kit_list_look(hwnd);
    int now = next_row(list, -1, LVNI_FOCUSED), beside = look.view == LVS_REPORT ? 0 : 1, below = 1;
    if (look.view != LVS_REPORT) look.sideways ? (beside = look.per_line) : (below = look.per_line);
    int page = look.view == LVS_REPORT ? look.fit : look.per_line * look.fit, to = now;
    switch (code) {
    case VK_UP: to -= below; break;
    case VK_DOWN: to = now < 0 ? 0 : to + below; break;
    case VK_LEFT: to -= beside; break;
    case VK_RIGHT: to += beside; break;
    case VK_PRIOR: to -= page; break;
    case VK_NEXT: to += page; break;
    case VK_HOME: to = 0; break;
    case VK_END: to = list->row_count; break;
    case VK_SPACE:
        if (list->extended & LVS_EX_CHECKBOXES && now >= 0) switch_box(hwnd, now);
        return;
    case VK_RETURN:
        notify(hwnd, NM_RETURN, now, 0, 0, 0, (POINT){0, 0});
        if (now >= 0) notify(hwnd, LVN_ITEMACTIVATE, now, 0, 0, 0, (POINT){0, 0});
        return;
    default: return;
    }
    bool step = code == VK_UP || code == VK_DOWN || code == VK_LEFT || code == VK_RIGHT;
    if (step && look.view != LVS_REPORT && (to < 0 || to >= list->row_count)) return; /* there is nothing in that direction */
    if (list->row_count && (to != now || !step)) choose(hwnd, max(0, min(to, list->row_count - 1)), GetKeyState(VK_SHIFT) < 0 ? UP_TO : ONLY);
}

/* To the next row that begins with the letter. */
static void letter(HWND hwnd, WPARAM character)
{
    const char text[2] = {(char)character, 0};
    const LVFINDINFOA what = {.flags = LVFI_PARTIAL | LVFI_WRAP, .psz = text};
    int found = character > ' ' ? find_row(hwnd, next_row(list_of(hwnd), -1, LVNI_FOCUSED), &what) : -1;
    if (found >= 0 && list_of(hwnd)) choose(hwnd, found, ONLY);
}

/* Messages */

static DWORD set_extended(HWND hwnd, DWORD mask, DWORD style)
{
    List *list = list_of(hwnd);
    DWORD before = list->extended, after = mask ? (before & ~mask) | (style & mask) : style;
    list->extended = after;
    if ((before ^ after) & LVS_EX_CHECKBOXES) {
        bool boxes = after & LVS_EX_CHECKBOXES;
        HIMAGELIST own = list->boxes;
        list->images[LVSIL_STATE] = list->boxes = boxes ? kit_list_boxes(0) : NULL;
        if (own) ImageList_Destroy(own);
        for (int i = 0; i < list->row_count; ++i) list->rows[i].state = (list->rows[i].state & ~(UINT)LVIS_STATEIMAGEMASK) | (boxes ? 1 << 12 : 0);
    }
    kit_list_scroll(hwnd, list->top);
    return before;
}

static LRESULT set_images(HWND hwnd, int kind, HIMAGELIST pictures)
{
    List *list = list_of(hwnd);
    if (kind < LVSIL_NORMAL || kind > LVSIL_STATE) return 0;
    HIMAGELIST before = list->images[kind];
    list->images[kind] = pictures;
    if (kind == LVSIL_STATE && before == list->boxes) list->boxes = NULL; /* it is the program's now */
    kit_list_scroll(hwnd, list->top);
    return (LRESULT)before;
}

static bool item_rect(HWND hwnd, int index, RECT *out)
{
    if (index < 0 || index >= list_of(hwnd)->row_count || !out || out->left < LVIR_BOUNDS || out->left > LVIR_SELECTBOUNDS) return false;
    Look look = kit_list_look(hwnd);
    return *out = kit_list_place(hwnd, &look, index, out->left), true;
}

/* In the coordinates of the whole view, of which the window shows a part. */
static POINT origin(HWND hwnd, const Look *look)
{
    int top = list_of(hwnd)->top;
    return look->sideways ? (POINT){top * look->cell.cx, 0} : (POINT){0, top * look->cell.cy};
}
static bool item_place(HWND hwnd, int index, POINT *out)
{
    if (index < 0 || index >= list_of(hwnd)->row_count || !out) return false;
    Look look = kit_list_look(hwnd);
    RECT icon = kit_list_place(hwnd, &look, index, look.view == LVS_REPORT ? LVIR_BOUNDS : look.view == LVS_ICON ? LVIR_ICON : STATE_PART);
    POINT from = origin(hwnd, &look);
    return *out = (POINT){icon.left + from.x, icon.top + from.y}, true;
}
static bool put_item(HWND hwnd, int index, POINT at)
{
    List *list = list_of(hwnd);
    int view = (int)(window_of(hwnd)->style & LVS_TYPEMASK);
    if (index < 0 || index >= list->row_count || view == LVS_REPORT || view == LVS_LIST) return false;
    if (!has_style(hwnd, LVS_AUTOARRANGE)) list->rows[index].placed = true, list->rows[index].at = at;
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
}

static int hit_test(HWND hwnd, LVHITTESTINFO *about, bool columns)
{
    Look look = kit_list_look(hwnd);
    int column;
    about->iItem = kit_list_hit(hwnd, &look, about->pt, &about->flags, &column);
    if (columns) about->iSubItem = about->iItem < 0 ? 0 : column;
    else if (about->flags == LVHT_NOWHERE) about->iItem = -1;
    return about->iItem;
}

static void forget(HWND hwnd)
{
    List *list = list_of(hwnd);
    for (int i = 0; i < list->row_count; ++i) {
        for (int c = 0; c < COLUMNS; ++c) free(list->rows[i].text[c]);
    }
    /* Windows takes the pictures away with the list, unless the program says that others use them. */
    for (int i = 0; i <= LVSIL_STATE; ++i) {
        if (list->images[i] && (!has_style(hwnd, LVS_SHAREIMAGELISTS) || list->images[i] == list->boxes)) ImageList_Destroy(list->images[i]);
    }
    window_of(hwnd)->data = NULL;
    free(list->rows), free(list);
}

static COLORREF swap(HWND hwnd, COLORREF *color, COLORREF value)
{
    *color = value;
    InvalidateRect(hwnd, NULL, TRUE);
    return TRUE;
}

LRESULT CALLBACK kit_list_view_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    List *list = list_of(hwnd);
    PAINTSTRUCT paint;
    POINT point = {(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)};
    LVITEMA item;
    Look look;
    int index = (int)wparam, count = 0;
    if (message == WM_NCCREATE) {
        if (!(list = calloc(1, sizeof *list))) return FALSE;
        list->color = list->back = list->text_back = CLR_NONE;
        window_of(hwnd)->data = list;
        return TRUE;
    }
    if (!list) return kit_default(hwnd, message, wparam, lparam);
    switch (message) {
    case WM_CREATE: ask_letters(hwnd, ((const CREATESTRUCTA *)lparam)->hwndParent); return 0;
    case WM_NOTIFYFORMAT:
        if (lparam == NF_REQUERY) ask_letters(hwnd, (HWND)wparam);
        return list->wide ? NFR_UNICODE : NFR_ANSI;
    case WM_NCDESTROY: forget(hwnd); return 0;
    case WM_SETFONT: list->font = (HFONT)wparam, list->widest = 0; InvalidateRect(hwnd, NULL, TRUE); return 0;
    case WM_GETFONT: return (LRESULT)list->font;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_ERASEBKGND: return TRUE;
    case WM_SIZE: kit_list_scroll(hwnd, list->top); return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE: InvalidateRect(hwnd, NULL, TRUE); return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: mouse_down(hwnd, point, wparam, message == WM_LBUTTONDBLCLK, false); return 0;
    case WM_RBUTTONDOWN: mouse_down(hwnd, point, wparam, false, true); return 0;
    case WM_RBUTTONUP:
        look = kit_list_look(hwnd);
        index = kit_list_hit(hwnd, &look, point, &(UINT){0}, &count);
        if (notify(hwnd, NM_RCLICK, index, count, 0, 0, point) || !list_of(hwnd)) return 0;
        break;
    case WM_MOUSEMOVE:
        if (list->dragging) drag_bar(hwnd, point);
        return 0;
    case WM_LBUTTONUP:
        if (list->dragging) list->dragging = false, ReleaseCapture();
        return 0;
    case WM_MOUSEWHEEL: kit_list_scroll(hwnd, list->top - ((window_of(hwnd)->style & LVS_TYPEMASK) == LVS_REPORT ? 3 : 1) * (SHORT)HIWORD(wparam) / WHEEL_DELTA); return 0;
    case WM_KEYDOWN: key(hwnd, wparam); return 0;
    case WM_CHAR: letter(hwnd, wparam); return 0;
    case WM_PAINT:
        if (!BeginPaint(hwnd, &paint)) return 0;
        kit_list_draw(hwnd, paint.hdc);
        EndPaint(hwnd, &paint);
        return 0;
    case LVM_GETITEMW:
    case LVM_SETITEMW:
    case LVM_INSERTITEMW:
    case LVM_INSERTCOLUMNW:
    case LVM_GETCOLUMNW:
    case LVM_SETCOLUMNW:
    case LVM_GETITEMTEXTW:
    case LVM_FINDITEMW:
    case LVM_SETITEMTEXTW: return wide_message(hwnd, message, wparam, lparam);
    case LVM_INSERTCOLUMNA: return insert_column(hwnd, index, (const LVCOLUMNA *)lparam);
    case LVM_SETCOLUMNA: return set_column(hwnd, index, (const LVCOLUMNA *)lparam);
    case LVM_GETCOLUMNA: return get_column(list, index, (LVCOLUMNA *)lparam);
    case LVM_DELETECOLUMN: return delete_column(hwnd, index);
    case LVM_GETCOLUMNWIDTH:
        if ((window_of(hwnd)->style & LVS_TYPEMASK) == LVS_LIST) return kit_list_look(hwnd).cell.cx;
        return index >= 0 && index < list->column_count ? list->columns[index].width : 0;
    case LVM_SETCOLUMNWIDTH:
        if ((window_of(hwnd)->style & LVS_TYPEMASK) == LVS_LIST) return list->list_width = max((short)lparam, 0), kit_list_scroll(hwnd, list->top), TRUE;
        if (index < 0 || index >= list->column_count || (short)lparam < LVSCW_AUTOSIZE_USEHEADER) return FALSE;
        count = (short)lparam < 0 ? kit_list_fitting(hwnd, index, (short)lparam == LVSCW_AUTOSIZE_USEHEADER) : (short)lparam;
        if (!list_of(hwnd)) return FALSE;
        list->columns[index].width = count;
        InvalidateRect(hwnd, NULL, TRUE);
        return TRUE;
    case LVM_GETIMAGELIST: return index >= LVSIL_NORMAL && index <= LVSIL_STATE ? (LRESULT)list->images[index] : 0;
    case LVM_SETIMAGELIST: return set_images(hwnd, index, (HIMAGELIST)lparam);
    case LVM_INSERTITEMA: return insert_item(hwnd, (const LVITEMA *)lparam);
    case LVM_SETITEMA: return set_item(hwnd, ((const LVITEMA *)lparam)->iItem, (const LVITEMA *)lparam);
    case LVM_GETITEMA: return get_item(hwnd, (LVITEMA *)lparam);
    /* These two look only at the column and the text. */
    case LVM_SETITEMTEXTA:
        item = (LVITEMA){.mask = LVIF_TEXT, .iSubItem = ((LVITEMA *)lparam)->iSubItem, .pszText = ((LVITEMA *)lparam)->pszText};
        return set_item(hwnd, index, &item);
    case LVM_GETITEMTEXTA:
        item = (LVITEMA){.mask = LVIF_TEXT, .iItem = index, .iSubItem = ((LVITEMA *)lparam)->iSubItem, .pszText = ((LVITEMA *)lparam)->pszText,
                         .cchTextMax = ((LVITEMA *)lparam)->cchTextMax};
        return get_item(hwnd, &item) && item.pszText ? (LRESULT)strlen(item.pszText) : 0;
    case LVM_DELETEITEM: list->widest = 0; return delete_item(hwnd, index, true);
    case LVM_DELETEALLITEMS: delete_all(hwnd); return TRUE;
    case LVM_GETITEMCOUNT: return list->row_count;
    case LVM_SETITEMCOUNT: return set_count(hwnd, index);
    case LVM_GETNEXTITEM: return next_row(list, index, LOWORD(lparam));
    case LVM_GETSELECTEDCOUNT:
        for (index = -1; (index = next_row(list, index, LVNI_SELECTED)) >= 0;) ++count;
        return count;
    case LVM_SETITEMSTATE: set_state(hwnd, index, ((LVITEMA *)lparam)->state, ((LVITEMA *)lparam)->stateMask); return TRUE;
    case LVM_GETITEMSTATE: return kit_list_state(hwnd, index) & (UINT)lparam;
    case LVM_GETCALLBACKMASK: return list->asked_states;
    case LVM_SETCALLBACKMASK: list->asked_states = (UINT)wparam; return TRUE;
    case LVM_SORTITEMS:
        if (has_style(hwnd, LVS_OWNERDATA)) return FALSE;
        sort_rows(list, (PFNLVCOMPARE)lparam, (LPARAM)wparam);
        InvalidateRect(hwnd, NULL, TRUE);
        return TRUE;
    case LVM_FINDITEMA: return find_row(hwnd, max((int)wparam, -1), (const LVFINDINFOA *)lparam);
    case LVM_ENSUREVISIBLE: kit_list_show(hwnd, index); return TRUE;
    case LVM_GETITEMRECT: return item_rect(hwnd, index, (RECT *)lparam);
    case LVM_GETITEMPOSITION: return item_place(hwnd, index, (POINT *)lparam);
    case LVM_SETITEMPOSITION: return put_item(hwnd, index, point);
    case LVM_SETITEMPOSITION32: return put_item(hwnd, index, *(const POINT *)lparam);
    case LVM_ARRANGE:
        for (int i = 0; i < list->row_count; ++i) list->rows[i].placed = false;
        kit_list_scroll(hwnd, list->top);
        return TRUE;
    case LVM_HITTEST:
    case LVM_SUBITEMHITTEST: return hit_test(hwnd, (LVHITTESTINFO *)lparam, message == LVM_SUBITEMHITTEST);
    case LVM_GETTOPINDEX: return (window_of(hwnd)->style & LVS_TYPEMASK) == LVS_REPORT ? list->top : (window_of(hwnd)->style & LVS_TYPEMASK) == LVS_LIST ? list->top * kit_list_look(hwnd).per_line : 0;
    case LVM_GETCOUNTPERPAGE:
        look = kit_list_look(hwnd);
        return look.view == LVS_REPORT || look.view == LVS_LIST ? look.fit * look.per_line : list->row_count;
    case LVM_GETITEMSPACING:
        look = kit_list_look(hwnd);
        return MAKELONG(look.cell.cx, look.cell.cy);
    case LVM_SETICONSPACING:
        look = kit_list_look(hwnd);
        list->spacing = lparam == -1 ? (SIZE){0, 0} : (SIZE){LOWORD(lparam) ? LOWORD(lparam) : list->spacing.cx, HIWORD(lparam) ? HIWORD(lparam) : list->spacing.cy};
        kit_list_scroll(hwnd, list->top);
        return MAKELONG(look.cell.cx, look.cell.cy);
    case LVM_REDRAWITEMS:
    case LVM_UPDATE: InvalidateRect(hwnd, NULL, TRUE); return TRUE;
    case LVM_GETBKCOLOR: return list->back;
    case LVM_GETTEXTCOLOR: return list->color;
    case LVM_GETTEXTBKCOLOR: return list->text_back;
    case LVM_SETBKCOLOR: return swap(hwnd, &list->back, (COLORREF)lparam);
    case LVM_SETTEXTCOLOR: return swap(hwnd, &list->color, (COLORREF)lparam);
    case LVM_SETTEXTBKCOLOR: return swap(hwnd, &list->text_back, (COLORREF)lparam);
    case LVM_GETEXTENDEDLISTVIEWSTYLE: return list->extended;
    case LVM_SETEXTENDEDLISTVIEWSTYLE: return set_extended(hwnd, (DWORD)wparam, (DWORD)lparam);
    }
    return kit_default(hwnd, message, wparam, lparam);
}
