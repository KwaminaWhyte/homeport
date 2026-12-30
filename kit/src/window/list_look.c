/* A list view on the screen: where rows and icons go in its four views, the header, the bar, and what is under the mouse. */
#include "list.h"

#include <limits.h>
#include <string.h>

enum { PADDING = 6, BAR = 17, ABOVE = 2 /* an icon */, BELOW = 4, ROOM = 2 /* on both sides of a name */, BESIDE = 43 /* so much wider than a large icon is its place */, BOX = 13 };

static bool has_style(HWND hwnd, DWORD style) { return (window_of(hwnd)->style & style) != 0; }
static HGDIOBJ font_of(const List *list) { return list->font ? (HGDIOBJ)list->font : GetStockObject(SYSTEM_FONT); }

static SIZE picture_size(const List *list, int kind)
{
    int width = 0, height = 0;
    if (list->images[kind]) ImageList_GetIconSize(list->images[kind], &width, &height);
    return (SIZE){width, height};
}

static int text_width(HDC dc, const char *text)
{
    SIZE size = {0, 0};
    GetTextExtentPoint32A(dc, text, (int)strlen(text), &size);
    return size.cx;
}

/* Of the widest name. It is kept until a name, the font or a picture changes. */
static int widest_name(HWND hwnd, HDC dc)
{
    List *list = kit_list_of(hwnd);
    char room[LIST_TEXT];
    int width = 1;
    if (list->widest) return list->widest;
    for (int i = 0; i < list->row_count; ++i) {
        width = max(width, text_width(dc, kit_list_text(hwnd, i, 0, room)));
        if (!(list = kit_list_of(hwnd))) return width;
    }
    return list->widest = width;
}

static SIZE cell_of(HWND hwnd, HDC dc, int view, int letters)
{
    List *list = kit_list_of(hwnd);
    SIZE state = picture_size(list, LVSIL_STATE), small = picture_size(list, LVSIL_SMALL), large = picture_size(list, LVSIL_NORMAL);
    if (view == LVS_ICON) {
        SIZE cell = {max(GetSystemMetrics(SM_CXICONSPACING), large.cx + BESIDE), max(GetSystemMetrics(SM_CYICONSPACING), large.cy + ABOVE + BELOW + 2 * letters)};
        return (SIZE){list->spacing.cx ? list->spacing.cx : cell.cx, list->spacing.cy ? list->spacing.cy : cell.cy};
    }
    SIZE cell = {0, max(letters, max(small.cy, state.cy)) + 1};
    if (view == LVS_REPORT) return cell;
    cell.cx = view == LVS_LIST && list->list_width ? list->list_width : widest_name(hwnd, dc) + state.cx + small.cx + 2 * ROOM + PADDING;
    return cell;
}

static int over(int value, int by) { return (value + by - 1) / by; }

/* How many lines there are, when the program may have put icons anywhere. */
static int lines_of(const List *list, const Look *look)
{
    int lines = over(list->row_count, look->per_line);
    for (int i = 0; i < list->row_count && look->view != LVS_LIST; ++i) {
        const Row *row = &list->rows[i];
        if (row->placed) lines = max(lines, look->sideways ? over(row->at.x + look->cell.cx / 2, look->cell.cx) : over(row->at.y + look->cell.cy / 2, look->cell.cy));
    }
    return lines;
}

Look kit_list_look(HWND hwnd)
{
    TEXTMETRICA metrics = {.tmHeight = 13};
    Look look = {.view = (int)(window_of(hwnd)->style & LVS_TYPEMASK), .per_line = 1, .fit = 1};
    HDC dc = GetDC(hwnd);
    SelectObject(dc, font_of(kit_list_of(hwnd)));
    GetTextMetricsA(dc, &metrics);
    look.cell = cell_of(hwnd, dc, look.view, metrics.tmHeight);
    ReleaseDC(hwnd, dc);
    GetClientRect(hwnd, &look.area);
    RECT all = look.area;
    const List *list = kit_list_of(hwnd);
    if (!list) return look;
    if (look.view == LVS_REPORT) {
        look.header = has_style(hwnd, LVS_NOCOLUMNHEADER) ? 0 : metrics.tmHeight + 4;
        look.area.top = look.header, look.lines = list->row_count, look.fit = max((all.bottom - look.header) / look.cell.cy, 1);
    } else {
        look.sideways = look.view == LVS_LIST || has_style(hwnd, LVS_ALIGNLEFT);
        for (int bar = 0; bar < 2; ++bar) { /* the bar takes room, too */
            int width = max(look.area.right, 1), height = max(look.area.bottom, 1);
            look.per_line = max(1, look.sideways ? height / look.cell.cy : width / look.cell.cx);
            look.lines = lines_of(list, &look), look.fit = max(1, look.sideways ? width / look.cell.cx : height / look.cell.cy);
            if (bar || look.lines <= look.fit || has_style(hwnd, LVS_NOSCROLL)) break;
            if (look.sideways) look.area.bottom -= BAR;
            else look.area.right -= BAR;
        }
    }
    if (look.lines <= look.fit || has_style(hwnd, LVS_NOSCROLL)) return look;
    int start = look.sideways ? 0 : look.header, length = (look.sideways ? all.right : all.bottom) - start;
    int size = max(length * look.fit / look.lines, 8), at = start + (length - size) * list->top / (look.lines - look.fit);
    if (look.sideways) look.bar = (RECT){0, all.bottom - BAR, all.right, all.bottom}, look.thumb = (RECT){at, look.bar.top, at + size, all.bottom};
    else look.bar = (RECT){all.right - BAR, start, all.right, all.bottom}, look.thumb = (RECT){look.bar.left, at, all.right, at + size};
    return look;
}

static RECT box(int x, int y, int width, int height) { return (RECT){x, y, x + width, y + height}; }

RECT kit_list_place(HWND hwnd, const Look *look, int index, int part)
{
    const List *list = kit_list_of(hwnd);
    const Row *row = &list->rows[index];
    SIZE state = picture_size(list, LVSIL_STATE), own = picture_size(list, look->view == LVS_ICON ? LVSIL_NORMAL : LVSIL_SMALL);
    int line = index / look->per_line - list->top, slot = index % look->per_line, first = 0, whole = look->cell.cx;
    POINT at = look->sideways ? (POINT){line * look->cell.cx, slot * look->cell.cy} : (POINT){slot * look->cell.cx, line * look->cell.cy};
    if (row->placed && look->view != LVS_LIST && look->view != LVS_REPORT) {
        at = (POINT){row->at.x - (look->sideways ? list->top * look->cell.cx : 0), row->at.y - (look->sideways ? 0 : list->top * look->cell.cy)};
        if (look->view == LVS_ICON) at.x -= (look->cell.cx - own.cx) / 2, at.y -= ABOVE;
    }
    if (look->view == LVS_REPORT) {
        at = (POINT){0, look->header + line * look->cell.cy}, first = list->column_count ? list->columns[0].width : 0, whole = 0;
        for (int c = 0; c < list->column_count; ++c) whole += list->columns[c].width;
        if (part == LVIR_BOUNDS) return box(0, at.y, whole, look->cell.cy);
    }
    char room[LIST_TEXT];
    HDC dc = GetDC(hwnd);
    SelectObject(dc, font_of(list));
    const char *text = part == LVIR_ICON || part == STATE_PART ? "" : kit_list_text(hwnd, index, 0, room);
    RECT label = {0, 0, look->cell.cx - 2 * ROOM, 0}, icon, mark, out;
    if (look->view == LVS_ICON) {
        icon = box(at.x + (look->cell.cx - own.cx) / 2, at.y + ABOVE, own.cx, own.cy);
        mark = box(icon.left - state.cx, icon.bottom - state.cy, state.cx, state.cy);
        DrawTextA(dc, text, -1, &label, DT_CALCRECT | DT_CENTER | DT_NOPREFIX | (has_style(hwnd, LVS_NOLABELWRAP) ? DT_SINGLELINE : DT_WORDBREAK));
        int width = min(label.right - label.left + 2 * ROOM, look->cell.cx), height = min(label.bottom - label.top, look->cell.cy - ABOVE - own.cy - BELOW);
        label = box(at.x + (look->cell.cx - width) / 2, icon.bottom + BELOW, width, height);
    } else {
        int middle = at.y + look->cell.cy / 2, x = at.x + state.cx + own.cx;
        mark = box(at.x, middle - state.cy / 2, state.cx, state.cy), icon = box(at.x + state.cx, middle - own.cy / 2, own.cx, own.cy);
        int most = look->view == LVS_REPORT ? max(first - x, 0) : max(look->cell.cx - x + at.x, 0), pad = look->view == LVS_REPORT ? PADDING : ROOM;
        label = box(x, at.y, look->view == LVS_REPORT && part == LVIR_LABEL ? most : min(text_width(dc, text) + 2 * pad, most), look->cell.cy);
    }
    ReleaseDC(hwnd, dc);
    if (part == LVIR_LABEL) return label;
    if (part == LVIR_ICON) return icon;
    if (part == STATE_PART) return mark;
    return UnionRect(&out, &icon, &label), out;
}

int kit_list_hit(HWND hwnd, const Look *look, POINT point, UINT *flags, int *column)
{
    const List *list = kit_list_of(hwnd);
    int from = list->top * look->per_line, to = list->row_count, x = 0;
    *flags = LVHT_NOWHERE, *column = 0;
    if (point.y < look->header || PtInRect(&look->bar, point)) return -1;
    if (look->view == LVS_REPORT) {
        from += (point.y - look->header) / look->cell.cy, to = min(to, from + 1);
        for (; *column < list->column_count && point.x >= x + list->columns[*column].width; ++*column) x += list->columns[*column].width;
        if (*column == list->column_count) return -1;
    }
    for (int i = look->view == LVS_REPORT || look->view == LVS_LIST ? from : 0; i < to; ++i) {
        const RECT mark = kit_list_place(hwnd, look, i, STATE_PART), icon = kit_list_place(hwnd, look, i, LVIR_ICON), label = kit_list_place(hwnd, look, i, LVIR_LABEL);
        if (!kit_list_of(hwnd)) return -1;
        UINT part = PtInRect(&mark, point) ? LVHT_ONITEMSTATEICON : PtInRect(&icon, point) ? LVHT_ONITEMICON : PtInRect(&label, point) ? LVHT_ONITEMLABEL : 0;
        if (*column || (!part && look->view == LVS_REPORT)) part = !*column || kit_list_of(hwnd)->extended & LVS_EX_FULLROWSELECT ? LVHT_ONITEMLABEL : LVHT_NOWHERE;
        if (part) return *flags = part, i;
    }
    return -1;
}

void kit_list_scroll(HWND hwnd, int top)
{
    Look look = kit_list_look(hwnd);
    if (!kit_list_of(hwnd)) return;
    kit_list_of(hwnd)->top = max(0, min(top, look.lines - look.fit));
    InvalidateRect(hwnd, NULL, TRUE);
}

void kit_list_show(HWND hwnd, int index)
{
    Look look = kit_list_look(hwnd);
    const List *list = kit_list_of(hwnd);
    if (!list) return;
    int line = index / look.per_line, top = list->top;
    if (index >= 0 && index < list->row_count && list->rows[index].placed && look.view != LVS_LIST && look.view != LVS_REPORT)
        line = look.sideways ? list->rows[index].at.x / look.cell.cx : list->rows[index].at.y / look.cell.cy;
    kit_list_scroll(hwnd, line < top ? line : line >= top + look.fit ? line - look.fit + 1 : top);
}

/* As wide as its longest text, and with `header` no narrower than its title; the last one then takes the room that is left. */
int kit_list_fitting(HWND hwnd, int column, bool header)
{
    List *list = kit_list_of(hwnd);
    char room[LIST_TEXT];
    HDC dc = GetDC(hwnd);
    int width = 0, before = 0, pictures = column ? 0 : picture_size(list, LVSIL_STATE).cx + picture_size(list, LVSIL_SMALL).cx;
    RECT area;
    SelectObject(dc, font_of(list));
    for (int i = 0; kit_list_of(hwnd) && i < list->row_count; ++i) width = max(width, text_width(dc, kit_list_text(hwnd, i, column, room)) + pictures + 2 * PADDING);
    if (!kit_list_of(hwnd) || column >= list->column_count) return ReleaseDC(hwnd, dc), 0;
    int title = text_width(dc, list->columns[column].text);
    ReleaseDC(hwnd, dc);
    if (!header) return max(width, 2 * PADDING);
    width = max(width, title + 2 * PADDING);
    for (int i = 0; i < column; ++i) before += list->columns[i].width;
    GetClientRect(hwnd, &area);
    return column == list->column_count - 1 ? max(width, area.right - before) : width;
}

static void draw_text(HDC dc, const char *text, RECT cell, int format)
{
    cell.left += PADDING, cell.right -= PADDING;
    UINT align = format == LVCFMT_RIGHT ? DT_RIGHT : format == LVCFMT_CENTER ? DT_CENTER : DT_LEFT;
    if (cell.left < cell.right) DrawTextA(dc, text, -1, &cell, align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

/* The picture for a row's state, whose numbers begin at 1, and its own. */
static void draw_pictures(HWND hwnd, HDC dc, const Look *look, int index, UINT state)
{
    RECT mark = kit_list_place(hwnd, look, index, STATE_PART), icon = kit_list_place(hwnd, look, index, LVIR_ICON);
    int number = (int)((state & LVIS_STATEIMAGEMASK) >> 12), own = kit_list_image(hwnd, index);
    const List *list = kit_list_of(hwnd);
    if (!list) return;
    HIMAGELIST pictures = list->images[look->view == LVS_ICON ? LVSIL_NORMAL : LVSIL_SMALL];
    if (number && list->images[LVSIL_STATE]) ImageList_Draw(list->images[LVSIL_STATE], number - 1, dc, mark.left, mark.top, ILD_TRANSPARENT);
    if (own >= 0 && pictures) ImageList_Draw(pictures, own, dc, icon.left, icon.top, ILD_TRANSPARENT);
}

typedef struct Ink { bool focused, show; COLORREF text, behind; } Ink;

static void draw_report_row(HWND hwnd, HDC dc, const Look *look, int index, const Ink *ink)
{
    const List *list = kit_list_of(hwnd);
    UINT state = kit_list_state(hwnd, index);
    int y = look->header + (index - list->top) * look->cell.cy, x = 0;
    char room[LIST_TEXT];
    for (int c = 0; kit_list_of(hwnd) && index < list->row_count && c < list->column_count; x += list->columns[c++].width) {
        RECT cell = {x, y, x + list->columns[c].width, y + look->cell.cy};
        bool lit = ink->show && state & LVIS_SELECTED && (!c || list->extended & LVS_EX_FULLROWSELECT);
        HBRUSH own = !lit && ink->behind != CLR_NONE ? CreateSolidBrush(ink->behind) : NULL;
        if (lit) FillRect(dc, &cell, GetSysColorBrush(ink->focused ? COLOR_HIGHLIGHT : COLOR_BTNFACE));
        if (own) FillRect(dc, &cell, own), DeleteObject(own);
        if (!c) draw_pictures(hwnd, dc, look, index, state), cell.left = kit_list_of(hwnd) ? min(kit_list_place(hwnd, look, index, LVIR_LABEL).left, cell.right) : 0;
        if (!kit_list_of(hwnd)) return;
        SetTextColor(dc, lit && ink->focused ? GetSysColor(COLOR_HIGHLIGHTTEXT) : ink->text);
        const char *text = kit_list_text(hwnd, index, c, room);
        if (!kit_list_of(hwnd)) return;
        draw_text(dc, text, cell, list->columns[c].format);
    }
    RECT whole = {0, y, x, y + look->cell.cy - 1};
    if (ink->focused && state & LVIS_FOCUSED) DrawFocusRect(dc, &whole);
}

static void draw_icon_row(HWND hwnd, HDC dc, const Look *look, int index, const Ink *ink)
{
    char room[LIST_TEXT];
    UINT state = kit_list_state(hwnd, index);
    if (!kit_list_of(hwnd)) return;
    bool lit = ink->show && state & LVIS_SELECTED;
    draw_pictures(hwnd, dc, look, index, state);
    if (!kit_list_of(hwnd) || index >= kit_list_of(hwnd)->row_count) return;
    RECT label = kit_list_place(hwnd, look, index, LVIR_LABEL);
    const char *text = kit_list_text(hwnd, index, 0, room);
    HBRUSH own = !lit && ink->behind != CLR_NONE ? CreateSolidBrush(ink->behind) : NULL;
    if (lit) FillRect(dc, &label, GetSysColorBrush(ink->focused ? COLOR_HIGHLIGHT : COLOR_BTNFACE));
    if (own) FillRect(dc, &label, own), DeleteObject(own);
    SetTextColor(dc, lit && ink->focused ? GetSysColor(COLOR_HIGHLIGHTTEXT) : ink->text);
    RECT letters = {label.left + ROOM, label.top, label.right - ROOM, label.bottom};
    if (look->view == LVS_ICON) DrawTextA(dc, text, -1, &letters, DT_CENTER | DT_NOPREFIX | DT_END_ELLIPSIS | (has_style(hwnd, LVS_NOLABELWRAP) ? DT_SINGLELINE : DT_WORDBREAK));
    else DrawTextA(dc, text, -1, &letters, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    if (ink->focused && state & LVIS_FOCUSED) DrawFocusRect(dc, &label);
}

static void draw_lines_and_header(const List *list, HDC dc, const Look *look, RECT area)
{
    if (list->extended & LVS_EX_GRIDLINES) {
        for (int y = look->header + look->cell.cy - 1; y < area.bottom; y += look->cell.cy) FillRect(dc, &(RECT){0, y, area.right, y + 1}, GetSysColorBrush(COLOR_BTNFACE));
        for (int c = 0, x = 0; c < list->column_count; ++c) {
            x += list->columns[c].width;
            FillRect(dc, &(RECT){x - 1, look->header, x, area.bottom}, GetSysColorBrush(COLOR_BTNFACE));
        }
    }
    if (!look->header) return;
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    for (int c = 0, x = 0; c <= list->column_count; ++c) {
        RECT cell = {x, 0, c < list->column_count ? x + list->columns[c].width : max(area.right + 2, x), look->header};
        DrawEdge(dc, &cell, EDGE_RAISED, BF_RECT | BF_SOFT | BF_MIDDLE);
        if (c < list->column_count) draw_text(dc, list->columns[c].text, cell, list->columns[c].format), x = cell.right;
    }
}

void kit_list_draw(HWND hwnd, HDC dc)
{
    Look look = kit_list_look(hwnd);
    const List *list = kit_list_of(hwnd);
    if (!list) return;
    RECT area;
    bool focused = GetFocus() == hwnd;
    const Ink ink = {focused, focused || has_style(hwnd, LVS_SHOWSELALWAYS), list->color == CLR_NONE ? GetSysColor(COLOR_WINDOWTEXT) : list->color, list->text_back};
    HBRUSH own = list->back == CLR_NONE ? NULL : CreateSolidBrush(list->back);
    GetClientRect(hwnd, &area);
    FillRect(dc, &area, own ? own : GetSysColorBrush(COLOR_WINDOW));
    if (own) DeleteObject(own);
    SelectObject(dc, font_of(list));
    SetBkMode(dc, TRANSPARENT);
    int from = look.view == LVS_REPORT || look.view == LVS_LIST ? list->top * look.per_line : 0; /* an icon may be anywhere */
    int to = look.view == LVS_REPORT || look.view == LVS_LIST ? from + (look.fit + 1) * look.per_line : INT_MAX;
    for (int i = from; kit_list_of(hwnd) && i < list->row_count && i < to; ++i) {
        int line = i / look.per_line - list->top;
        if (!list->rows[i].placed && (line < 0 || line > look.fit)) continue;
        if (look.view == LVS_REPORT) draw_report_row(hwnd, dc, &look, i, &ink);
        else draw_icon_row(hwnd, dc, &look, i, &ink);
    }
    if (!kit_list_of(hwnd)) return;
    if (look.view == LVS_REPORT) draw_lines_and_header(list, dc, &look, area);
    if (IsRectEmpty(&look.bar)) return;
    FillRect(dc, &look.bar, GetSysColorBrush(COLOR_SCROLLBAR));
    DrawEdge(dc, &look.thumb, EDGE_RAISED, BF_RECT | BF_MIDDLE);
}

/* The two boxes for LVS_EX_CHECKBOXES and TVS_CHECKBOXES: empty, and ticked. A tree counts from 1, so it wants one picture before them. */
HIMAGELIST kit_list_boxes(int before_them)
{
    const int count = before_them + 2;
    HIMAGELIST boxes = ImageList_Create(BOX + 3, BOX + 3, ILC_COLOR24, count, 0);
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP both = CreateCompatibleBitmap(screen, count * (BOX + 3), BOX + 3);
    HGDIOBJ before = SelectObject(dc, both);
    FillRect(dc, &(RECT){0, 0, count * (BOX + 3), BOX + 3}, GetSysColorBrush(COLOR_WINDOW));
    for (int i = 0; i < 2; ++i) {
        RECT place = box((before_them + i) * (BOX + 3) + 2, 2, BOX, BOX);
        DrawFrameControl(dc, &place, DFC_BUTTON, DFCS_BUTTONCHECK | DFCS_FLAT | (i ? DFCS_CHECKED : 0));
    }
    SelectObject(dc, before), DeleteDC(dc), ReleaseDC(NULL, screen);
    ImageList_Add(boxes, both, NULL);
    DeleteObject(both);
    return boxes;
}
