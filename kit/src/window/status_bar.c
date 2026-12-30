/* msctls_statusbar32: a line of parts with words along the bottom of a window. Pictures in a part and tips for one are not done. */
#include "window.h"

#include <commctrl.h>
#include <stdlib.h>
#include <string.h>

enum { PARTS = 256, BETWEEN = 2, ABOVE = 2, GRIP = 13 };

typedef struct Part { char *text; UINT look; LPARAM data; int right; /* -1: to the end */ } Part;
typedef struct Status { HFONT font; int count, least; bool simple; COLORREF back; Part part[PARTS], alone; } Status;

/* CCS_NORESIZE: it stays as the program made it. CCS_NOPARENTALIGN: only its height is the control's own. */
void kit_bar_place(HWND hwnd, int tall, bool below)
{
    const Window *window = window_of(hwnd);
    RECT all, own = window->place;
    int where = window->style & CCS_BOTTOM; /* TOP, NOMOVEY or BOTTOM */
    if (window->style & CCS_NORESIZE || !GetClientRect(window->parent, &all)) return;
    if (!where) where = below ? CCS_BOTTOM : CCS_TOP;
    if (window->style & CCS_NOPARENTALIGN) SetWindowPos(hwnd, NULL, own.left, own.top, own.right - own.left, tall, SWP_NOZORDER | SWP_NOACTIVATE);
    else SetWindowPos(hwnd, NULL, 0, where == CCS_BOTTOM ? all.bottom - tall : where == CCS_TOP ? 0 : own.top, all.right, tall, SWP_NOZORDER | SWP_NOACTIVATE);
}

static int height_for(HWND hwnd, const Status *status)
{
    TEXTMETRICA metrics = {.tmHeight = 13};
    HDC dc = GetDC(hwnd);
    SelectObject(dc, status->font ? (HGDIOBJ)status->font : GetStockObject(DEFAULT_GUI_FONT));
    GetTextMetricsA(dc, &metrics);
    ReleaseDC(hwnd, dc);
    return max(metrics.tmHeight + 6, status->least) + ABOVE;
}

static bool part_place(HWND hwnd, const Status *status, int which, RECT *out)
{
    const Window *window = window_of(hwnd);
    if (which < 0 || which >= status->count) return false;
    int left = which ? status->part[which - 1].right + BETWEEN : 0, right = status->part[which].right;
    if (which && status->part[which - 1].right < 0) left = width_of(window);
    *out = (RECT){left, ABOVE, right < 0 ? width_of(window) : right, height_of(window)};
    return true;
}

static Part *part_of(Status *status, int which)
{
    if (which == SB_SIMPLEID) return &status->alone;
    return which >= 0 && which < status->count ? &status->part[which] : NULL;
}

/* The words before a first tab are at the left, those before the next one in the middle, the rest at the right. */
static void draw_words(HDC dc, const char *text, RECT place)
{
    static const UINT align[] = {DT_LEFT, DT_CENTER, DT_RIGHT};
    place.left += 3, place.right -= 3;
    for (int i = 0; text && i < 3; ++i) {
        const char *end = i < 2 ? strchr(text, '\t') : NULL;
        if (place.left < place.right) DrawTextA(dc, text, end ? (int)(end - text) : -1, &place, align[i] | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        text = end ? end + 1 : NULL;
    }
}

static void draw_part(HWND hwnd, HDC dc, const Part *part, int which, RECT place)
{
    if (!(part->look & SBT_NOBORDERS)) DrawEdge(dc, &place, part->look & SBT_POPOUT ? BDR_RAISEDINNER : BDR_SUNKENOUTER, BF_RECT);
    if (part->look & SBT_OWNERDRAW) {
        const Window *window = window_of(hwnd);
        InflateRect(&place, -1, -1);
        DRAWITEMSTRUCT item = {.CtlID = (UINT)window->id, .itemID = (UINT)which, .hwndItem = hwnd, .hDC = dc, .rcItem = place, .itemData = (ULONG_PTR)part->data};
        SendMessageA(window->parent, WM_DRAWITEM, (WPARAM)window->id, (LPARAM)&item);
    } else draw_words(dc, part->text, place);
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT area;
    HDC dc = BeginPaint(hwnd, &area);
    const Window *window = window_of(hwnd);
    const Status *status = window->data;
    int width = width_of(window), height = height_of(window);
    kit_fill(dc, 0, 0, width, height, status->back == CLR_DEFAULT ? GetSysColor(COLOR_3DFACE) : status->back);
    SelectObject(dc, status->font ? (HGDIOBJ)status->font : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT), SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    if (status->simple) draw_part(hwnd, dc, &status->alone, SB_SIMPLEID, (RECT){0, ABOVE, width, height});
    for (int i = 0; window_of(hwnd) && !status->simple && i < status->count; ++i) {
        RECT place;
        if (part_place(hwnd, status, i, &place) && place.left < place.right) draw_part(hwnd, dc, &status->part[i], i, place);
    }
    for (int i = 2; window_of(hwnd) && window->style & SBARS_SIZEGRIP && i < GRIP; i += 4) { /* strokes in the corner */
        for (int at = 0; at < i; ++at) kit_fill(dc, width - i + at, height - 1 - at, width - i + at + 1, height - at, GetSysColor(at % 2 ? COLOR_3DHILIGHT : COLOR_3DSHADOW));
    }
    EndPaint(hwnd, &area);
}

static bool set_part(HWND hwnd, Status *status, WPARAM which, const char *text, LPARAM data)
{
    Part *part = part_of(status, (int)(which & 0xff));
    if (!part) return false;
    char *before = part->text;
    part->look = (UINT)which & 0xff00, part->data = data;
    part->text = part->look & SBT_OWNERDRAW ? NULL : strdup(text ? text : "");
    free(before);
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
}

static bool set_parts(HWND hwnd, Status *status, int count, const int *right)
{
    if (count < 1 || count > PARTS || !right) return false;
    for (int i = count; i < status->count; ++i) free(status->part[i].text), status->part[i] = (Part){0};
    for (int i = 0; i < count; ++i) status->part[i].right = right[i];
    status->count = count;
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
}

LRESULT CALLBACK kit_status_bar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Status *made = window->data = calloc(1, sizeof *made);
        if (made) made->count = 1, made->part[0].right = -1, made->back = CLR_DEFAULT;
        return made != NULL;
    }
    Status *status = window ? window->data : NULL;
    if (!status) return DefWindowProcA(hwnd, message, wparam, lparam);
    const Part *part;
    int count;
    char *narrow;
    switch (message) {
    case WM_CREATE:
        if (window->text) set_part(hwnd, status, 0, window->text, 0);
        kit_bar_place(hwnd, height_for(hwnd, status), true);
        return 0;
    case WM_NCDESTROY:
        for (int i = 0; i < status->count; ++i) free(status->part[i].text);
        free(status->alone.text), free(status), window->data = NULL;
        return 0;
    case WM_PAINT: paint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: /* the program passes its own on, whatever is in it */
        kit_bar_place(hwnd, height_for(hwnd, status), true);
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    case WM_SETFONT: status->font = (HFONT)wparam; kit_bar_place(hwnd, height_for(hwnd, status), true); return 0;
    case WM_GETFONT: return (LRESULT)status->font;
    case WM_SETTEXT: set_part(hwnd, status, 0, (const char *)lparam, 0); break; /* and the window's own */
    case SB_SETTEXTA: return set_part(hwnd, status, wparam, wparam & SBT_OWNERDRAW ? NULL : (const char *)lparam, lparam);
    case SB_SETTEXTW:
        narrow = wparam & SBT_OWNERDRAW ? NULL : kit_narrow((const WCHAR *)lparam, -1);
        count = set_part(hwnd, status, wparam, narrow, lparam);
        kit_narrow_free(narrow);
        return count;
    case SB_GETTEXTA: case SB_GETTEXTW: case SB_GETTEXTLENGTHA: case SB_GETTEXTLENGTHW:
        if (!(part = part_of(status, (int)wparam & 0xff))) return 0;
        if (part->look & SBT_OWNERDRAW) return message == SB_GETTEXTA || message == SB_GETTEXTW ? part->data : MAKELONG(0, part->look);
        count = (int)strlen(part->text ? part->text : "");
        if (message == SB_GETTEXTA && lparam) memcpy((char *)lparam, part->text ? part->text : "", (size_t)count + 1);
        if (message == SB_GETTEXTW && lparam) kit_wide_copy(part->text ? part->text : "", (WCHAR *)lparam, count + 1);
        return MAKELONG(count, part->look);
    case SB_SETPARTS: return set_parts(hwnd, status, (int)wparam, (const int *)lparam);
    case SB_GETPARTS:
        for (int i = 0; lparam && i < min((int)wparam, status->count); ++i) ((int *)lparam)[i] = status->part[i].right;
        return status->count;
    case SB_GETBORDERS:
        if (lparam) ((int *)lparam)[0] = 0, ((int *)lparam)[1] = ABOVE, ((int *)lparam)[2] = BETWEEN;
        return lparam != 0;
    case SB_SETMINHEIGHT: status->least = (int)wparam; return 0;
    case SB_SIMPLE: status->simple = wparam != 0; InvalidateRect(hwnd, NULL, TRUE); return 0;
    case SB_ISSIMPLE: return status->simple;
    case SB_GETRECT: return lparam && part_place(hwnd, status, (int)wparam, (RECT *)lparam);
    case SB_SETBKCOLOR: {
        COLORREF before = status->back;
        status->back = (COLORREF)lparam;
        InvalidateRect(hwnd, NULL, TRUE);
        return (LRESULT)before;
    }
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN: {
        NMHDR about = {hwnd, (UINT_PTR)window->id, message == WM_LBUTTONDOWN ? NM_CLICK : message == WM_RBUTTONDOWN ? NM_RCLICK : NM_DBLCLK};
        SendMessageA(window->parent, WM_NOTIFY, about.idFrom, (LPARAM)&about);
        return 0;
    }
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

HWND WINAPI CreateStatusWindowA(LONG style, LPCSTR text, HWND parent, UINT id)
{
    return CreateWindowExA(0, STATUSCLASSNAMEA, text, (DWORD)style, 0, 0, 0, 0, parent, (HMENU)(UINT_PTR)id, NULL, NULL);
}
