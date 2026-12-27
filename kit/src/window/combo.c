/* The combo box: a field with a list of items and one selection. */
#include "window.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct ComboItem { char *text; LPARAM data; } ComboItem;
typedef struct Combo {
    ComboItem *items;
    int count, room, selection, dropped, list_height;
} Combo;

static void free_items(Combo *combo)
{
    for (int i = 0; i < combo->count; ++i) free(combo->items[i].text);
    free(combo->items);
    combo->items = NULL;
    combo->count = combo->room = 0;
    combo->selection = -1;
}

static int insert_item(Combo *combo, int at, const char *text, LPARAM data)
{
    if (at < 0 || at > combo->count) at = combo->count;
    if (combo->count == combo->room) {
        int room = combo->room ? combo->room * 2 : 8;
        ComboItem *items = realloc(combo->items, (size_t)room * sizeof *items);
        if (!items) return CB_ERRSPACE;
        combo->items = items;
        combo->room = room;
    }
    if (at < combo->count) memmove(&combo->items[at + 1], &combo->items[at], (size_t)(combo->count - at) * sizeof *combo->items);
    char *copy = strdup(text ? text : "");
    if (!copy) return CB_ERRSPACE;
    combo->items[at] = (ComboItem){copy, data};
    ++combo->count;
    if (combo->selection >= at) ++combo->selection;
    return at;
}

static const char *selected_text(const Combo *combo)
{
    return combo->selection >= 0 && combo->selection < combo->count ? combo->items[combo->selection].text : "";
}

static int closed_height(Window *window)
{
    TEXTMETRICA metrics = {0};
    HDC dc = window->dc;
    HGDIOBJ before = NULL;
    if (dc) {
        before = SelectObject(dc, window->font ? window->font : GetStockObject(SYSTEM_FONT));
        if (!GetTextMetricsA(dc, &metrics)) metrics.tmHeight = 13;
        SelectObject(dc, before);
    } else {
        metrics.tmHeight = 13;
    }
    return max((int)metrics.tmHeight + 6, 12);
}

static void fit_closed_height(HWND hwnd, Window *window)
{
    int kind = window->style & 3;
    if (kind != CBS_DROPDOWN && kind != CBS_DROPDOWNLIST) return;
    int field = closed_height(window);
    if (height_of(window) != field)
        SetWindowPos(hwnd, NULL, 0, 0, width_of(window), field, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void paint_combo(Window *window, Combo *combo)
{
    PAINTSTRUCT paint;
    HWND hwnd = handle_of(window);
    HDC dc = BeginPaint(hwnd, &paint);
    RECT all = {0, 0, width_of(window), height_of(window)};
    HBRUSH brush = kit_control_colors(window, dc, WM_CTLCOLORLISTBOX);
    FillRect(dc, &all, brush);
    kit_sunken(dc, all);
    RECT inner = {all.left + 2, all.top + 2, all.right - 2, all.bottom - 2};
    int arrow_width = min(16, max(inner.right - inner.left - 1, 1));
    RECT field = {inner.left, inner.top, max(inner.right - arrow_width, inner.left), inner.bottom};
    RECT arrow = {field.right, inner.top, inner.right, inner.bottom};
    if (arrow.right > arrow.left) {
        kit_fill(dc, arrow.left, arrow.top, arrow.right, arrow.bottom, GetSysColor(COLOR_3DFACE));
        int mid = (arrow.left + arrow.right) / 2, middle = (arrow.top + arrow.bottom) / 2;
        kit_fill(dc, mid - 3, middle, mid + 3, middle + 2, 0);
        kit_fill(dc, mid - 2, middle + 2, mid + 2, middle + 3, 0);
        kit_fill(dc, mid - 1, middle + 3, mid + 1, middle + 4, 0);
    }
    RECT text = {field.left + 3, field.top, max(field.right - 2, field.left), field.bottom};
    if (window->font) SelectObject(dc, window->font);
    SetBkMode(dc, TRANSPARENT);
    if (window->style & WS_DISABLED) SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
    const char *shown = selected_text(combo);
    if (!*shown && window->text) shown = window->text;
    DrawTextA(dc, shown, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    EndPaint(hwnd, &paint);
}

static int find_item(const Combo *combo, int after, const char *text, bool exact)
{
    size_t length = text ? strlen(text) : 0;
    for (int i = after + 1; i < combo->count; ++i) {
        if (exact ? !strcasecmp(combo->items[i].text, text) : !strncasecmp(combo->items[i].text, text, length)) return i;
    }
    return CB_ERR;
}

LRESULT CALLBACK kit_combo_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Combo *fresh = calloc(1, sizeof(Combo));
        if (!fresh) return FALSE;
        fresh->selection = -1;
        fresh->list_height = height_of(window);
        window->data = fresh;
        return TRUE;
    }
    Combo *combo = window->data;
    switch (message) {
    case WM_NCDESTROY:
        free_items(combo);
        free(combo);
        window->data = NULL;
        return 0;
    case WM_SETFONT:
        window->font = (HFONT)wparam;
        fit_closed_height(hwnd, window);
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    case WM_GETDLGCODE: return 0x81; /* arrows and characters */
    case CB_ADDSTRING: return insert_item(combo, combo->count, lparam ? (const char *)lparam : "", 0);
    case CB_INSERTSTRING:
        if (wparam == (WPARAM)-1) return insert_item(combo, combo->count, lparam ? (const char *)lparam : "", 0);
        return insert_item(combo, (int)wparam, lparam ? (const char *)lparam : "", 0);
    case CB_DELETESTRING: {
        int at = (int)wparam;
        if (at < 0 || at >= combo->count) return CB_ERR;
        free(combo->items[at].text);
        if (at < combo->count - 1) memmove(&combo->items[at], &combo->items[at + 1], (size_t)(combo->count - at - 1) * sizeof *combo->items);
        --combo->count;
        if (combo->selection == at) combo->selection = -1;
        else if (combo->selection > at) --combo->selection;
        InvalidateRect(hwnd, NULL, TRUE);
        return combo->count;
    }
    case CB_RESETCONTENT:
        free_items(combo);
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    case CB_GETCOUNT: return combo->count;
    case CB_GETCURSEL: return combo->selection;
    case CB_SETCURSEL:
        combo->selection = (int)wparam >= 0 && (int)wparam < combo->count ? (int)wparam : -1;
        InvalidateRect(hwnd, NULL, TRUE);
        return combo->selection < 0 ? CB_ERR : combo->selection;
    case CB_GETLBTEXT: {
        int at = (int)wparam;
        if (at < 0 || at >= combo->count) return CB_ERR;
        const char *text = combo->items[at].text;
        if (lparam) strcpy((char *)lparam, text);
        return (LRESULT)strlen(text);
    }
    case CB_GETLBTEXTLEN: {
        int at = (int)wparam;
        return at >= 0 && at < combo->count ? (LRESULT)strlen(combo->items[at].text) : CB_ERR;
    }
    case CB_GETITEMDATA: {
        int at = (int)wparam;
        return at >= 0 && at < combo->count ? combo->items[at].data : CB_ERR;
    }
    case CB_SETITEMDATA: {
        int at = (int)wparam;
        if (at < 0 || at >= combo->count) return CB_ERR;
        combo->items[at].data = lparam;
        return TRUE;
    }
    case CB_FINDSTRING:
    case CB_FINDSTRINGEXACT:
        return find_item(combo, (int)wparam, lparam ? (const char *)lparam : "", message == CB_FINDSTRINGEXACT);
    case CB_SELECTSTRING: {
        int found = find_item(combo, (int)wparam, lparam ? (const char *)lparam : "", false);
        if (found >= 0) combo->selection = found, InvalidateRect(hwnd, NULL, TRUE);
        return found;
    }
    case CB_SHOWDROPDOWN:
        combo->dropped = wparam != 0;
        InvalidateRect(hwnd, NULL, TRUE);
        return TRUE;
    case CB_GETDROPPEDSTATE: return combo->dropped;
    case CB_GETDROPPEDCONTROLRECT:
        if (lparam) {
            RECT at = {window->place.left, window->place.top, window->place.right, window->place.top + max(combo->list_height, 1)};
            memcpy((void *)lparam, &at, sizeof at);
        }
        return TRUE;
    case CB_SETDROPPEDWIDTH: return 0;
    case WM_GETTEXT:
        if (lparam && wparam) {
            const char *text = selected_text(combo);
            strncpy((char *)lparam, text, (size_t)wparam - 1);
            ((char *)lparam)[(size_t)wparam - 1] = 0;
            return (LRESULT)strlen(text);
        }
        return 0;
    case WM_GETTEXTLENGTH: return (LRESULT)strlen(selected_text(combo));
    case WM_SETTEXT:
        if (lparam) {
            const char *text = (const char *)lparam;
            for (int i = 0; i < combo->count; ++i) {
                if (!strcasecmp(combo->items[i].text, text)) { combo->selection = i; break; }
            }
            free(window->text);
            window->text = strdup(text);
            InvalidateRect(hwnd, NULL, TRUE);
        }
        return TRUE;
    case WM_PAINT:
        paint_combo(window, combo);
        return 0;
    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        if (combo->count) {
            int next = combo->selection < 0 ? 0 : (combo->selection + 1) % combo->count;
            if (next != combo->selection) {
                combo->selection = next;
                InvalidateRect(hwnd, NULL, TRUE);
                kit_control_notify(window, CBN_SELCHANGE);
            }
        }
        return 0;
    case WM_KEYDOWN:
        if (!(window->style & WS_DISABLED) && combo->count) {
            int was = combo->selection;
            if (wparam == VK_UP) combo->selection = combo->selection <= 0 ? combo->count - 1 : combo->selection - 1;
            else if (wparam == VK_DOWN) combo->selection = combo->selection + 1 >= combo->count ? 0 : combo->selection + 1;
            else if (wparam == VK_HOME) combo->selection = 0;
            else if (wparam == VK_END) combo->selection = combo->count - 1;
            if (combo->selection != was) {
                InvalidateRect(hwnd, NULL, TRUE);
                kit_control_notify(window, CBN_SELCHANGE);
                return 0;
            }
        }
        return kit_default(hwnd, message, wparam, lparam);
    default:
        return kit_default(hwnd, message, wparam, lparam);
    }
}
