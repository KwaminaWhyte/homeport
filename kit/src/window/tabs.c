/* The tab control of the common controls: one row of names over the area where the program shows a page. */
#include "window.h"

#include <commctrl.h>
#include <stdlib.h>
#include <string.h>

enum { MOST = 32, ROOM = 6, TALL = 20 };

typedef struct Tab { char text[64]; LPARAM data; } Tab;
typedef struct Tabs { int count, chosen; Tab tab[MOST]; } Tabs;

static RECT tab_place(const Window *window, const Tabs *tabs, int which)
{
    RECT place = {2, 2, 2, TALL};
    HGDIOBJ before = SelectObject(window->dc, window->font ? window->font : GetStockObject(SYSTEM_FONT));
    for (int i = 0; i <= which; ++i) {
        SIZE size = {0, 0};
        GetTextExtentPoint32A(window->dc, tabs->tab[i].text, (int)strlen(tabs->tab[i].text), &size);
        place.left = place.right, place.right += size.cx + 2 * ROOM;
    }
    SelectObject(window->dc, before);
    return place;
}

/* A page shows through the area under the names, whichever window was made first. */
RECT kit_tabs_hole(const Window *window)
{
    if (window->class->lpfnWndProc != kit_tabs_proc) return (RECT){0};
    return (RECT){4, TALL + 2, width_of(window) - 4, height_of(window) - 4};
}

static void paint(const Window *window, const Tabs *tabs)
{
    const COLORREF light = RGB(255, 255, 255), shade = RGB(128, 128, 128), face = GetSysColor(COLOR_3DFACE);
    PAINTSTRUCT area;
    HDC dc = BeginPaint(handle_of(window), &area);
    int width = width_of(window), height = height_of(window);
    kit_fill(dc, 0, 0, width, height, face);
    kit_fill(dc, 0, TALL, width, height, 0);
    kit_fill(dc, 0, TALL, width - 1, height - 1, light);
    kit_fill(dc, 1, TALL + 1, width - 1, height - 1, shade);
    kit_fill(dc, 1, TALL + 1, width - 2, height - 2, face);
    HGDIOBJ before = SelectObject(dc, window->font ? window->font : GetStockObject(SYSTEM_FONT));
    SetBkMode(dc, TRANSPARENT), SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    for (int i = 0; i < tabs->count; ++i) {
        RECT place = tab_place(window, tabs, i);
        bool chosen = i == tabs->chosen;
        if (chosen) place.left -= 2, place.right += 2, place.top -= 2;
        int bottom = chosen ? TALL + 1 : TALL;
        kit_fill(dc, place.left, place.top + 1, place.left + 1, bottom, light);
        kit_fill(dc, place.left + 1, place.top, place.right - 1, place.top + 1, light);
        kit_fill(dc, place.right - 1, place.top + 1, place.right, bottom, 0);
        kit_fill(dc, place.right - 2, place.top + 1, place.right - 1, bottom, shade);
        kit_fill(dc, place.left + 1, place.top + 1, place.right - 2, bottom, face);
        DrawTextA(dc, tabs->tab[i].text, -1, &place, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    SelectObject(dc, before);
    EndPaint(handle_of(window), &area);
}

static LRESULT notify(const Window *window, UINT code)
{
    NMHDR about = {handle_of(window), (UINT_PTR)window->id, code};
    return SendMessageA(window->parent, WM_NOTIFY, about.idFrom, (LPARAM)&about);
}

/* The player's choice, which the program can refuse. */
static void choose(const Window *window, Tabs *tabs, int which)
{
    if (which < 0 || which >= tabs->count || which == tabs->chosen || notify(window, TCN_SELCHANGING)) return;
    tabs->chosen = which;
    InvalidateRect(handle_of(window), NULL, TRUE);
    notify(window, TCN_SELCHANGE);
}

static LRESULT insert(const Window *window, Tabs *tabs, int at, const TCITEMA *item)
{
    if (!item || at < 0 || tabs->count == MOST) return -1;
    at = min(at, tabs->count);
    memmove(&tabs->tab[at + 1], &tabs->tab[at], (size_t)(tabs->count - at) * sizeof *tabs->tab);
    tabs->tab[at] = (Tab){.data = item->mask & TCIF_PARAM ? item->lParam : 0};
    if (item->mask & TCIF_TEXT && item->pszText) SDL_strlcpy(tabs->tab[at].text, item->pszText, sizeof tabs->tab[at].text);
    if (tabs->count++ == 0) tabs->chosen = 0;
    else if (at <= tabs->chosen) ++tabs->chosen;
    InvalidateRect(handle_of(window), NULL, TRUE);
    return at;
}

static bool exchange(const Window *window, Tabs *tabs, int at, TCITEMA *item, bool set)
{
    if (!item || at < 0 || at >= tabs->count) return false;
    Tab *tab = &tabs->tab[at];
    if (item->mask & TCIF_PARAM) *(set ? &tab->data : &item->lParam) = set ? item->lParam : tab->data;
    if (item->mask & TCIF_TEXT && item->pszText) set ? SDL_strlcpy(tab->text, item->pszText, sizeof tab->text) : SDL_strlcpy(item->pszText, tab->text, (size_t)max(item->cchTextMax, 0));
    if (set) InvalidateRect(handle_of(window), NULL, TRUE);
    return true;
}

LRESULT CALLBACK kit_tabs_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Tabs *made = window->data = calloc(1, sizeof *made);
        if (made) made->chosen = -1;
        return made != NULL;
    }
    Tabs *tabs = window->data;
    int before, x = (SHORT)LOWORD(lparam), y = (SHORT)HIWORD(lparam);
    switch (message) {
    case WM_NCDESTROY: free(tabs), window->data = NULL; return 0;
    case WM_PAINT: paint(window, tabs); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: return y - kit_origin(window).y >= TALL ? HTTRANSPARENT : HTCLIENT;
    case WM_GETDLGCODE: return DLGC_WANTARROWS;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        for (int i = 0; i < tabs->count; ++i) {
            RECT place = tab_place(window, tabs, i);
            if (x >= place.left && x < place.right && y < TALL) return choose(window, tabs, i), 0;
        }
        return 0;
    case WM_KEYDOWN:
        if (wparam == VK_LEFT || wparam == VK_RIGHT) choose(window, tabs, tabs->chosen + (wparam == VK_LEFT ? -1 : 1));
        return 0;
    case TCM_INSERTITEMA: return insert(window, tabs, (int)wparam, (const TCITEMA *)lparam);
    case TCM_GETITEMA: case TCM_SETITEMA: return exchange(window, tabs, (int)wparam, (TCITEMA *)lparam, message == TCM_SETITEMA);
    case TCM_DELETEALLITEMS: tabs->count = 0, tabs->chosen = -1, InvalidateRect(hwnd, NULL, TRUE); return TRUE;
    case TCM_GETITEMCOUNT: return tabs->count;
    case TCM_GETCURSEL: return tabs->chosen;
    case TCM_SETCURSEL:
        before = tabs->chosen;
        if ((int)wparam < tabs->count) tabs->chosen = (int)wparam, InvalidateRect(hwnd, NULL, TRUE);
        return before;
    case TCM_ADJUSTRECT: {
        RECT *rect = (RECT *)lparam;
        int way = wparam ? -1 : 1; /* the area of a page from the control's, or the other way round */
        rect->left += 4 * way, rect->top += (TALL + 2) * way, rect->right -= 4 * way, rect->bottom -= 4 * way;
        return 0;
    }
    default: return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}
