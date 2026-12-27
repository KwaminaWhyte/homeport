/* The list box control: one choice among lines of text, each with a value of the program's own. */
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { BAR = 16, EDGE = 2 };

typedef struct Item { char *text; LONG_PTR data; } Item;
typedef struct List { Item *items; int count, room, chosen, top; } List;

static int line_height(const Window *window)
{
    TEXTMETRICA metrics;
    if (window->font) SelectObject(window->dc, window->font);
    return GetTextMetricsA(window->dc, &metrics) && metrics.tmHeight > 0 ? metrics.tmHeight : 13;
}

static int visible_lines(const Window *window) { return max((height_of(window) - 2 * EDGE) / line_height(window), 1); }

static void changed(const Window *window) { InvalidateRect(handle_of(window), NULL, TRUE); }

static void scroll_to(const Window *window, List *list, int top)
{
    list->top = max(min(top, list->count - visible_lines(window)), 0);
    changed(window);
}

static void choose(const Window *window, List *list, int index)
{
    list->chosen = index;
    if (index >= 0 && index < list->top) scroll_to(window, list, index);
    if (index >= list->top + visible_lines(window)) scroll_to(window, list, index - visible_lines(window) + 1);
    changed(window);
}

static void rectangle(HDC dc, RECT rect, int color)
{
    kit_fill(dc, rect.left, rect.top, rect.right, rect.bottom, GetSysColor(color));
}

static void paint(const Window *window, const List *list)
{
    PAINTSTRUCT area;
    HDC dc = BeginPaint(handle_of(window), &area);
    RECT all = {0, 0, width_of(window), height_of(window)};
    FillRect(dc, &all, kit_control_colors(window, dc, WM_CTLCOLORLISTBOX));
    int height = line_height(window), lines = visible_lines(window), right = all.right - EDGE;
    if (list->count > lines) {
        int track = all.bottom - 2 * EDGE, thumb = max(track * lines / list->count, 8);
        int at = EDGE + (track - thumb) * list->top / (list->count - lines);
        right -= BAR;
        rectangle(dc, (RECT){right, EDGE, right + BAR, all.bottom - EDGE}, COLOR_3DFACE);
        rectangle(dc, (RECT){right + 2, at, right + BAR - 2, at + thumb}, COLOR_GRAYTEXT);
    }
    SetBkMode(dc, TRANSPARENT);
    for (int i = list->top; i < list->count && i < list->top + lines; ++i) {
        RECT row = {EDGE, EDGE + (i - list->top) * height, right, EDGE + (i - list->top + 1) * height};
        if (i == list->chosen) rectangle(dc, row, COLOR_HIGHLIGHT);
        SetTextColor(dc, GetSysColor(i == list->chosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
        row.left += 2;
        DrawTextA(dc, list->items[i].text, -1, &row, DT_SINGLELINE | DT_NOPREFIX);
    }
    if (window->style & WS_BORDER || window->ex_style & WS_EX_CLIENTEDGE) kit_sunken(dc, all);
    EndPaint(handle_of(window), &area);
}

static int insert(const Window *window, List *list, int at, const char *text)
{
    if (at < 0 || at > list->count) at = list->count;
    if (list->count == list->room) {
        int room = list->room ? list->room * 2 : 16;
        Item *items = realloc(list->items, (size_t)room * sizeof *items);
        if (!items) return LB_ERRSPACE;
        list->items = items, list->room = room;
    }
    char *copy = strdup(text ? text : "");
    if (!copy) return LB_ERRSPACE;
    memmove(&list->items[at + 1], &list->items[at], (size_t)(list->count - at) * sizeof *list->items);
    list->items[at] = (Item){copy, 0};
    ++list->count;
    if (list->chosen >= at) ++list->chosen;
    changed(window);
    return at;
}

static int add(const Window *window, List *list, const char *text)
{
    int at = list->count;
    if (window->style & LBS_SORT) {
        for (at = 0; at < list->count && strcasecmp(list->items[at].text, text ? text : "") <= 0;) ++at;
    }
    return insert(window, list, at, text);
}

static int find(const List *list, int after, const char *text, bool whole)
{
    size_t length = strlen(text);
    for (int i = 0; i < list->count; ++i) {
        int at = (after + 1 + i) % list->count;
        if (!strncasecmp(list->items[at].text, text, length) && (!whole || !list->items[at].text[length])) return at;
    }
    return LB_ERR;
}

static void clear(List *list)
{
    for (int i = 0; i < list->count; ++i) free(list->items[i].text);
    list->count = list->top = 0;
    list->chosen = LB_ERR;
}

static void pick(const Window *window, List *list, int index)
{
    if (index < 0 || index >= list->count || index == list->chosen) return;
    choose(window, list, index);
    if (window->style & LBS_NOTIFY) kit_control_notify(window, LBN_SELCHANGE);
}

static void mouse_down(const Window *window, List *list, LPARAM lparam, bool twice)
{
    int x = (SHORT)LOWORD(lparam), y = (SHORT)HIWORD(lparam), lines = visible_lines(window);
    SetFocus(handle_of(window));
    if (list->count > lines && x >= width_of(window) - EDGE - BAR) {
        scroll_to(window, list, (list->count - lines) * y / max(height_of(window), 1));
        return;
    }
    int index = list->top + (y - EDGE) / line_height(window);
    pick(window, list, index);
    if (twice && index < list->count && window->style & LBS_NOTIFY) kit_control_notify(window, LBN_DBLCLK);
}

LRESULT CALLBACK kit_list_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        List *made = calloc(1, sizeof *made);
        if (made) made->chosen = LB_ERR;
        return (window->data = made) != NULL;
    }
    List *list = window->data;
    int index = (int)wparam;
    Item *item = list && index >= 0 && index < list->count ? &list->items[index] : NULL;
    switch (message) {
    case WM_NCDESTROY: clear(list), free(list->items), free(list), window->data = NULL; return 0;
    case WM_PAINT: paint(window, list); return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: mouse_down(window, list, lparam, message == WM_LBUTTONDBLCLK); return 0;
    case WM_MOUSEWHEEL: scroll_to(window, list, list->top - (SHORT)HIWORD(wparam) / 40); return 0;
    case WM_KEYDOWN:
        if (wparam == VK_UP) pick(window, list, max(list->chosen - 1, 0));
        else if (wparam == VK_DOWN) pick(window, list, min(list->chosen + 1, list->count - 1));
        else if (wparam == VK_HOME) pick(window, list, 0);
        else if (wparam == VK_END) pick(window, list, list->count - 1);
        else if (wparam == VK_PRIOR) pick(window, list, max(list->chosen - visible_lines(window), 0));
        else if (wparam == VK_NEXT) pick(window, list, min(list->chosen + visible_lines(window), list->count - 1));
        return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        if (window->style & LBS_NOTIFY) kit_control_notify(window, message == WM_SETFOCUS ? LBN_SETFOCUS : LBN_KILLFOCUS);
        return 0;
    case LB_ADDSTRING: return add(window, list, (const char *)lparam);
    case LB_INSERTSTRING: return insert(window, list, index, (const char *)lparam);
    case LB_RESETCONTENT: clear(list), changed(window); return 0;
    case LB_GETCOUNT: return list->count;
    case LB_GETCURSEL: return list->chosen;
    case LB_SETCURSEL: choose(window, list, item ? index : LB_ERR); return item ? index : LB_ERR;
    case LB_GETSEL: return item ? index == list->chosen : LB_ERR;
    case LB_GETITEMDATA: return item ? item->data : LB_ERR;
    case LB_SETITEMDATA: return item ? (item->data = lparam, 0) : LB_ERR;
    case LB_GETTEXTLEN: return item ? (LRESULT)strlen(item->text) : LB_ERR;
    case LB_GETTEXT: return item ? (strcpy((char *)lparam, item->text), (LRESULT)strlen(item->text)) : LB_ERR;
    case LB_FINDSTRING: return find(list, index, (const char *)lparam, false);
    case LB_FINDSTRINGEXACT: return find(list, index, (const char *)lparam, true);
    case LB_SELECTSTRING: {
        int found = find(list, index, (const char *)lparam, false);
        if (found >= 0) choose(window, list, found);
        return found;
    }
    case LB_GETTOPINDEX: return list->top;
    case LB_SETTOPINDEX: return item ? (scroll_to(window, list, index), 0) : LB_ERR;
    case LB_GETITEMHEIGHT: return line_height(window);
    case LB_DELETESTRING:
        if (!item) return LB_ERR;
        free(item->text);
        memmove(item, item + 1, (size_t)(--list->count - index) * sizeof *item);
        list->chosen = list->chosen == index ? LB_ERR : list->chosen - (list->chosen > index);
        scroll_to(window, list, list->top);
        return list->count;
    }
    return kit_default(hwnd, message, wparam, lparam);
}
