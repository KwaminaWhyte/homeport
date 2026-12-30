/* The standard controls: buttons, check boxes, radio buttons, group boxes and static text.
 * Their looks follow Windows 95. */
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WHITE = 0xffffff, LIGHT = 0xdfdfdf, SHADE = 0x808080, BLACK = 0, BOX = 13 };

typedef struct Button { UINT check; bool pressed, icon; HANDLE picture; } Button; /* the picture belongs to the program */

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
    int edge = window->edge = window->style & WS_THICKFRAME ? GetSystemMetrics(SM_CXFRAME) : FRAME;
    int width = width_of(window) + 2 * edge, height = height_of(window) + 2 * edge + CAPTION;
    if (!window->frame) {
        window->frame = kit_own_bitmap(width, height);
        window->frame_dc = kit_own_dc();
        if (!window->frame || !window->frame_dc) return;
        SelectObject(window->frame_dc, window->frame);
    }
    RECT all = {0, 0, width, height}, title = {edge + 4, edge, width - edge, edge + CAPTION};
    fill(window->frame_dc, 0, 0, width, height, GetSysColor(COLOR_3DFACE));
    raised(window->frame_dc, all);
    fill(window->frame_dc, edge, edge, width - edge, edge + CAPTION - 1, GetSysColor(COLOR_ACTIVECAPTION));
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
static LRESULT CALLBACK static_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

/* A group box is only its frame and title: the controls inside it show, whichever was made first. A picture control
   without a picture covers nothing either. */
RECT kit_control_hole(const Window *window)
{
    if (window->class->lpfnWndProc == static_proc && kit_static_is_empty(window)) {
        int edge = window->style & WS_BORDER ? 1 : 0;
        return (RECT){edge, edge, width_of(window) - edge, height_of(window) - edge};
    }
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
        if (button->picture && window->style & (BS_ICON | BS_BITMAP)) kit_draw_centered(dc, text, button->picture, button->icon);
        else kit_control_text(dc, window, text, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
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
    case BM_GETIMAGE: return button->icon == (wparam != IMAGE_BITMAP) ? (LRESULT)button->picture : 0;
    case BM_SETIMAGE: {
        HANDLE before = button->picture;
        button->picture = (HANDLE)lparam, button->icon = wparam != IMAGE_BITMAP;
        InvalidateRect(hwnd, NULL, TRUE);
        return (LRESULT)before;
    }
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
    LRESULT result;
    if (kit_static_picture(window, message, wparam, lparam, &result)) return result;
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
    else kit_draw_static_picture(window, dc);
    if (window->style & WS_BORDER) ring(dc, all, GetSysColor(COLOR_WINDOWFRAME), GetSysColor(COLOR_WINDOWFRAME));
    EndPaint(hwnd, &paint);
    return 0;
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
        {.lpszClassName = "ScrollBar", .lpfnWndProc = kit_scroll_bar_proc},
        {.lpszClassName = "SysListView32", .lpfnWndProc = kit_list_view_proc, .style = CS_DBLCLKS},
        {.lpszClassName = "SysTabControl32", .lpfnWndProc = kit_tabs_proc},
        {.lpszClassName = "msctls_trackbar32", .lpfnWndProc = kit_trackbar_proc},
        {.lpszClassName = "msctls_progress32", .lpfnWndProc = kit_progress_proc},
        {.lpszClassName = "msctls_statusbar32", .lpfnWndProc = kit_status_bar_proc, .style = CS_DBLCLKS},
        {.lpszClassName = "ToolbarWindow32", .lpfnWndProc = kit_tool_bar_proc, .style = CS_DBLCLKS},
        {.lpszClassName = "msctls_updown32", .lpfnWndProc = kit_up_down_proc},
        {.lpszClassName = "tooltips_class32", .lpfnWndProc = kit_tool_tip_proc},
        {.lpszClassName = "SysTreeView32", .lpfnWndProc = kit_tree_view_proc, .style = CS_DBLCLKS},
        /* Windows has these once the library of the same age is loaded, which LoadLibrary takes for there. */
        {.lpszClassName = "RICHEDIT", .lpfnWndProc = kit_rich_edit_10, .style = CS_DBLCLKS},
        {.lpszClassName = "RichEdit20A", .lpfnWndProc = kit_rich_edit_20a, .style = CS_DBLCLKS},
        {.lpszClassName = "RichEdit20W", .lpfnWndProc = kit_rich_edit_20w, .style = CS_DBLCLKS},
        {.lpszClassName = "RICHEDIT50W", .lpfnWndProc = kit_rich_edit_20w, .style = CS_DBLCLKS},
        {.lpszClassName = "#32770", .lpfnWndProc = kit_dialog_proc, .hbrBackground = face, .cbWndExtra = 3 * sizeof(LONG_PTR)}};
    for (size_t i = 0; i < SDL_arraysize(classes); ++i) RegisterClassA(&classes[i]); /* of no module: a program may have its own by the same name */
}
