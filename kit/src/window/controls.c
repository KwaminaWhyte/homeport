/* The standard controls: buttons, check boxes, radio buttons, group boxes, static text and edit fields.
 * Their looks follow Windows 95. Icons and pictures in static controls are not drawn. */
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WHITE = 0xffffff, LIGHT = 0xdfdfdf, SHADE = 0x808080, BLACK = 0, BOX = 13, MARGIN = 3 };

typedef struct Button { UINT check; bool pressed; } Button;
typedef struct Edit { int caret, anchor, first, limit; } Edit;

static void fill(HDC dc, int left, int top, int right, int bottom, COLORREF color)
{
    kit_fill(dc, left, top, right, bottom, color);
}

static void ring(HDC dc, RECT r, COLORREF above, COLORREF below)
{
    fill(dc, r.left, r.top, r.right - 1, r.top + 1, above);
    fill(dc, r.left, r.top, r.left + 1, r.bottom - 1, above);
    fill(dc, r.left, r.bottom - 1, r.right, r.bottom, below);
    fill(dc, r.right - 1, r.top, r.right, r.bottom, below);
}

static RECT inside(RECT r, int by) { return (RECT){r.left + by, r.top + by, r.right - by, r.bottom - by}; }

static void raised(HDC dc, RECT rect)
{
    ring(dc, rect, WHITE, BLACK);
    ring(dc, inside(rect, 1), LIGHT, SHADE);
}

void kit_sunken(HDC dc, RECT rect)
{
    ring(dc, rect, SHADE, WHITE);
    ring(dc, inside(rect, 1), BLACK, LIGHT);
}

/* A dialog's border and title bar, around its client area. */
void kit_draw_frame(Window *window)
{
    int width = width_of(window) + 2 * FRAME, height = height_of(window) + 2 * FRAME + CAPTION;
    if (!window->frame) {
        window->frame = kit_own_bitmap(width, height);
        window->frame_dc = kit_own_dc();
        if (!window->frame || !window->frame_dc) return;
        SelectObject(window->frame_dc, window->frame);
    }
    RECT all = {0, 0, width, height}, title = {FRAME + 4, FRAME, width - FRAME, FRAME + CAPTION};
    fill(window->frame_dc, 0, 0, width, height, GetSysColor(COLOR_3DFACE));
    raised(window->frame_dc, all);
    fill(window->frame_dc, FRAME, FRAME, width - FRAME, FRAME + CAPTION - 1, GetSysColor(COLOR_ACTIVECAPTION));
    if (window->font) SelectObject(window->frame_dc, window->font);
    SetBkMode(window->frame_dc, TRANSPARENT);
    SetTextColor(window->frame_dc, WHITE);
    if (window->text) DrawTextA(window->frame_dc, window->text, -1, &title, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    kit_window_changed();
}

void kit_control_notify(const Window *window, UINT code)
{
    SendMessageA(window->parent, WM_COMMAND, MAKEWPARAM(window->id, code), (LPARAM)handle_of(window));
}

HBRUSH kit_control_colors(const Window *window, HDC dc, UINT message)
{
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    HBRUSH brush = (HBRUSH)SendMessageA(window->parent, message, (WPARAM)dc, (LPARAM)handle_of(window));
    return brush ? brush : (HBRUSH)kit_default(window->parent, message, (WPARAM)dc, (LPARAM)handle_of(window));
}

void kit_control_text(HDC dc, const Window *window, RECT rect, UINT format)
{
    if (!window->text) return;
    if (window->font) SelectObject(dc, window->font);
    SetBkMode(dc, TRANSPARENT);
    if (window->style & WS_DISABLED) SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
    DrawTextA(dc, window->text, -1, &rect, format);
}

/* Buttons */

static UINT button_type(const Window *window) { return window->style & 0xf; }

static void draw_mark(HDC dc, const Button *button, bool round, int top)
{
    RECT box = {0, top, BOX, top + BOX};
    if (round) {
        static const char *const rows[BOX] = {"    ssss     ", "  ssbbbbss   ", " sbbwwwwwwl  ", " sbwwwwwwlw  ", "sbwwwwwwwwlw ",
                                              "sbwwwwwwwwlw ", "sbwwwwwwwwlw ", "sbwwwwwwwwlw ", " sbwwwwwwlw  ", " sllwwwwllw  ",
                                              "  wwllllww   ", "    wwww     ", "             "};
        for (int y = 0; y < BOX; ++y) {
            for (int x = 0; rows[y][x]; ++x) {
                char part = rows[y][x];
                if (part != ' ') fill(dc, x, top + y, x + 1, top + y + 1, part == 's' ? SHADE : part == 'b' ? BLACK : part == 'l' ? LIGHT : WHITE);
            }
        }
        if (button->check) fill(dc, 5, top + 4, 7, top + 8, BLACK), fill(dc, 4, top + 5, 8, top + 7, BLACK);
        return;
    }
    fill(dc, 0, top, BOX, top + BOX, button->pressed ? GetSysColor(COLOR_3DFACE) : WHITE);
    kit_sunken(dc, box);
    for (int i = 0; button->check && i < 7; ++i) { /* the tick: down three, then up four */
        int y = top + (i < 3 ? 5 + i : 9 - i);
        fill(dc, 3 + i, y, 4 + i, y + 3, button->check == BST_INDETERMINATE ? SHADE : BLACK);
    }
}

static LRESULT CALLBACK button_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

/* A group box is only its frame and title: the controls inside it show, whichever was made first. */
RECT kit_control_hole(const Window *window)
{
    if (window->class->lpfnWndProc != button_proc || button_type(window) != BS_GROUPBOX) return kit_tabs_hole(window);
    static HDC dc;
    SIZE size = {0, 0};
    if (window->text && (dc || (dc = kit_own_dc()))) {
        HGDIOBJ before = SelectObject(dc, window->font ? window->font : GetStockObject(SYSTEM_FONT));
        GetTextExtentPoint32A(dc, window->text, (int)strlen(window->text), &size);
        SelectObject(dc, before);
    }
    return (RECT){2, max((int)size.cy, 2), width_of(window) - 2, height_of(window) - 2};
}

static void paint_button(Window *window, const Button *button)
{
    PAINTSTRUCT paint;
    HWND hwnd = handle_of(window);
    HDC dc = BeginPaint(hwnd, &paint);
    RECT all = {0, 0, width_of(window), height_of(window)}, text = all;
    FillRect(dc, &all, kit_control_colors(window, dc, button_type(window) <= BS_DEFPUSHBUTTON ? WM_CTLCOLORBTN : WM_CTLCOLORSTATIC));
    switch (button_type(window)) {
    case BS_OWNERDRAW: {
        DRAWITEMSTRUCT item = {ODT_BUTTON, (UINT)window->id, 0, ODA_DRAWENTIRE, (button->pressed ? ODS_SELECTED : 0) |
                               (window->style & WS_DISABLED ? ODS_DISABLED : 0) | (GetFocus() == hwnd ? ODS_FOCUS : 0), hwnd, dc, all, 0};
        if (window->font) SelectObject(dc, window->font);
        SendMessageA(window->parent, WM_DRAWITEM, item.CtlID, (LPARAM)&item);
        break;
    }
    case BS_GROUPBOX: {
        SIZE size = {0, 0};
        if (window->font) SelectObject(dc, window->font);
        if (window->text) GetTextExtentPoint32A(dc, window->text, (int)strlen(window->text), &size);
        RECT edge = {0, size.cy / 2, all.right - 1, all.bottom - 1}, lit = {1, edge.top + 1, all.right, all.bottom};
        ring(dc, lit, WHITE, WHITE);
        ring(dc, edge, SHADE, SHADE);
        if (size.cx) fill(dc, 7, 0, 11 + size.cx, size.cy, GetSysColor(COLOR_3DFACE));
        text.left = 9;
        kit_control_text(dc, window, text, DT_SINGLELINE);
        break;
    }
    case BS_CHECKBOX:
    case BS_AUTOCHECKBOX:
    case BS_3STATE:
    case BS_AUTO3STATE:
    case BS_RADIOBUTTON:
    case BS_AUTORADIOBUTTON: {
        bool round = button_type(window) == BS_RADIOBUTTON || button_type(window) == BS_AUTORADIOBUTTON;
        draw_mark(dc, button, round, max((all.bottom - BOX) / 2, 0));
        text.left = BOX + 4;
        kit_control_text(dc, window, text, DT_SINGLELINE | DT_VCENTER);
        break;
    }
    default:
        if (button_type(window) == BS_DEFPUSHBUTTON) ring(dc, text, BLACK, BLACK), text = inside(text, 1);
        if (button->pressed) ring(dc, text, SHADE, SHADE), OffsetRect(&text, 1, 1);
        else raised(dc, text);
        kit_control_text(dc, window, text, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        if (GetFocus() == hwnd) ring(dc, inside(text, 4), SHADE, SHADE);
        break;
    }
    EndPaint(hwnd, &paint);
}

static void set_check(Window *window, UINT check)
{
    Button *button = window->data;
    if (button->check == check) return;
    button->check = check;
    InvalidateRect(handle_of(window), NULL, TRUE);
}

/* The radio buttons beside this one, from the last control marked WS_GROUP up to the next. */
static void choose_radio(Window *chosen)
{
    int first = (int)(chosen - kit_windows), last = first;
    for (int i = first; i >= 0 && !(kit_windows[first].style & WS_GROUP); --i) {
        if (kit_windows[i].used && kit_windows[i].parent == chosen->parent) first = i;
    }
    for (int i = last + 1; i < WINDOWS; ++i) {
        if (!kit_windows[i].used || kit_windows[i].parent != chosen->parent) continue;
        if (kit_windows[i].style & WS_GROUP) break;
        last = i;
    }
    for (int i = first; i <= last; ++i) {
        Window *window = &kit_windows[i];
        bool radio = window->used && window->parent == chosen->parent && window->class == chosen->class && button_type(window) == BS_AUTORADIOBUTTON;
        if (radio) set_check(window, window == chosen ? BST_CHECKED : BST_UNCHECKED);
    }
}

static void click(Window *window)
{
    Button *button = window->data;
    if (button_type(window) == BS_AUTOCHECKBOX) set_check(window, button->check ? BST_UNCHECKED : BST_CHECKED);
    if (button_type(window) == BS_AUTO3STATE) set_check(window, (button->check + 1) % 3);
    if (button_type(window) == BS_AUTORADIOBUTTON) choose_radio(window);
    kit_control_notify(window, BN_CLICKED);
}

static void set_pressed(Window *window, bool pressed)
{
    Button *button = window->data;
    if (button->pressed == pressed) return;
    button->pressed = pressed;
    InvalidateRect(handle_of(window), NULL, TRUE);
}

static bool over(const Window *window, LPARAM lparam)
{
    POINT at = {(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)};
    return at.x >= 0 && at.y >= 0 && at.x < width_of(window) && at.y < height_of(window);
}

static LRESULT CALLBACK button_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) return (window->data = calloc(1, sizeof(Button))) != NULL;
    Button *button = window->data;
    bool was_pressed = button && button->pressed;
    switch (message) {
    case WM_NCDESTROY: free(button), window->data = NULL; return 0;
    case WM_PAINT: paint_button(window, button); return 0;
    case WM_NCHITTEST: return button_type(window) == BS_GROUPBOX ? HTTRANSPARENT : HTCLIENT;
    case WM_GETDLGCODE:
        if (button_type(window) == BS_GROUPBOX) return DLGC_STATIC;
        if (button_type(window) == BS_RADIOBUTTON || button_type(window) == BS_AUTORADIOBUTTON) return DLGC_BUTTON | DLGC_RADIOBUTTON;
        return DLGC_BUTTON | (button_type(window) == BS_DEFPUSHBUTTON ? DLGC_DEFPUSHBUTTON : button_type(window) ? 0 : DLGC_UNDEFPUSHBUTTON);
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetFocus(hwnd);
        SetCapture(hwnd);
        set_pressed(window, true);
        return 0;
    case WM_MOUSEMOVE:
        if (GetCapture() == hwnd) set_pressed(window, over(window, lparam));
        return 0;
    case WM_LBUTTONUP:
        if (GetCapture() != hwnd) return 0;
        ReleaseCapture();
        set_pressed(window, false);
        if (over(window, lparam)) click(window);
        return 0;
    case WM_KEYDOWN:
        if (wparam == VK_SPACE) set_pressed(window, true);
        return 0;
    case WM_KEYUP:
        if (wparam != VK_SPACE || !was_pressed) return 0;
        set_pressed(window, false);
        click(window);
        return 0;
    case BM_CLICK: click(window); return 0;
    case BM_GETCHECK: return button->check;
    case BM_SETCHECK: set_check(window, (UINT)wparam); return 0;
    case BM_GETSTATE: return button->check | (button->pressed ? BST_PUSHED : 0) | (GetFocus() == hwnd ? BST_FOCUS : 0);
    case BM_SETSTATE: set_pressed(window, wparam != 0); return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_SETTEXT: InvalidateRect(hwnd, NULL, TRUE); break;
    }
    return kit_default(hwnd, message, wparam, lparam);
}

/* Static text and frames */

static LRESULT CALLBACK static_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    UINT type = window->style & SS_TYPEMASK;
    if (message == WM_GETDLGCODE) return DLGC_STATIC;
    if (message == WM_NCHITTEST) return window->style & SS_NOTIFY ? HTCLIENT : HTTRANSPARENT;
    if (message == WM_LBUTTONUP) kit_control_notify(window, 0);
    if (message == WM_SETTEXT) InvalidateRect(hwnd, NULL, TRUE);
    if (message != WM_PAINT) return kit_default(hwnd, message, wparam, lparam);
    static const COLORREF shades[] = {BLACK, SHADE, WHITE};
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(hwnd, &paint);
    RECT all = {0, 0, width_of(window), height_of(window)};
    FillRect(dc, &all, kit_control_colors(window, dc, WM_CTLCOLORSTATIC));
    UINT prefix = window->style & SS_NOPREFIX ? DT_NOPREFIX : 0;
    if (type >= SS_BLACKRECT && type <= SS_WHITERECT) fill(dc, 0, 0, all.right, all.bottom, shades[type - SS_BLACKRECT]);
    else if (type >= SS_BLACKFRAME && type <= SS_WHITEFRAME) ring(dc, all, shades[type - SS_BLACKFRAME], shades[type - SS_BLACKFRAME]);
    else if (type >= SS_ETCHEDHORZ && type <= SS_ETCHEDVERT + 1) ring(dc, all, SHADE, WHITE);
    else if (type == SS_SIMPLE || type == SS_LEFTNOWORDWRAP) kit_control_text(dc, window, all, prefix | DT_EXPANDTABS);
    else if (type <= SS_RIGHT) kit_control_text(dc, window, all, prefix | DT_WORDBREAK | DT_EXPANDTABS | type);
    EndPaint(hwnd, &paint);
    return 0;
}

/* Edit fields: one line with a caret and a selection. A field of many lines shows and takes text at its end. */

static int text_width(HDC dc, const char *text, int length)
{
    SIZE size = {0, 0};
    if (length > 0) GetTextExtentPoint32A(dc, text, length, &size);
    return size.cx;
}

static const char *shown_text(const Window *window, char *stars, size_t size)
{
    const char *text = window->text ? window->text : "";
    if (!(window->style & ES_PASSWORD)) return text;
    size_t length = min(strlen(text), size - 1);
    memset(stars, '*', length);
    stars[length] = 0;
    return stars;
}

static void paint_edit(Window *window, Edit *edit)
{
    PAINTSTRUCT paint;
    HWND hwnd = handle_of(window);
    HDC dc = BeginPaint(hwnd, &paint);
    RECT all = {0, 0, width_of(window), height_of(window)}, area = inside(all, MARGIN);
    bool still = window->style & (ES_READONLY | WS_DISABLED);
    FillRect(dc, &all, kit_control_colors(window, dc, still ? WM_CTLCOLORSTATIC : WM_CTLCOLOREDIT));
    if (window->font) SelectObject(dc, window->font);
    SetBkMode(dc, TRANSPARENT);
    if (window->style & ES_MULTILINE) {
        kit_control_text(dc, window, area, DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL | DT_EXPANDTABS);
    } else {
        char stars[256];
        const char *text = shown_text(window, stars, sizeof stars);
        if (edit->caret < edit->first) edit->first = edit->caret;
        while (edit->first < edit->caret && text_width(dc, text + edit->first, edit->caret - edit->first) > area.right - area.left - 1) ++edit->first;
        text += edit->first;
        int from = max(min(edit->caret, edit->anchor) - edit->first, 0), to = max(max(edit->caret, edit->anchor) - edit->first, 0);
        bool focused = GetFocus() == hwnd;
        if (window->style & WS_DISABLED) SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
        DrawTextA(dc, text, -1, &area, DT_SINGLELINE | DT_NOPREFIX);
        RECT marked = {area.left + text_width(dc, text, from), area.top, min(area.left + text_width(dc, text, to), area.right), area.bottom};
        if (focused && from < to) {
            fill(dc, marked.left, marked.top, marked.right, marked.bottom, GetSysColor(COLOR_HIGHLIGHT));
            SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
            DrawTextA(dc, text + from, to - from, &marked, DT_SINGLELINE | DT_NOPREFIX);
        } else if (focused) {
            int x = area.left + text_width(dc, text, edit->caret - edit->first);
            fill(dc, x, area.top, x + 1, area.bottom, BLACK);
        }
    }
    if (window->style & WS_BORDER || window->ex_style & WS_EX_CLIENTEDGE) kit_sunken(dc, all);
    EndPaint(hwnd, &paint);
}

static void replace(Window *window, Edit *edit, const char *with)
{
    const char *text = window->text ? window->text : "";
    int length = (int)strlen(text), from = min(edit->caret, edit->anchor), to = max(edit->caret, edit->anchor), added = (int)strlen(with);
    if (edit->limit) added = max(min(added, edit->limit - (length - (to - from))), 0);
    char *made = malloc((size_t)(length + added) + 1);
    if (!made) return;
    memcpy(made, text, (size_t)from);
    memcpy(made + from, with, (size_t)added);
    memcpy(made + from + added, text + to, (size_t)(length - to) + 1);
    free(window->text);
    window->text = made;
    edit->caret = edit->anchor = from + added;
    InvalidateRect(handle_of(window), NULL, TRUE);
    kit_control_notify(window, EN_CHANGE);
}

static void move_caret(Window *window, Edit *edit, int to)
{
    edit->caret = max(min(to, window->text ? (int)strlen(window->text) : 0), 0);
    if (!kit_key_held(VK_SHIFT)) edit->anchor = edit->caret;
    InvalidateRect(handle_of(window), NULL, TRUE);
}

static int character_at(const Window *window, const Edit *edit, int x)
{
    char stars[256];
    const char *text = shown_text(window, stars, sizeof stars) + edit->first;
    int at = 0;
    while (text[at] && text_width(window->dc, text, at + 1) <= x - MARGIN + 2) ++at;
    return at + edit->first;
}

static void edit_key(Window *window, Edit *edit, WPARAM key)
{
    int length = window->text ? (int)strlen(window->text) : 0;
    if (key == VK_LEFT) move_caret(window, edit, edit->caret - 1);
    else if (key == VK_RIGHT) move_caret(window, edit, edit->caret + 1);
    else if (key == VK_HOME) move_caret(window, edit, 0);
    else if (key == VK_END) move_caret(window, edit, length);
    else if (key == VK_DELETE && !(window->style & ES_READONLY)) {
        if (edit->caret == edit->anchor) edit->caret = min(edit->caret + 1, length);
        replace(window, edit, "");
    }
}

static void edit_character(Window *window, Edit *edit, WPARAM character)
{
    if (window->style & ES_READONLY) return;
    if (character == VK_BACK) {
        if (edit->caret == edit->anchor) edit->caret = max(edit->caret - 1, 0);
        replace(window, edit, "");
    } else if (character == VK_RETURN && window->style & ES_MULTILINE) {
        replace(window, edit, "\r\n");
    } else if (character >= ' ' && (!(window->style & ES_NUMBER) || (character >= '0' && character <= '9'))) {
        replace(window, edit, (char[]){(char)character, 0});
    }
}

LRESULT CALLBACK kit_edit_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) return (window->data = calloc(1, sizeof(Edit))) != NULL;
    Edit *edit = window->data;
    LRESULT result;
    switch (message) {
    case WM_NCDESTROY: free(edit), window->data = NULL; return 0;
    case WM_PAINT: paint_edit(window, edit); return 0;
    case WM_GETDLGCODE: return DLGC_HASSETSEL | DLGC_WANTCHARS | DLGC_WANTARROWS | (window->style & ES_MULTILINE ? DLGC_WANTALLKEYS : 0);
    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        SetCapture(hwnd);
        move_caret(window, edit, character_at(window, edit, (SHORT)LOWORD(lparam)));
        return 0;
    case WM_MOUSEMOVE:
        if (GetCapture() == hwnd) edit->caret = character_at(window, edit, (SHORT)LOWORD(lparam)), InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    case WM_LBUTTONUP: ReleaseCapture(); return 0;
    case WM_KEYDOWN: edit_key(window, edit, wparam); return 0;
    case WM_CHAR: edit_character(window, edit, wparam); return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(hwnd, NULL, TRUE);
        kit_control_notify(window, message == WM_SETFOCUS ? EN_SETFOCUS : EN_KILLFOCUS);
        return 0;
    case EM_SETLIMITTEXT: edit->limit = (int)wparam; return 0;
    case EM_SETREADONLY:
        window->style = wparam ? window->style | ES_READONLY : window->style & ~(DWORD)ES_READONLY;
        InvalidateRect(hwnd, NULL, TRUE);
        return TRUE;
    case EM_GETSEL: {
        DWORD from = (DWORD)min(edit->caret, edit->anchor), to = (DWORD)max(edit->caret, edit->anchor);
        if (wparam) *(DWORD *)wparam = from;
        if (lparam) *(DWORD *)lparam = to;
        return MAKELONG(from, to);
    }
    case EM_SETSEL: {
        int length = window->text ? (int)strlen(window->text) : 0, from = (int)wparam, to = (int)lparam;
        edit->anchor = from < 0 ? edit->caret : min(from, length);
        edit->caret = from < 0 ? edit->caret : to < 0 ? length : min(to, length);
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    }
    case EM_REPLACESEL: replace(window, edit, lparam ? (const char *)lparam : ""); return 0;
    case WM_SETTEXT:
        result = kit_default(hwnd, message, wparam, lparam);
        edit->caret = edit->anchor = edit->first = 0;
        InvalidateRect(hwnd, NULL, TRUE);
        kit_control_notify(window, EN_CHANGE);
        return result;
    }
    return kit_default(hwnd, message, wparam, lparam);
}

void kit_register_controls(void)
{
    static bool done;
    if (done) return;
    done = true;
    HBRUSH face = (HBRUSH)(UINT_PTR)(COLOR_3DFACE + 1);
    const WNDCLASSA classes[] = {
        {.lpszClassName = "Button", .lpfnWndProc = button_proc, .style = CS_DBLCLKS},
        {.lpszClassName = "Static", .lpfnWndProc = static_proc},
        {.lpszClassName = "Edit", .lpfnWndProc = kit_edit_proc},
        {.lpszClassName = "ListBox", .lpfnWndProc = kit_list_proc, .style = CS_DBLCLKS},
        {.lpszClassName = "ComboBox", .lpfnWndProc = kit_combo_proc, .style = CS_DBLCLKS},
        {.lpszClassName = "ScrollBar", .lpfnWndProc = static_proc},
        {.lpszClassName = "SysListView32", .lpfnWndProc = kit_list_view_proc, .style = CS_DBLCLKS},
        {.lpszClassName = "SysTabControl32", .lpfnWndProc = kit_tabs_proc},
        {.lpszClassName = "msctls_trackbar32", .lpfnWndProc = kit_trackbar_proc},
        {.lpszClassName = "#32770", .lpfnWndProc = kit_dialog_proc, .hbrBackground = face, .cbWndExtra = 3 * sizeof(LONG_PTR)}};
    for (size_t i = 0; i < SDL_arraysize(classes); ++i) RegisterClassA(&classes[i]);
}
