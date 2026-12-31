/* Edit fields: text with a caret and a selection, in one line or in many. Lines are always as wide as the field: longer ones go on below. */
#include "edit.h"

#include <stdlib.h>
#include <string.h>

enum { MARGIN = 3, TAB = 8 };

static const char *text_of(const Window *window) { return window->text ? window->text : ""; }
static int length_of(const Window *window) { return (int)strlen(text_of(window)); }
static bool many(const Window *window) { return (window->style & ES_MULTILINE) != 0; }
static RECT text_area(const Window *window) { return (RECT){MARGIN, MARGIN, width_of(window) - MARGIN, height_of(window) - MARGIN}; }

static HDC open_dc(const Window *window, HGDIOBJ *before)
{
    HDC dc = GetDC(handle_of(window));
    *before = SelectObject(dc, window->font ? (HGDIOBJ)window->font : GetStockObject(SYSTEM_FONT));
    return dc;
}
static void close_dc(const Window *window, HDC dc, HGDIOBJ before)
{
    SelectObject(dc, before);
    ReleaseDC(handle_of(window), dc);
}

static int line_height(HDC dc)
{
    TEXTMETRICA font;
    return GetTextMetricsA(dc, &font) ? max(font.tmHeight, 1) : 1;
}

/* How wide a part of a line is. A tab goes on to the next place that is a multiple of eight letters from the line's start. */
static int text_width(HDC dc, const char *text, int length)
{
    int width = 0;
    while (length > 0) {
        const char *tab = memchr(text, '\t', (size_t)length);
        int run = tab ? (int)(tab - text) : length;
        SIZE size = {0, 0};
        if (run) GetTextExtentPoint32A(dc, text, run, &size);
        width += size.cx;
        if (!tab) break;
        TEXTMETRICA font;
        GetTextMetricsA(dc, &font);
        int step = max(font.tmAveCharWidth * TAB, 1);
        width = (width / step + 1) * step;
        text += run + 1, length -= run + 1;
    }
    return width;
}

/* A place in the text that is not inside of a letter: with some code pages one has two bytes. */
static int whole_letters(const char *text, int most)
{
    int at = 0;
    for (int next; at < most && (next = (int)(CharNextA(text + at) - text)) <= most && next > at;) at = next;
    return at;
}
static int one_letter(const char *text) { return *text ? max((int)(CharNextA(text) - text), 1) : 0; }

/* How many characters at the start of a line have room. */
static int fitting(HDC dc, const char *text, int length, int width)
{
    int least = 0, most = 32;
    while (most < length && text_width(dc, text, most) <= width) least = most, most *= 2;
    most = min(most, length);
    while (least < most) {
        int middle = (least + most + 1) / 2;
        if (text_width(dc, text, middle) <= width) least = middle;
        else most = middle - 1;
    }
    return whole_letters(text, least);
}

static int break_length(const char *text) { return text[0] == '\r' && text[1] == '\n' ? 2 : *text == '\r' || *text == '\n'; }

/* Where the next line starts: after a break, or after the last space before the field's edge. */
static int next_start(HDC dc, const char *text, int start, int width)
{
    int length = (int)strcspn(text + start, "\r\n"), room = fitting(dc, text + start, length, width);
    if (room == length) return start + length + break_length(text + start + length);
    int at = room;
    while (at && text[start + at] != ' ' && text[start + at - 1] != ' ' && text[start + at - 1] != '\t') --at;
    if (!at) at = max(room, one_letter(text + start)); /* one word that is wider than the field */
    while (at < length && text[start + at] == ' ') ++at; /* spaces stay at the end */
    return at == length ? start + length + break_length(text + start + length) : start + at;
}

static bool add_start(Edit *edit, int at)
{
    if (edit->lines == edit->room) {
        int *more = realloc(edit->starts, (size_t)(edit->room * 2 + 64) * sizeof *more);
        if (!more) return false;
        edit->starts = more, edit->room = edit->room * 2 + 64;
    }
    edit->starts[edit->lines++] = at;
    return true;
}

static void lay_out(const Window *window, Edit *edit)
{
    const RECT area = text_area(window);
    const char *text = text_of(window);
    int width = max(area.right - area.left, 1);
    if (edit->laid && edit->width == width && edit->font == window->font) return;
    HGDIOBJ before;
    HDC dc = open_dc(window, &before);
    edit->lines = 0;
    bool room = add_start(edit, 0);
    for (int at = 0; room && many(window) && text[at];) {
        int next = next_start(dc, text, at, width);
        if (text[next] || text[next - 1] == '\n' || text[next - 1] == '\r') room = add_start(edit, next); /* after the last break there is one more, still empty */
        at = next;
    }
    close_dc(window, dc, before);
    edit->laid = room, edit->width = width, edit->font = window->font;
}

int kit_edit_line_start(Window *window, Edit *edit, int line)
{
    lay_out(window, edit);
    return line < 0 ? 0 : line < edit->lines ? edit->starts[line] : length_of(window);
}

int kit_edit_line_of(Window *window, Edit *edit, int at)
{
    lay_out(window, edit);
    int low = 0, high = edit->lines - 1;
    while (low < high) {
        int middle = (low + high + 1) / 2;
        if (edit->starts[middle] <= at) low = middle;
        else high = middle - 1;
    }
    return max(low, 0);
}

/* The characters of a line, without its break. */
static int line_length(Window *window, Edit *edit, int line)
{
    int start = kit_edit_line_start(window, edit, line), end = kit_edit_line_start(window, edit, line + 1);
    const char *text = text_of(window);
    while (end > start && (text[end - 1] == '\r' || text[end - 1] == '\n')) --end;
    return end - start;
}

/* Which line shows first: a page is always full when there is text for it. Returns how high a line is. */
static int settle_lines(Window *window, Edit *edit)
{
    const RECT area = text_area(window);
    HGDIOBJ before;
    HDC dc = open_dc(window, &before);
    int high = line_height(dc), page = max((area.bottom - area.top) / high, 1);
    close_dc(window, dc, before);
    lay_out(window, edit);
    if (edit->follow) {
        int line = kit_edit_line_of(window, edit, edit->caret);
        edit->top = max(min(edit->top, line), line - page + 1);
    }
    edit->follow = false;
    edit->top = max(min(edit->top, edit->lines - page), 0);
    return high;
}

static void scroll_lines(Window *window, Edit *edit, int lines)
{
    settle_lines(window, edit);
    edit->top = max(edit->top + max(min(lines, 0xffff), -0xffff), 0);
    settle_lines(window, edit);
    InvalidateRect(handle_of(window), NULL, TRUE);
}

static const char *shown_text(const Window *window, char *stars, size_t size)
{
    const char *text = text_of(window);
    if (!(window->style & ES_PASSWORD)) return text;
    size_t length = min(strlen(text), size - 1);
    memset(stars, '*', length);
    stars[length] = 0;
    return stars;
}

/* Part of a line, which starts at x, with what is selected of it. */
static void draw_line(HDC dc, const Edit *edit, const char *text, int at, int length, RECT line, bool focused, bool shows)
{
    enum { ONE_LINE = DT_SINGLELINE | DT_NOPREFIX | DT_EXPANDTABS };
    int from = max(min(edit->caret, edit->anchor) - at, 0), to = min(max(edit->caret, edit->anchor) - at, length);
    DrawTextA(dc, text + at, length, &line, ONE_LINE);
    if (shows && from < to) {
        RECT marked = {line.left + text_width(dc, text + at, from), line.top, min(line.left + text_width(dc, text + at, to), line.right), line.bottom};
        COLORREF before = SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
        kit_fill(dc, marked.left, marked.top, marked.right, marked.bottom, GetSysColor(COLOR_HIGHLIGHT));
        SaveDC(dc);
        IntersectClipRect(dc, marked.left, marked.top, marked.right, marked.bottom);
        DrawTextA(dc, text + at, length, &line, ONE_LINE);
        RestoreDC(dc, -1);
        SetTextColor(dc, before);
    } else if (focused && edit->caret == edit->anchor && edit->caret >= at && edit->caret <= at + length) {
        int x = line.left + text_width(dc, text + at, edit->caret - at);
        kit_fill(dc, x, line.top, x + 1, line.bottom, GetTextColor(dc));
    }
}

static void paint_edit(Window *window, Edit *edit)
{
    PAINTSTRUCT paint;
    HWND hwnd = handle_of(window);
    int high = many(window) ? settle_lines(window, edit) : 0;
    HDC dc = BeginPaint(hwnd, &paint);
    RECT all = {0, 0, width_of(window), height_of(window)}, area = text_area(window);
    bool still = window->style & (ES_READONLY | WS_DISABLED), focused = GetFocus() == hwnd;
    bool shows = !edit->hides && (focused || window->style & ES_NOHIDESEL);
    if (edit->rich) kit_fill(dc, 0, 0, all.right, all.bottom, edit->grounded ? edit->ground : GetSysColor(COLOR_WINDOW)), SetTextColor(dc, edit->colored ? edit->color : GetSysColor(COLOR_WINDOWTEXT));
    else FillRect(dc, &all, kit_control_colors(window, dc, still ? WM_CTLCOLORSTATIC : WM_CTLCOLOREDIT));
    if (window->font) SelectObject(dc, window->font);
    SetBkMode(dc, TRANSPARENT);
    if (window->style & WS_DISABLED) SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
    if (many(window)) {
        SaveDC(dc);
        IntersectClipRect(dc, area.left, area.top, area.right, area.bottom);
        for (int i = edit->top, y = area.top; i < edit->lines && (y + high <= area.bottom || i == edit->top); ++i, y += high) /* no line is cut */
            draw_line(dc, edit, text_of(window), edit->starts[i], line_length(window, edit, i), (RECT){area.left, y, area.right, y + high}, focused && (i == kit_edit_line_of(window, edit, edit->caret)), shows);
        RestoreDC(dc, -1);
    } else {
        char stars[256];
        const char *text = shown_text(window, stars, sizeof stars);
        if (edit->caret < edit->first) edit->first = edit->caret;
        while (edit->first < edit->caret && text_width(dc, text + edit->first, edit->caret - edit->first) > area.right - area.left - 1) edit->first += one_letter(text + edit->first);
        draw_line(dc, edit, text, edit->first, (int)strlen(text + edit->first), area, focused, shows);
    }
    if (window->style & WS_BORDER || window->ex_style & WS_EX_CLIENTEDGE) kit_sunken(dc, all);
    EndPaint(hwnd, &paint);
}

static void changed(Window *window, Edit *edit)
{
    edit->laid = false;
    InvalidateRect(handle_of(window), NULL, TRUE);
    if (!edit->quiet) kit_control_notify(window, EN_CHANGE);
}

void kit_edit_replace(Window *window, Edit *edit, const char *with)
{
    const char *text = text_of(window);
    int length = (int)strlen(text), from = min(edit->caret, edit->anchor), to = max(edit->caret, edit->anchor), added = (int)strlen(with);
    if (edit->limit) added = max(min(added, edit->limit - (length - (to - from))), 0);
    char *made = malloc((size_t)(length + added) + 1);
    if (!made) return;
    kit_edit_note(edit, text, from, to, added);
    memcpy(made, text, (size_t)from);
    memcpy(made + from, with, (size_t)added);
    memcpy(made + from + added, text + to, (size_t)(length - to) + 1);
    free(window->text);
    window->text = made;
    edit->caret = edit->anchor = from + added;
    edit->follow = edit->changed = true;
    changed(window, edit);
}

void kit_edit_select(Window *window, Edit *edit, int from, int to)
{
    int length = length_of(window);
    edit->anchor = max(min(from, length), 0), edit->caret = max(min(to, length), 0);
    InvalidateRect(handle_of(window), NULL, TRUE);
}

static void move_caret(Window *window, Edit *edit, int to)
{
    edit->follow = true;
    kit_edit_select(window, edit, kit_key_held(VK_SHIFT) ? edit->anchor : to, to);
}

/* One character on or back, where the two of a line's end count as one. */
static int step(const Window *window, int at, bool on)
{
    const char *text = text_of(window);
    if (on) return at + max(break_length(text + at), one_letter(text + at));
    if (at > 1 && text[at - 1] == '\n' && text[at - 2] == '\r') return at - 2;
    return at > 0 ? (int)(CharPrevA(text, text + at) - text) : 0;
}

static int character_at(Window *window, Edit *edit, int x, int y)
{
    char stars[256];
    const char *text = shown_text(window, stars, sizeof stars);
    int start = edit->first, length = (int)strlen(text + min(start, (int)strlen(text)));
    if (many(window)) {
        int high = settle_lines(window, edit), line = max(min(edit->top + (y - MARGIN) / high, edit->lines - 1), 0);
        start = kit_edit_line_start(window, edit, line), length = line_length(window, edit, line);
    }
    HGDIOBJ before;
    HDC dc = open_dc(window, &before);
    int at = fitting(dc, text + start, length, max(x - MARGIN + 2, 0));
    close_dc(window, dc, before);
    return start + at;
}

static POINT place_of(Window *window, Edit *edit, int at)
{
    int high = many(window) ? settle_lines(window, edit) : 0, line = kit_edit_line_of(window, edit, at), start = many(window) ? edit->starts[line] : edit->first;
    HGDIOBJ before;
    HDC dc = open_dc(window, &before);
    POINT place = {MARGIN + text_width(dc, text_of(window) + start, at - start), MARGIN + (many(window) ? (line - edit->top) * high : 0)};
    close_dc(window, dc, before);
    return place;
}

static void edit_key(Window *window, Edit *edit, WPARAM key)
{
    const bool shift = kit_key_held(VK_SHIFT), control = kit_key_held(VK_CONTROL);
    const UINT clip = key == VK_INSERT ? (shift ? WM_PASTE : control ? WM_COPY : 0) : key == VK_DELETE && shift ? WM_CUT : 0; /* the older keys */
    if (clip) return (void)SendMessageA(handle_of(window), clip, 0, 0);
    int line = many(window) ? kit_edit_line_of(window, edit, edit->caret) : 0;
    bool whole = !many(window) || kit_key_held(VK_CONTROL);
    int page = many(window) ? max((height_of(window) - 2 * MARGIN) / settle_lines(window, edit), 1) : 0, lines = key == VK_UP ? -1 : key == VK_DOWN ? 1 : key == VK_PRIOR ? -page : key == VK_NEXT ? page : 0;
    if (!many(window) && kit_up_down_key(handle_of(window), key)) return;
    if (key == VK_LEFT) move_caret(window, edit, step(window, edit->caret, false));
    else if (key == VK_RIGHT) move_caret(window, edit, step(window, edit->caret, true));
    else if (key == VK_HOME) move_caret(window, edit, whole ? 0 : edit->starts[line]);
    else if (key == VK_END) move_caret(window, edit, whole ? length_of(window) : edit->starts[line] + line_length(window, edit, line));
    else if (many(window) && lines) {
        POINT at = place_of(window, edit, edit->caret);
        int high = settle_lines(window, edit), to = max(min(line + lines, edit->lines - 1), 0);
        move_caret(window, edit, character_at(window, edit, at.x, MARGIN + (to - edit->top) * high));
    } else if (key == VK_DELETE && !(window->style & ES_READONLY)) {
        if (edit->caret == edit->anchor) edit->caret = step(window, edit->caret, true);
        kit_edit_replace(window, edit, "");
    }
}

static void edit_character(Window *window, Edit *edit, WPARAM character)
{
    enum { CONTROL_A = 1, CONTROL_C = 3, CONTROL_V = 22, CONTROL_X = 24, CONTROL_Z = 26 };
    const UINT clip = character == CONTROL_C ? WM_COPY : character == CONTROL_V ? WM_PASTE : character == CONTROL_X ? WM_CUT : character == CONTROL_Z ? WM_UNDO : 0;
    if (clip) return (void)SendMessageA(handle_of(window), clip, 0, 0);
    if (character == CONTROL_A) return kit_edit_select(window, edit, 0, length_of(window));
    if (window->style & ES_READONLY) return;
    if (character == VK_BACK) {
        if (edit->caret == edit->anchor) edit->caret = step(window, edit->caret, false);
        kit_edit_replace(window, edit, "");
    } else if (character == VK_RETURN && many(window)) {
        kit_edit_replace(window, edit, "\r\n");
    } else if (character >= ' ' && (!(window->style & ES_NUMBER) || (character >= '0' && character <= '9'))) {
        kit_edit_replace(window, edit, (char[]){(char)character, 0});
    }
}

/* EM_GETLINE: the room stands in the first word, and no zero is put at the end. */
static LRESULT give_line(Window *window, Edit *edit, int line, char *out)
{
    WORD room;
    memcpy(&room, out, sizeof room);
    if (!many(window)) line = 0;
    if (line < 0 || (many(window) && line >= (lay_out(window, edit), edit->lines))) return 0;
    int start = many(window) ? edit->starts[line] : 0, count = min(many(window) ? line_length(window, edit, line) : length_of(window), (int)room);
    memcpy(out, text_of(window) + start, (size_t)count);
    if (count < room) out[count] = 0;
    return count;
}

LRESULT CALLBACK kit_edit_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) return (window->data = calloc(1, sizeof(Edit))) != NULL;
    Edit *edit = window->data;
    if (!edit) return kit_default(hwnd, message, wparam, lparam);
    LRESULT result;
    int at, x = (SHORT)LOWORD(lparam), y = (SHORT)HIWORD(lparam);
    switch (message) {
    case WM_NCDESTROY: free(edit->starts), free(edit->before), free(edit), window->data = NULL; return 0;
    case WM_PAINT: paint_edit(window, edit); return 0;
    case WM_GETDLGCODE: return DLGC_HASSETSEL | DLGC_WANTCHARS | DLGC_WANTARROWS | (many(window) ? DLGC_WANTALLKEYS : 0);
    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        SetCapture(hwnd);
        edit->dragging = true;
        move_caret(window, edit, character_at(window, edit, x, y));
        return 0;
    case WM_MOUSEMOVE:
        if (edit->dragging && GetCapture() == hwnd) kit_edit_select(window, edit, edit->anchor, character_at(window, edit, x, y));
        return 0;
    case WM_LBUTTONUP: edit->dragging = false, ReleaseCapture(); return 0;
    case WM_KEYDOWN: edit_key(window, edit, wparam); return 0;
    case WM_CHAR: edit_character(window, edit, wparam); return 0;
    case WM_CUT: case WM_COPY: case WM_PASTE: case WM_CLEAR: kit_edit_clipboard(window, edit, message); return 1;
    case WM_UNDO: case EM_UNDO: return kit_edit_clipboard(window, edit, WM_UNDO);
    case EM_CANUNDO: return edit->before != NULL;
    case EM_EMPTYUNDOBUFFER: free(edit->before), edit->before = NULL; return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(hwnd, NULL, TRUE);
        kit_control_notify(window, message == WM_SETFOCUS ? EN_SETFOCUS : EN_KILLFOCUS);
        return 0;
    case EM_SETLIMITTEXT: edit->limit = (int)wparam; return 0;
    case EM_GETLIMITTEXT: return edit->limit ? edit->limit : 0x7ffffffe;
    case EM_GETMODIFY: return edit->changed;
    case EM_SETMODIFY: edit->changed = wparam != 0; return 0;
    case EM_SETREADONLY:
        window->style = wparam ? window->style | ES_READONLY : window->style & ~(DWORD)ES_READONLY;
        InvalidateRect(hwnd, NULL, TRUE);
        return TRUE;
    case EM_GETSEL: {
        DWORD from = (DWORD)min(edit->caret, edit->anchor), to = (DWORD)max(edit->caret, edit->anchor);
        if (wparam) *(DWORD *)wparam = from;
        if (lparam) *(DWORD *)lparam = to;
        return from > 0xffff || to > 0xffff ? -1 : MAKELONG(from, to);
    }
    case EM_SETSEL:
        at = (int)wparam < 0 ? edit->caret : (int)wparam;
        kit_edit_select(window, edit, at, (int)wparam < 0 ? at : (int)lparam < 0 ? length_of(window) : (int)lparam);
        return 0;
    case EM_SCROLLCARET: edit->follow = true, InvalidateRect(hwnd, NULL, TRUE); return 1;
    case EM_LINESCROLL:
        if (many(window)) scroll_lines(window, edit, (int)lparam);
        return many(window);
    case EM_GETLINECOUNT: lay_out(window, edit); return many(window) ? edit->lines : 1;
    case EM_GETFIRSTVISIBLELINE: return many(window) ? (settle_lines(window, edit), edit->top) : edit->first;
    case EM_LINEINDEX: /* -1 is the line with the caret */
        at = (int)wparam < 0 ? kit_edit_line_of(window, edit, edit->caret) : (int)wparam;
        lay_out(window, edit);
        return at < edit->lines ? edit->starts[at] : -1;
    case EM_LINEFROMCHAR: return kit_edit_line_of(window, edit, (int)wparam < 0 ? min(edit->caret, edit->anchor) : (int)wparam);
    case EM_LINELENGTH: /* of the line with that character; for -1, what is not selected of the lines with the selection */
        if ((int)wparam > length_of(window)) return 0;
        if ((int)wparam >= 0) return line_length(window, edit, kit_edit_line_of(window, edit, (int)wparam));
        at = kit_edit_line_of(window, edit, max(edit->caret, edit->anchor));
        x = min(edit->caret, edit->anchor), y = max(edit->caret, edit->anchor);
        return x - edit->starts[kit_edit_line_of(window, edit, x)] + edit->starts[at] + line_length(window, edit, at) - y;
    case EM_GETLINE: return give_line(window, edit, (int)wparam, (char *)lparam);
    case EM_GETRECT: *(RECT *)lparam = text_area(window); return 0;
    case EM_POSFROMCHAR: {
        if ((int)wparam < 0 || (int)wparam > length_of(window)) return -1;
        POINT place = place_of(window, edit, (int)wparam);
        return MAKELONG(place.x, place.y);
    }
    case EM_CHARFROMPOS: at = character_at(window, edit, x, y); return MAKELONG(at, kit_edit_line_of(window, edit, at));
    case WM_MOUSEWHEEL:
        if (!many(window)) break;
        scroll_lines(window, edit, -(SHORT)HIWORD(wparam) * 3 / WHEEL_DELTA);
        return 0;
    case EM_REPLACESEL: kit_edit_replace(window, edit, lparam ? (const char *)lparam : ""); return 0;
    case WM_SETTEXT:
        result = kit_default(hwnd, message, wparam, lparam);
        edit->caret = edit->anchor = edit->first = edit->top = 0, edit->changed = false;
        free(edit->before), edit->before = NULL;
        at = edit->quiet, edit->quiet = edit->quiet || (many(window) && !edit->rich); /* a field of many lines does not tell of this */
        changed(window, edit);
        if (window_of(hwnd) == window && window->data == edit) edit->quiet = at != 0;
        return result;
    }
    return kit_default(hwnd, message, wparam, lparam);
}
