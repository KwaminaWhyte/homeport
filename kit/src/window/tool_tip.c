/* tooltips_class32: a few words beside the cursor once it rests on something. The kit sees every movement of the mouse itself, so tools need
 * neither TTF_SUBCLASS nor TTM_RELAYEVENT. Titles, pictures and balloons are not done. */
#include "window.h"

#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TIMER = 1, BELOW = 20 /* the height of a cursor */, ROOM = 3, LONGEST = 1024 };

typedef struct Tool {
    struct Tool *next;
    TOOLINFOA about; /* its text is ours, a number of a resource, or LPSTR_TEXTCALLBACKA */
} Tool;

typedef struct Tip {
    struct Tip *next;
    HWND hwnd;
    Tool *tools, *on; /* on: what the mouse is on */
    bool off, shows, followed; /* followed: the program moves it */
    int initial, reshow, stays, widest;
    COLORREF text, back;
    POINT rested, place;
    char *words;
} Tip;

static Tip *tips;

static bool own_text(const char *text) { return text != LPSTR_TEXTCALLBACKA && (uintptr_t)text > 0xffff; }

static void set_text(Tool *tool, const TOOLINFOA *from, bool wide)
{
    if (own_text(tool->about.lpszText)) free(tool->about.lpszText);
    tool->about.lpszText = from->lpszText, tool->about.hinst = from->hinst;
    if (!own_text(from->lpszText)) return;
    char *narrow = wide ? kit_narrow((const WCHAR *)(const void *)from->lpszText, -1) : NULL;
    tool->about.lpszText = strdup(narrow ? narrow : from->lpszText);
    kit_narrow_free(narrow);
}

static Tool *tool_of(const Tip *tip, const TOOLINFOA *about)
{
    Tool *tool = tip->tools;
    while (tool && (tool->about.hwnd != about->hwnd || tool->about.uId != about->uId)) tool = tool->next;
    return tool;
}

static LRESULT tell(HWND hwnd, const Tool *tool, UINT code, NMHDR *about)
{
    *about = (NMHDR){hwnd, tool->about.uId, code};
    return IsWindow(tool->about.hwnd) ? SendMessageA(tool->about.hwnd, WM_NOTIFY, tool->about.uId, (LPARAM)about) : 0;
}

/* What the tip says now, for free, or NULL. The program may be asked. */
static char *words_of(HWND hwnd, const Tool *tool)
{
    char text[LONGEST] = "";
    if (own_text(tool->about.lpszText)) return strdup(tool->about.lpszText);
    if (tool->about.lpszText != LPSTR_TEXTCALLBACKA) {
        LoadStringA(tool->about.hinst, (UINT)(uintptr_t)tool->about.lpszText, text, sizeof text);
    } else if (SendMessageA(tool->about.hwnd, WM_NOTIFYFORMAT, (WPARAM)hwnd, NF_QUERY) == NFR_UNICODE) {
        NMTTDISPINFOW about = {.uFlags = tool->about.uFlags, .lParam = tool->about.lParam};
        about.lpszText = about.szText;
        tell(hwnd, tool, TTN_GETDISPINFOW, &about.hdr);
        char *narrow = (uintptr_t)about.lpszText > 0xffff ? kit_narrow(about.lpszText, -1) : NULL;
        if (narrow) snprintf(text, sizeof text, "%s", narrow);
        else if (about.lpszText) LoadStringA(about.hinst, (UINT)(uintptr_t)about.lpszText, text, sizeof text);
        kit_narrow_free(narrow);
    } else {
        NMTTDISPINFOA about = {.uFlags = tool->about.uFlags, .lParam = tool->about.lParam};
        about.lpszText = about.szText;
        tell(hwnd, tool, TTN_GETDISPINFOA, &about.hdr);
        if ((uintptr_t)about.lpszText > 0xffff) snprintf(text, sizeof text, "%s", about.lpszText);
        else if (about.lpszText) LoadStringA(about.hinst, (UINT)(uintptr_t)about.lpszText, text, sizeof text);
    }
    return strdup(text);
}

static void hide(Tip *tip)
{
    HWND hwnd = tip->hwnd;
    KillTimer(hwnd, TIMER);
    if (!tip->shows) return;
    tip->shows = false;
    ShowWindow(hwnd, SW_HIDE);
    NMHDR about;
    if (window_of(hwnd) && tip->on) tell(hwnd, tip->on, TTN_POP, &about);
}

static UINT format_of(const Tip *tip)
{
    return (tip->widest < 0 ? DT_SINGLELINE : DT_WORDBREAK | DT_EXPANDTABS) | (window_of(tip->hwnd)->style & TTS_NOPREFIX ? DT_NOPREFIX : 0);
}
static HGDIOBJ font_of(const Window *window) { return window->font ? (HGDIOBJ)window->font : GetStockObject(DEFAULT_GUI_FONT); }

static void show(Tip *tip)
{
    HWND hwnd = tip->hwnd;
    char *words = words_of(hwnd, tip->on);
    if (!window_of(hwnd)) return free(words);
    free(tip->words);
    tip->words = words;
    if (!words || !*words || !tip->on) return; /* nothing to say */
    RECT size = {0, 0, tip->widest < 0 ? 0 : tip->widest, 0};
    HDC dc = GetDC(hwnd);
    SelectObject(dc, font_of(window_of(hwnd)));
    DrawTextA(dc, words, -1, &size, DT_CALCRECT | format_of(tip));
    ReleaseDC(hwnd, dc);
    int width = size.right + 2 * ROOM + 2, height = size.bottom + 2 * ROOM, across = GetSystemMetrics(SM_CXSCREEN), down = GetSystemMetrics(SM_CYSCREEN);
    const TOOLINFOA *about = &tip->on->about;
    POINT at = tip->place;
    if (!tip->followed) {
        GetCursorPos(&at);
        if (about->uFlags & TTF_CENTERTIP) {
            RECT tool = about->rect;
            if (about->uFlags & TTF_IDISHWND) GetClientRect((HWND)about->uId, &tool);
            at = (POINT){(tool.left + tool.right - width) / 2, tool.bottom};
            ClientToScreen(about->uFlags & TTF_IDISHWND ? (HWND)about->uId : about->hwnd, &at);
        } else at.y += at.y + BELOW + height > down ? -height - 2 : BELOW;
    }
    if (!(about->uFlags & TTF_ABSOLUTE)) at.x = max(min(at.x, across - width), 0), at.y = max(min(at.y, down - height), 0);
    tip->shows = true;
    SetWindowPos(hwnd, HWND_TOPMOST, at.x, at.y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    if (!window_of(hwnd)) return;
    InvalidateRect(hwnd, NULL, TRUE);
    if (!tip->followed) SetTimer(hwnd, TIMER, (UINT)tip->stays, NULL);
    NMHDR notice;
    tell(hwnd, tip->on, TTN_SHOW, &notice);
}

static Tool *tool_at(const Tip *tip, HWND over, POINT at)
{
    for (Tool *tool = tip->tools; tool; tool = tool->next) {
        const TOOLINFOA *about = &tool->about;
        POINT inside = at;
        if (about->uFlags & TTF_TRACK) continue;
        if (about->uFlags & TTF_IDISHWND) {
            if (over && (HWND)about->uId == over) return tool;
        } else if (over && over == about->hwnd && ScreenToClient(over, &inside) && PtInRect(&about->rect, inside)) return tool;
    }
    return NULL;
}

void kit_tips_mouse(HWND over)
{
    POINT at;
    if (!tips) return;
    GetCursorPos(&at);
    for (Tip *tip = tips; tip; tip = tip->next) {
        if (tip->off || tip->followed || (at.x == tip->rested.x && at.y == tip->rested.y && over)) continue;
        Tool *tool = kit_held_keys() ? NULL : tool_at(tip, over, at);
        bool shown = tip->shows;
        tip->rested = at;
        if (tool == tip->on && shown) continue; /* it stays while the mouse moves on the same thing */
        if (shown) hide(tip);
        tip->on = tool;
        if (tool) SetTimer(tip->hwnd, TIMER, (UINT)(shown ? tip->reshow : tip->initial), NULL);
        else KillTimer(tip->hwnd, TIMER);
    }
}

static void paint(HWND hwnd, const Tip *tip)
{
    PAINTSTRUCT paint;
    const Window *window = window_of(hwnd);
    HDC dc = BeginPaint(hwnd, &paint);
    RECT all = {0, 0, width_of(window), height_of(window)}, words = {ROOM + 1, ROOM, all.right - ROOM, all.bottom};
    kit_fill(dc, 0, 0, all.right, all.bottom, GetSysColor(COLOR_WINDOWFRAME));
    kit_fill(dc, 1, 1, all.right - 1, all.bottom - 1, tip->back == CLR_NONE ? GetSysColor(COLOR_INFOBK) : tip->back);
    SelectObject(dc, font_of(window));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, tip->text == CLR_NONE ? GetSysColor(COLOR_INFOTEXT) : tip->text);
    if (tip->words) DrawTextA(dc, tip->words, -1, &words, format_of(tip));
    EndPaint(hwnd, &paint);
}

static void remove_tool(Tip *tip, Tool *tool)
{
    Tool **link = &tip->tools;
    while (*link != tool) link = &(*link)->next;
    *link = tool->next;
    if (tip->on == tool) tip->on = NULL, hide(tip);
    if (own_text(tool->about.lpszText)) free(tool->about.lpszText);
    free(tool);
}

static BOOL give_tool(const Tool *tool, TOOLINFOA *out, bool wide)
{
    if (!tool) return FALSE;
    char *text = out->lpszText;
    UINT size = out->cbSize;
    out->uFlags = tool->about.uFlags, out->hwnd = tool->about.hwnd, out->uId = tool->about.uId, out->rect = tool->about.rect, out->hinst = tool->about.hinst;
    if (size > TTTOOLINFOA_V1_SIZE) out->lParam = tool->about.lParam;
    if (!own_text(tool->about.lpszText)) out->lpszText = tool->about.lpszText;
    else if (text && own_text(text)) wide ? (void)kit_wide_copy(tool->about.lpszText, (WCHAR *)(void *)text, 80) : (void)snprintf(text, 80, "%s", tool->about.lpszText);
    return TRUE;
}

static BOOL add_tool(Tip *tip, const TOOLINFOA *from, bool wide)
{
    if (from->cbSize < TTTOOLINFOA_V1_SIZE) return FALSE;
    Tool *tool = calloc(1, sizeof *tool), **end = &tip->tools;
    if (!tool) return FALSE;
    memcpy(&tool->about, from, min(from->cbSize, (UINT)sizeof *from));
    tool->about.lpszText = NULL;
    set_text(tool, from, wide);
    while (*end) end = &(*end)->next;
    *end = tool;
    return TRUE;
}

static LRESULT set_delay(Tip *tip, WPARAM which, int time)
{
    int base = time < 0 ? 500 : time;
    if (which == TTDT_AUTOMATIC) tip->initial = base, tip->reshow = base / 5, tip->stays = base * 10;
    else *(which == TTDT_RESHOW ? &tip->reshow : which == TTDT_AUTOPOP ? &tip->stays : &tip->initial) = time < 0 ? which == TTDT_RESHOW ? 100 : which == TTDT_AUTOPOP ? 5000 : 500 : time;
    return 0;
}

static LRESULT not_done(UINT message)
{
    static bool told[128];
    if (!told[(message - WM_USER) & 127]) fprintf(stderr, "tool tip: this is not done (message 0x%x)\n", message);
    told[(message - WM_USER) & 127] = true;
    return 0;
}

static LRESULT tip_message(Tip *tip, UINT message, WPARAM wparam, LPARAM lparam)
{
    const bool wide = message >= TTM_ADDTOOLW && message <= TTM_GETCURRENTTOOLW;
    TOOLINFOA *about = (TOOLINFOA *)lparam;
    Tool *tool = NULL;
    LRESULT count = 0;
    switch (message) {
    case TTM_ACTIVATE: tip->off = !wparam, hide(tip); return 0;
    case TTM_SETDELAYTIME: return set_delay(tip, wparam, (SHORT)LOWORD(lparam));
    case TTM_GETDELAYTIME: return wparam == TTDT_RESHOW ? tip->reshow : wparam == TTDT_AUTOPOP ? tip->stays : tip->initial;
    case TTM_ADDTOOLA: case TTM_ADDTOOLW: return add_tool(tip, about, wide);
    case TTM_DELTOOLA: case TTM_DELTOOLW:
        if ((tool = tool_of(tip, about))) remove_tool(tip, tool);
        return 0;
    case TTM_NEWTOOLRECTA: case TTM_NEWTOOLRECTW:
        if ((tool = tool_of(tip, about))) tool->about.rect = about->rect;
        return 0;
    case TTM_RELAYEVENT: return 0;
    case TTM_GETTOOLINFOA: case TTM_GETTOOLINFOW: return give_tool(tool_of(tip, about), about, wide);
    case TTM_SETTOOLINFOA: case TTM_SETTOOLINFOW:
        if (!(tool = tool_of(tip, about))) return 0;
        tool->about.uFlags = about->uFlags, tool->about.rect = about->rect;
        if (about->cbSize > TTTOOLINFOA_V1_SIZE) tool->about.lParam = about->lParam;
        set_text(tool, about, wide);
        return 0;
    case TTM_UPDATETIPTEXTA: case TTM_UPDATETIPTEXTW:
        if (!(tool = tool_of(tip, about))) return 0;
        set_text(tool, about, wide);
        if (tip->shows && tip->on == tool) show(tip);
        return 0;
    case TTM_GETTEXTA: case TTM_GETTEXTW: {
        if (!(tool = tool_of(tip, about)) || !about->lpszText) return 0;
        char *words = words_of(tip->hwnd, tool);
        if (words && wide) kit_wide_copy(words, (WCHAR *)(void *)about->lpszText, wparam ? (int)wparam : 80);
        else if (words) snprintf(about->lpszText, wparam ? (size_t)wparam : 80, "%s", words);
        free(words);
        return 0;
    }
    case TTM_GETTOOLCOUNT:
        for (tool = tip->tools; tool; tool = tool->next) ++count;
        return count;
    case TTM_ENUMTOOLSA: case TTM_ENUMTOOLSW:
        for (tool = tip->tools; tool && wparam; tool = tool->next) --wparam;
        return give_tool(tool, about, wide);
    case TTM_GETCURRENTTOOLA: case TTM_GETCURRENTTOOLW: return about && tip->shows ? give_tool(tip->on, about, wide) : tip->shows && tip->on;
    case TTM_TRACKACTIVATE:
        hide(tip);
        tip->followed = wparam && about && (tool = tool_of(tip, about));
        tip->on = tool;
        if (tip->followed) show(tip);
        return 0;
    case TTM_TRACKPOSITION:
        tip->place = (POINT){(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)};
        if (tip->followed && tip->shows) SetWindowPos(tip->hwnd, NULL, tip->place.x, tip->place.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    case TTM_SETTIPBKCOLOR: tip->back = (COLORREF)wparam, InvalidateRect(tip->hwnd, NULL, TRUE); return 0;
    case TTM_SETTIPTEXTCOLOR: tip->text = (COLORREF)wparam, InvalidateRect(tip->hwnd, NULL, TRUE); return 0;
    case TTM_GETTIPBKCOLOR: return (LRESULT)(tip->back == CLR_NONE ? GetSysColor(COLOR_INFOBK) : tip->back);
    case TTM_GETTIPTEXTCOLOR: return (LRESULT)(tip->text == CLR_NONE ? GetSysColor(COLOR_INFOTEXT) : tip->text);
    case TTM_SETMAXTIPWIDTH: count = tip->widest, tip->widest = (int)lparam; return count;
    case TTM_GETMAXTIPWIDTH: return tip->widest;
    case TTM_POP: hide(tip); return 0;
    case TTM_UPDATE: InvalidateRect(tip->hwnd, NULL, TRUE); return 0;
    default: return message > WM_USER && message < WM_USER + 100 ? not_done(message) : kit_default(tip->hwnd, message, wparam, lparam);
    }
}

LRESULT CALLBACK kit_tool_tip_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Tip *made = window->data = calloc(1, sizeof *made);
        if (!made) return FALSE;
        *made = (Tip){.next = tips, .hwnd = hwnd, .widest = -1, .text = CLR_NONE, .back = CLR_NONE};
        set_delay(made, TTDT_AUTOMATIC, -1);
        window->ex_style |= WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
        tips = made;
        return TRUE;
    }
    Tip *tip = window ? window->data : NULL;
    if (!tip) return DefWindowProcA(hwnd, message, wparam, lparam);
    switch (message) {
    case WM_NCDESTROY:
        for (Tip **link = &tips; *link; link = &(*link)->next) if (*link == tip) { *link = tip->next; break; }
        tip->on = NULL;
        while (tip->tools) remove_tool(tip, tip->tools);
        window->data = NULL;
        free(tip->words), free(tip);
        return 0;
    case WM_TIMER:
        if (wparam != TIMER) break;
        KillTimer(hwnd, TIMER);
        if (tip->shows) hide(tip); /* long enough */
        else if (tip->on && !tip->off) show(tip);
        return 0;
    case WM_PAINT: paint(hwnd, tip); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: return HTTRANSPARENT;
    default: break;
    }
    return tip_message(tip, message, wparam, lparam);
}
