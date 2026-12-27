/* Dialogs made from resource templates, and the calls that reach their controls. */
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Dialog { INT_PTR result; bool ended; UINT default_id; HWND focus; HFONT font; } Dialog;

/* Templates: 16-bit words, with each control starting on a 4-byte boundary. */
typedef struct Reader { const BYTE *at, *end, *start; bool failed; } Reader;

static WORD word(Reader *in)
{
    WORD value = 0;
    if (in->end - in->at < 2) return in->failed = true, (WORD)0;
    memcpy(&value, in->at, sizeof value);
    in->at += sizeof value;
    return value;
}

static DWORD dword(Reader *in)
{
    DWORD low = word(in);
    return low | (DWORD)word(in) << 16;
}

static void align(Reader *in)
{
    while ((in->at - in->start) & 3 && in->at < in->end) ++in->at;
}

/* A name: nothing, a number after 0xffff, or text. */
static UINT name(Reader *in, char *text, size_t size)
{
    WCHAR wide[512];
    size_t length = 0;
    *text = 0;
    WORD first = word(in);
    if (first == 0xffff) return word(in);
    for (WORD unit = first; unit && !in->failed; unit = word(in)) {
        if (length < SDL_arraysize(wide) - 1) wide[length++] = (WCHAR)unit;
    }
    int made = length ? WideCharToMultiByte(CP_ACP, 0, wide, (int)length, text, (int)size - 1, NULL, NULL) : 0;
    text[max(made, 0)] = 0;
    return 0;
}

typedef struct Template {
    bool extended;
    DWORD style, ex_style;
    int count, x, y, width, height, points, weight;
    BYTE italic;
    char title[256], face[64];
} Template;

static void read_box(Reader *in, int *x, int *y, int *width, int *height)
{
    *x = (SHORT)word(in), *y = (SHORT)word(in), *width = (SHORT)word(in), *height = (SHORT)word(in);
}

static void read_template(Reader *in, Template *out)
{
    char skipped[256];
    DWORD first = dword(in);
    out->extended = first == 0xffff0001;
    if (out->extended) dword(in), out->ex_style = dword(in), out->style = dword(in);
    else out->style = first, out->ex_style = dword(in);
    out->count = word(in);
    read_box(in, &out->x, &out->y, &out->width, &out->height);
    name(in, skipped, sizeof skipped); /* menu */
    name(in, skipped, sizeof skipped); /* class */
    name(in, out->title, sizeof out->title);
    out->points = 8, out->weight = FW_NORMAL;
    snprintf(out->face, sizeof out->face, "MS Sans Serif");
    if (!(out->style & DS_SETFONT)) return;
    out->points = word(in);
    if (out->extended) out->weight = word(in), out->italic = (BYTE)word(in);
    name(in, out->face, sizeof out->face);
}

/* A new dialog takes the keyboard, and passes it to its first control unless the program already chose one. */
static void take_focus(HWND dialog)
{
    const Window *window = window_of(GetFocus());
    if (!window || (handle_of(window) != dialog && window->parent != dialog)) SetFocus(dialog);
}

/* The kit's own face is wider than the font Windows uses for dialogs at its usual 8 points, and text would not
 * fit the space the program's author gave it; an average width of 6 brings the letters to the same widths. */
static HFONT dialog_font(const Template *shape)
{
    static const char *const usual[] = {"MS Shell Dlg", "MS Shell Dlg 2", "MS Sans Serif", "Microsoft Sans Serif"};
    LOGFONTA log = {.lfHeight = -MulDiv(shape->points, 96, 72), .lfWeight = shape->weight, .lfItalic = shape->italic, .lfCharSet = DEFAULT_CHARSET};
    for (size_t i = 0; i < SDL_arraysize(usual); ++i) {
        if (shape->points == 8 && shape->weight < FW_BOLD && !SDL_strcasecmp(shape->face, usual[i])) log.lfWidth = 6;
    }
    snprintf(log.lfFaceName, sizeof log.lfFaceName, "%s", shape->face);
    return kit_own_font(&log);
}

/* Dialog units are fractions of the font's size: a quarter of its average width and an eighth of its height. */
static SIZE base_units(HDC dc, HFONT font)
{
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    SIZE size = {0, 0};
    TEXTMETRICA metrics;
    HGDIOBJ before = SelectObject(dc, font);
    GetTextExtentPoint32A(dc, letters, 52, &size);
    GetTextMetricsA(dc, &metrics);
    SelectObject(dc, before);
    return (SIZE){max((size.cx / 26 + 1) / 2, 1), max(metrics.tmHeight, 1)};
}

static bool make_control(Reader *in, const Template *shape, HWND dialog, SIZE unit, HFONT font)
{
    static const char *const standard[] = {"Button", "Edit", "Static", "ListBox", "ScrollBar", "ComboBox"};
    char class_name[128], text[512];
    int x, y, width, height;
    align(in);
    DWORD style, ex_style;
    if (shape->extended) dword(in), ex_style = dword(in), style = dword(in);
    else style = dword(in), ex_style = dword(in);
    read_box(in, &x, &y, &width, &height);
    DWORD id = shape->extended ? dword(in) : word(in);
    UINT known = name(in, class_name, sizeof class_name);
    if (known >= 0x80 && known <= 0x85) snprintf(class_name, sizeof class_name, "%s", standard[known - 0x80]);
    name(in, text, sizeof text);
    WORD extra = word(in);
    if (in->failed || in->end - in->at < extra) return false;
    in->at += extra;
    HWND made = CreateWindowExA(ex_style | WS_EX_NOPARENTNOTIFY, class_name, text, (style | WS_CHILD) & ~(DWORD)WS_VISIBLE, MulDiv(x, unit.cx, 4),
                                MulDiv(y, unit.cy, 8), MulDiv(width, unit.cx, 4), MulDiv(height, unit.cy, 8), dialog,
                                (HMENU)(UINT_PTR)id, NULL, NULL);
    if (!made) return fprintf(stderr, "dialog: no control class \"%s\"\n", class_name), false;
    SendMessageA(made, WM_SETFONT, (WPARAM)font, FALSE);
    if (known == 0x80 && (style & 0xf) == BS_DEFPUSHBUTTON) SendMessageA(dialog, DM_SETDEFID, id, 0);
    if (style & WS_VISIBLE) ShowWindow(made, SW_SHOW);
    return true;
}

static Dialog *dialog_of(HWND hwnd)
{
    const Window *window = window_of(hwnd);
    return window && window->class->lpfnWndProc == kit_dialog_proc ? window->data : NULL;
}

static DLGPROC opening_proc;

static HWND make_dialog_data(HINSTANCE instance, const BYTE *data, size_t size, HWND owner, DLGPROC proc, LPARAM parameter)
{
    if (!data || !size) return NULL;
    Reader in = {data, data + size, data, false};
    Template shape = {0};
    read_template(&in, &shape);
    HDC screen = GetDC(NULL);
    HFONT font = dialog_font(&shape);
    SIZE unit = base_units(screen, font);
    int width = MulDiv(shape.width, unit.cx, 4), height = MulDiv(shape.height, unit.cy, 8);
    int x = MulDiv(shape.x, unit.cx, 4), y = MulDiv(shape.y, unit.cy, 8);
    RECT around = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    const Window *over = window_of(owner), *main = kit_main_window();
    if (main) GetClientRect(handle_of(main), &around);
    bool child = shape.style & WS_CHILD;
    if (shape.style & DS_CENTER) x = (around.right - width) / 2, y = (around.bottom - height) / 2;
    else if (over && !child && !(shape.style & DS_ABSALIGN)) x += kit_origin(over).x, y += kit_origin(over).y;
    if (!child) { /* Windows keeps all of a dialog on the screen */
        x = max(min(x, around.right - width - FRAME), FRAME);
        y = max(min(y, around.bottom - height - FRAME), FRAME + CAPTION);
    }
    opening_proc = proc;
    HWND dialog = CreateWindowExA(shape.ex_style, "#32770", shape.title, shape.style & ~(DWORD)WS_VISIBLE, x, y, width, height, owner, NULL,
                                  instance, (LPVOID)(uintptr_t)parameter);
    opening_proc = NULL;
    Window *window = window_of(dialog);
    if (!window) return DeleteObject(font), NULL;
    dialog_of(dialog)->font = window->font = font;
    if (has_caption(shape.style) && !child) kit_draw_frame(window);
    for (int i = 0; i < shape.count; ++i) {
        if (!make_control(&in, &shape, dialog, unit, font) && !(shape.style & DS_NOFAILCREATE)) return DestroyWindow(dialog), NULL;
    }
    SetWindowLongPtrA(dialog, DWLP_DLGPROC, (LONG_PTR)proc);
    HWND first = GetNextDlgTabItem(dialog, NULL, FALSE);
    if ((BOOL)SendMessageA(dialog, WM_INITDIALOG, (WPARAM)first, parameter) && window_of(dialog)) {
        SetFocus(first);
        if (first && (UINT)SendMessageA(first, WM_GETDLGCODE, 0, 0) & DLGC_HASSETSEL) SendMessageA(first, EM_SETSEL, 0, -1);
    }
    if (window_of(dialog) && shape.style & WS_VISIBLE) ShowWindow(dialog, SW_SHOW), child ? (void)0 : take_focus(dialog);
    return window_of(dialog) ? dialog : NULL;
}

static HWND make_dialog(HINSTANCE instance, LPCSTR resource, HWND owner, DLGPROC proc, LPARAM parameter)
{
    HRSRC found = FindResourceA(instance, resource, RT_DIALOG);
    const BYTE *data = found ? LockResource(LoadResource(instance, found)) : NULL;
    return data ? make_dialog_data(instance, data, SizeofResource(instance, found), owner, proc, parameter) : NULL;
}

HWND WINAPI CreateDialogParamA(HINSTANCE instance, LPCSTR resource, HWND parent, DLGPROC proc, LPARAM parameter)
{
    return make_dialog(instance, resource, parent, proc, parameter);
}

HWND WINAPI CreateDialogIndirectParamA(HINSTANCE instance, LPCDLGTEMPLATEA dialog_template, HWND parent, DLGPROC proc,
                                       LPARAM parameter)
{
    return make_dialog_data(instance, (const BYTE *)dialog_template, 0x10000, parent, proc, parameter);
}

INT_PTR WINAPI DialogBoxIndirectParamA(HINSTANCE instance, LPCDLGTEMPLATEA dialog_template, HWND owner, DLGPROC proc,
                                       LPARAM parameter)
{
    HWND before = GetFocus(), dialog;
    bool was_enabled = IsWindowEnabled(owner);
    if (was_enabled) EnableWindow(owner, FALSE);
    ReleaseCapture();
    dialog = make_dialog_data(instance, (const BYTE *)dialog_template, 0x10000, owner, proc, parameter);
    INT_PTR result = -1;
    if (dialog && !dialog_of(dialog)->ended) ShowWindow(dialog, SW_SHOW), take_focus(dialog);
    MSG message;
    while (dialog_of(dialog)) {
        Dialog *state = dialog_of(dialog);
        result = state->result;
        if (state->ended) break;
        if (!GetMessageA(&message, NULL, 0, 0)) {
            PostQuitMessage((int)message.wParam);
            break;
        }
        if (IsDialogMessageA(dialog, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (was_enabled) EnableWindow(owner, TRUE);
    if (window_of(dialog)) DestroyWindow(dialog);
    if (window_of(before)) SetFocus(before);
    return result;
}

INT_PTR WINAPI DialogBoxParamA(HINSTANCE instance, LPCSTR resource, HWND owner, DLGPROC proc, LPARAM parameter)
{
    HWND before = GetFocus(), dialog;
    bool was_enabled = IsWindowEnabled(owner);
    if (was_enabled) EnableWindow(owner, FALSE);
    ReleaseCapture();
    dialog = make_dialog(instance, resource, owner, proc, parameter);
    INT_PTR result = -1;
    if (dialog && !dialog_of(dialog)->ended) ShowWindow(dialog, SW_SHOW), take_focus(dialog);
    MSG message;
    while (dialog_of(dialog)) {
        Dialog *state = dialog_of(dialog);
        result = state->result;
        if (state->ended) break;
        if (!GetMessageA(&message, NULL, 0, 0)) {
            PostQuitMessage((int)message.wParam);
            break;
        }
        if (IsDialogMessageA(dialog, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (was_enabled) EnableWindow(owner, TRUE);
    if (window_of(dialog)) DestroyWindow(dialog);
    if (window_of(before)) SetFocus(before);
    return result;
}

BOOL WINAPI EndDialog(HWND hwnd, INT_PTR result)
{
    Dialog *dialog = dialog_of(hwnd);
    if (!dialog) return FALSE;
    dialog->result = result;
    dialog->ended = true;
    ShowWindow(hwnd, SW_HIDE);
    PostMessageA(hwnd, WM_NULL, 0, 0);
    return TRUE;
}

static LRESULT dialog_default(HWND hwnd, Dialog *dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_CLOSE: PostMessageA(hwnd, WM_COMMAND, IDCANCEL, (LPARAM)GetDlgItem(hwnd, IDCANCEL)); return 0;
    case DM_GETDEFID: return dialog->default_id ? MAKELONG(dialog->default_id, DC_HASDEFID) : 0;
    case DM_SETDEFID: dialog->default_id = (UINT)wparam; return TRUE;
    case WM_SETFOCUS: SetFocus(window_of(dialog->focus) ? dialog->focus : GetNextDlgTabItem(hwnd, NULL, FALSE)); return 0;
    default: return kit_default(hwnd, message, wparam, lparam);
    }
}

bool kit_dialog_prepare(Window *window)
{
    if (!window->data) window->data = calloc(1, sizeof(Dialog));
    return window->data != NULL;
}

int kit_window_is_dialog(HWND hwnd)
{
    const Window *window = window_of(hwnd);
    return window && window->class->lpfnWndProc == kit_dialog_proc;
}

LRESULT CALLBACK kit_dialog_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        if (!window->data && !(window->data = calloc(1, sizeof(Dialog)))) return FALSE;
        if (opening_proc) SetWindowLongPtrA(hwnd, DWLP_DLGPROC, (LONG_PTR)opening_proc);
        DLGPROC proc = (DLGPROC)GetWindowLongPtrA(hwnd, DWLP_DLGPROC);
        if (proc) (void)proc(hwnd, message, wparam, lparam);
        return TRUE;
    }
    Dialog *dialog = window->data;
    if (message == WM_NCDESTROY) {
        if (dialog->font) DeleteObject(dialog->font);
        free(dialog);
        window->data = NULL;
        return 0;
    }
    DLGPROC proc = (DLGPROC)GetWindowLongPtrA(hwnd, DWLP_DLGPROC);
    INT_PTR answer = proc ? proc(hwnd, message, wparam, lparam) : 0;
    /* A procedure declared to return BOOL sets only the low half of the register; the rest is left over from before. */
    if (!(BOOL)answer) return dialog_default(hwnd, dialog, message, wparam, lparam);
    if (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC) return answer;
    return message == WM_INITDIALOG ? TRUE : GetWindowLongPtrA(hwnd, DWLP_MSGRESULT);
}

/* The keyboard */

HWND WINAPI GetNextDlgTabItem(HWND dialog, HWND control, BOOL previous)
{
    int from = window_of(control) ? (int)(window_of(control) - kit_windows) : previous ? 0 : WINDOWS - 1;
    for (int step = 1; step <= WINDOWS; ++step) {
        int at = (from + (previous ? WINDOWS - step : step)) % WINDOWS;
        const Window *window = &kit_windows[at];
        bool usable = window->used && window->parent == dialog && is_child(window) && window->visible | !IsWindowVisible(dialog);
        if (usable && window->style & WS_TABSTOP && !(window->style & WS_DISABLED)) return handle_of(window);
    }
    return control;
}

static void move_focus(HWND dialog, bool previous)
{
    HWND next = GetNextDlgTabItem(dialog, GetFocus(), previous);
    if (!window_of(next)) return;
    SetFocus(next);
    if ((UINT)SendMessageA(next, WM_GETDLGCODE, 0, 0) & DLGC_HASSETSEL) SendMessageA(next, EM_SETSEL, 0, -1);
}

/* Enter means the button that has the focus, or else the default one. */
static void press_default(HWND dialog)
{
    HWND focus = GetFocus();
    UINT id = IDOK;
    if (window_of(focus) && (UINT)SendMessageA(focus, WM_GETDLGCODE, 0, 0) & (DLGC_DEFPUSHBUTTON | DLGC_UNDEFPUSHBUTTON)) {
        id = (UINT)GetDlgCtrlID(focus);
    } else {
        DWORD given = (DWORD)SendMessageA(dialog, DM_GETDEFID, 0, 0);
        if (HIWORD(given) == DC_HASDEFID) id = LOWORD(given);
    }
    HWND button = GetDlgItem(dialog, (int)id);
    if (!button || IsWindowEnabled(button)) SendMessageA(dialog, WM_COMMAND, id, (LPARAM)button);
}

BOOL WINAPI IsDialogMessageA(HWND dialog, LPMSG message)
{
    const Window *window = window_of(message->hwnd);
    while (window && handle_of(window) != dialog) window = is_child(window) ? window_of(window->parent) : NULL;
    if (!window) return FALSE;
    if (message->message == WM_KEYDOWN) {
        UINT wants = (UINT)SendMessageA(message->hwnd, WM_GETDLGCODE, message->wParam, (LPARAM)message);
        bool all = wants & DLGC_WANTALLKEYS;
        WPARAM key = message->wParam;
        if (key == VK_TAB && !all && !(wants & DLGC_WANTTAB)) return move_focus(dialog, kit_key_held(VK_SHIFT)), TRUE;
        if (key == VK_RETURN && !all) return press_default(dialog), TRUE;
        if (key == VK_ESCAPE && !all) return SendMessageA(dialog, WM_COMMAND, IDCANCEL, (LPARAM)GetDlgItem(dialog, IDCANCEL)), TRUE;
        if (key >= VK_LEFT && key <= VK_DOWN && !(wants & (DLGC_WANTARROWS | DLGC_WANTALLKEYS))) {
            move_focus(dialog, key == VK_LEFT || key == VK_UP);
            if ((UINT)SendMessageA(GetFocus(), WM_GETDLGCODE, 0, 0) & DLGC_RADIOBUTTON) SendMessageA(GetFocus(), BM_CLICK, 0, 0);
            return TRUE;
        }
    }
    TranslateMessage(message);
    DispatchMessageA(message);
    return TRUE;
}

/* Controls by number */

HWND WINAPI GetDlgItem(HWND dialog, int id)
{
    for (int i = 0; i < WINDOWS; ++i) {
        const Window *window = &kit_windows[i];
        if (window->used && is_child(window) && window->parent == dialog && (int)window->id == id) return handle_of(window);
    }
    return NULL;
}

LRESULT WINAPI SendDlgItemMessageA(HWND dialog, int id, UINT message, WPARAM wparam, LPARAM lparam)
{
    HWND control = GetDlgItem(dialog, id);
    return control ? SendMessageA(control, message, wparam, lparam) : 0;
}

UINT WINAPI GetDlgItemTextA(HWND dialog, int id, LPSTR text, int size)
{
    if (text && size > 0) *text = 0;
    return (UINT)GetWindowTextA(GetDlgItem(dialog, id), text, size);
}

BOOL WINAPI SetDlgItemTextA(HWND dialog, int id, LPCSTR text) { return SetWindowTextA(GetDlgItem(dialog, id), text); }

UINT WINAPI GetDlgItemInt(HWND dialog, int id, BOOL *translated, BOOL is_signed)
{
    char text[32], *end;
    GetDlgItemTextA(dialog, id, text, sizeof text);
    char *start = text + strspn(text, " \t");
    long long value = strtoll(start, &end, 10);
    bool good = end != start && !end[strspn(end, " \t")] &&
                (is_signed ? value >= INT32_MIN && value <= INT32_MAX : value >= 0 && value <= UINT32_MAX);
    if (translated) *translated = good;
    return good ? (UINT)value : 0;
}

BOOL WINAPI SetDlgItemInt(HWND dialog, int id, UINT value, BOOL is_signed)
{
    char text[16];
    snprintf(text, sizeof text, is_signed ? "%d" : "%u", value);
    return SetDlgItemTextA(dialog, id, text);
}

BOOL WINAPI CheckDlgButton(HWND dialog, int id, UINT check)
{
    SendDlgItemMessageA(dialog, id, BM_SETCHECK, check, 0);
    return GetDlgItem(dialog, id) != NULL;
}

UINT WINAPI IsDlgButtonChecked(HWND dialog, int id) { return (UINT)SendDlgItemMessageA(dialog, id, BM_GETCHECK, 0, 0); }

BOOL WINAPI CheckRadioButton(HWND dialog, int first, int last, int check)
{
    for (int id = first; id <= last; ++id) CheckDlgButton(dialog, id, id == check);
    return TRUE;
}

BOOL WINAPI MapDialogRect(HWND dialog, LPRECT rect)
{
    const Window *window = window_of(dialog);
    if (!window || !rect || !window->font) return FALSE;
    SIZE unit = base_units(window->dc, window->font);
    *rect = (RECT){MulDiv(rect->left, unit.cx, 4), MulDiv(rect->top, unit.cy, 8), MulDiv(rect->right, unit.cx, 4), MulDiv(rect->bottom, unit.cy, 8)};
    return TRUE;
}
