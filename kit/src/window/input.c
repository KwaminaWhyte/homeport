/* The keyboard and mouse: what is held now, for programs that ask, and the messages for those that wait. */
#include "window.h"
#include "screen.h"
#include "clock.h"
#include "mouse_counts.h"
#include "picture.h"
#include "raw_input.h"
#include "settings.h"

#include <string.h>

static BYTE keys[256];
static POINT cursor;
static HWND focus, capture;
static bool app_active;
static HCURSOR shape = (HCURSOR)(uintptr_t)1;
static int cursor_count;
static Uint64 last_pump;
static Uint64 tapped[256]; /* when each key went down, plus 1, until GetAsyncKeyState has told of it */
void (*kit_device_input)(int keyboard, int code, int value);

/* Set 1 scan codes, which DirectInput's DIK_ codes are, with 0x80 for the keys of the enhanced keyboard. */
static const BYTE digits_and_letters[] = {['0'] = 0x0B, ['1'] = 2, 3, 4, 5, 6, 7, 8, 9, 0x0A, ['A'] = 0x1E, 0x30, 0x2E, 0x20, 0x12,
    0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
static const BYTE pad_scans[] = {0x52, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49, 0x37, 0x4E, 0, 0x4A, 0x53, 0xB5};
static const struct { BYTE code, scan; } other_scans[] = {
    {VK_ESCAPE, 0x01}, {VK_OEM_MINUS, 0x0C}, {VK_OEM_PLUS, 0x0D}, {VK_BACK, 0x0E}, {VK_TAB, 0x0F}, {VK_OEM_4, 0x1A}, {VK_OEM_6, 0x1B},
    {VK_RETURN, 0x1C}, {VK_LCONTROL, 0x1D}, {VK_CONTROL, 0x1D}, {VK_OEM_1, 0x27}, {VK_OEM_7, 0x28}, {VK_OEM_3, 0x29}, {VK_LSHIFT, 0x2A},
    {VK_SHIFT, 0x2A}, {VK_OEM_5, 0x2B}, {VK_OEM_COMMA, 0x33}, {VK_OEM_PERIOD, 0x34}, {VK_OEM_2, 0x35}, {VK_RSHIFT, 0x36}, {VK_LMENU, 0x38},
    {VK_MENU, 0x38}, {VK_SPACE, 0x39}, {VK_CAPITAL, 0x3A}, {VK_F11, 0x57}, {VK_F12, 0x58}, {VK_RCONTROL, 0x9D}, {VK_RMENU, 0xB8},
    {VK_PAUSE, 0xC5}, {VK_HOME, 0xC7}, {VK_UP, 0xC8}, {VK_PRIOR, 0xC9}, {VK_LEFT, 0xCB}, {VK_RIGHT, 0xCD}, {VK_END, 0xCF}, {VK_DOWN, 0xD0},
    {VK_NEXT, 0xD1}, {VK_INSERT, 0xD2}, {VK_DELETE, 0xD3}};

static BYTE scan_code(WPARAM code)
{
    if (code < sizeof digits_and_letters) {
        if (digits_and_letters[code]) return digits_and_letters[code];
    }
    if (code >= VK_NUMPAD0 && code <= VK_DIVIDE) return pad_scans[code - VK_NUMPAD0];
    if (code >= VK_F1 && code <= VK_F10) return (BYTE)(0x3B + code - VK_F1);
    for (size_t i = 0; i < SDL_arraysize(other_scans); ++i) {
        if (other_scans[i].code == code) return other_scans[i].scan;
    }
    return 0;
}

/* What MapVirtualKeyA needs: the virtual key for a set 1 scan code. EX distinguishes left and right. */
BYTE kit_scan_code(int code) { return scan_code((WPARAM)code); }

UINT kit_key_from_scan(UINT scan, bool extended)
{
    BYTE low = (BYTE)(scan & 0x7f);
    if (extended) {
        if (low == 0x1d) return VK_LCONTROL;
        if (low == 0x2a) return VK_LSHIFT;
        if (low == 0x36) return VK_RSHIFT;
        if (low == 0x38) return VK_LMENU;
        for (size_t i = 0; i < SDL_arraysize(other_scans); ++i)
            if (other_scans[i].scan & 0x80 && (other_scans[i].scan & 0x7f) == low) return other_scans[i].code;
    }
    for (int code = '0'; code <= '9'; ++code)
        if ((scan_code((WPARAM)code) & 0x7f) == low) return (UINT)code;
    for (int code = 'A'; code <= 'Z'; ++code)
        if ((scan_code((WPARAM)code) & 0x7f) == low) return (UINT)code;
    for (int code = VK_NUMPAD0; code <= VK_DIVIDE; ++code)
        if (pad_scans[code - VK_NUMPAD0] == low) return (UINT)code;
    for (size_t i = 0; i < SDL_arraysize(other_scans); ++i) {
        if ((other_scans[i].scan & 0x80) || (other_scans[i].scan & 0x7f) != low) continue;
        if (other_scans[i].code == VK_LSHIFT || other_scans[i].code == VK_RSHIFT) return VK_SHIFT;
        if (other_scans[i].code == VK_LCONTROL || other_scans[i].code == VK_RCONTROL) return VK_CONTROL;
        if (other_scans[i].code == VK_LMENU || other_scans[i].code == VK_RMENU) return VK_MENU;
        return other_scans[i].code;
    }
    for (size_t i = 0; i < SDL_arraysize(other_scans); ++i)
        if (other_scans[i].scan & 0x80 && (other_scans[i].scan & 0x7f) == low) return other_scans[i].code;
    return 0;
}

static void hold(int code, bool down)
{
    if (down && !(keys[code] & 0x80)) keys[code] ^= 1, tapped[code] = kit_ticks() + 1;
    keys[code] = (BYTE)((keys[code] & 1) | (down ? 0x80 : 0));
}

bool kit_key_held(int code) { return (keys[code & 0xff] & 0x80) != 0; }

/* A program may ask in a loop without reading its messages, so look at the keyboard here now and then. */
static void refresh(Uint64 every)
{
    Uint64 now = kit_ticks();
    if (now - last_pump < every || !kit_main_window()) return;
    last_pump = now;
    kit_pump();
}

BOOL WINAPI GetKeyboardState(PBYTE state)
{
    if (!state) return FALSE;
    refresh(100);
    memcpy(state, keys, sizeof keys);
    return TRUE;
}

/* What GetKeyState answers until the player presses something else. */
BOOL WINAPI SetKeyboardState(LPBYTE state)
{
    if (!state) return FALSE;
    memcpy(keys, state, sizeof keys);
    return TRUE;
}

/* The keyboard as it is now. A key that was pressed and let go since the last question still counts as down this once, if
 * that was a moment ago: a program that takes long over a picture would otherwise never know of a short tap. */
SHORT WINAPI GetAsyncKeyState(int key)
{
    refresh(4);
    int code = key & 0xff;
    bool pressed = tapped[code] != 0, lately = pressed && kit_ticks() + 1 - tapped[code] <= KIT_TAP_KEPT;
    tapped[code] = 0;
    return (SHORT)((keys[code] & 0x80 || lately ? 0x8000 : 0) | (pressed ? 1 : 0));
}

static HWND keyboard_target(void)
{
    if (window_of(focus)) return focus;
    Window *main = kit_main_window();
    return main ? handle_of(main) : NULL;
}

void kit_key(WPARAM code, bool down, bool repeat) { kit_key_at(code, scan_code(code), down, repeat); }

void kit_key_at(WPARAM code, BYTE scan, bool down, bool repeat)
{
    if (!code) return;
    last_pump = kit_ticks();
    if (!repeat || kit_key_held(code) != down)
        kit_trace("key", "kit vk=0x%02x scan=0x%02x %s repeat=%d", (unsigned)code, scan, down ? "down" : "up", repeat ? 1 : 0);
    if (kit_device_input && scan) kit_device_input(1, scan, down ? 0x80 : 0);
    static const struct { BYTE side, both, other; } pairs[] = {
        {VK_LSHIFT, VK_SHIFT, VK_RSHIFT}, {VK_RSHIFT, VK_SHIFT, VK_LSHIFT}, {VK_LCONTROL, VK_CONTROL, VK_RCONTROL},
        {VK_RCONTROL, VK_CONTROL, VK_LCONTROL}, {VK_LMENU, VK_MENU, VK_RMENU}, {VK_RMENU, VK_MENU, VK_LMENU}};
    hold((int)code, down);
    for (size_t i = 0; i < SDL_arraysize(pairs); ++i) {
        if (pairs[i].side != code) continue;
        hold(pairs[i].both, down || kit_key_held(pairs[i].other));
        code = pairs[i].both;
        break;
    }
    bool system = kit_key_held(VK_MENU) || code == VK_MENU;
    UINT message = system ? (down ? WM_SYSKEYDOWN : WM_SYSKEYUP) : down ? WM_KEYDOWN : WM_KEYUP;
    kit_raw_key((WORD)code, scan, message);
    if (kit_raw_replaces(true)) return;
    DWORD detail = 1 | (DWORD)(scan & 0x7f) << 16 | (scan & 0x80 ? 1u << 24 : 0) | (repeat || !down ? 1u << 30 : 0) | (down ? 0 : 1u << 31) | (system ? 1u << 29 : 0);
    PostMessageA(keyboard_target(), message, code, (LPARAM)(LONG)detail);
}

void kit_text(const char *text)
{
    if (text[0] > 0 && !text[1] && !kit_raw_replaces(true)) PostMessageA(keyboard_target(), WM_CHAR, (WPARAM)text[0], 1);
}

/* The other characters arrive as text, which knows the keyboard's layout. These are not text to the Mac. */
BOOL WINAPI TranslateMessage(const MSG *message)
{
    WPARAM code = message->wParam, made = 0;
    if (message->message == WM_SYSKEYDOWN) { /* with Alt held the Mac's text is another one, so the key's own letter is told */
        if (code >= 'A' && code <= 'Z') made = code - 'A' + 'a';
        else if ((code >= '0' && code <= '9') || code == VK_RETURN) made = code;
        return made ? PostMessageA(message->hwnd, WM_SYSCHAR, made, message->lParam) : FALSE;
    }
    if (message->message != WM_KEYDOWN) return FALSE;
    if (code == VK_RETURN || code == VK_ESCAPE || code == VK_BACK || code == VK_TAB) made = code;
    else if (code >= 'A' && code <= 'Z' && kit_key_held(VK_CONTROL)) made = code - 'A' + 1;
    return made ? PostMessageA(message->hwnd, WM_CHAR, made, message->lParam) : FALSE;
}

/* Mouse */

/* The innermost window there is asked first, as on Windows; one that lets the mouse through gives way to what lies behind it, and so
   does one that shows its neighbour. */
static Window *hit_inside(const Window *window, POINT at, POINT screen)
{
    Window *order[WINDOWS], *clear = NULL;
    for (int i = kit_in_order(order) - 1; i >= 0; --i) {
        Window *child = order[i];
        if (!child->used || !child->visible || !is_child(child) || child->parent != handle_of(window)) continue;
        POINT inside = {at.x - child->place.left, at.y - child->place.top};
        if (inside.x >= 0 && inside.y >= 0 && inside.x < width_of(child) && inside.y < height_of(child)) {
            LPARAM spot = MAKELPARAM(screen.x, screen.y);
            Window *deeper = hit_inside(child, inside, screen);
            if (deeper) return deeper;
            if ((LONG)SendMessageA(handle_of(child), WM_NCHITTEST, 0, spot) == HTTRANSPARENT) continue;
            if (!kit_is_clear_at(child, inside.x, inside.y)) return child;
            if (!clear) clear = child;
        }
    }
    return clear;
}
static Window *hit(Window *window, POINT at, POINT screen)
{
    Window *found = hit_inside(window, at, screen);
    return found ? found : window;
}

HWND WINAPI WindowFromPoint(POINT at)
{
    Window *order[WINDOWS];
    for (int i = kit_in_order(order) - 1; i >= 0; --i) {
        Window *popup = order[i];
        if (popup->used && popup->visible && !is_child(popup) && popup != kit_main_window() && !kit_window_is_behind(popup) && PtInRect(&popup->place, at))
            return handle_of(hit(popup, (POINT){at.x - popup->place.left, at.y - popup->place.top}, at));
    }
    Window *main = kit_main_window();
    return main && PtInRect(&main->place, at) ? handle_of(hit(main, at, at)) : NULL;
}

static bool enabled(const Window *window)
{
    while (window) {
        if (window->style & WS_DISABLED) return false;
        window = is_child(window) ? window_of(window->parent) : NULL;
    }
    return true;
}

WPARAM kit_held_keys(void)
{
    return (kit_key_held(VK_LBUTTON) ? MK_LBUTTON : 0) | (kit_key_held(VK_RBUTTON) ? MK_RBUTTON : 0) |
           (kit_key_held(VK_MBUTTON) ? MK_MBUTTON : 0) | (kit_key_held(VK_XBUTTON1) ? MK_XBUTTON1 : 0) |
           (kit_key_held(VK_XBUTTON2) ? MK_XBUTTON2 : 0) | (kit_key_held(VK_SHIFT) ? MK_SHIFT : 0) |
           (kit_key_held(VK_CONTROL) ? MK_CONTROL : 0);
}

/* The bar takes what happens on it. An open menu has captured the mouse. */
static bool menu_takes(UINT message)
{
    if (!kit_menu_height() || window_of(capture) || WindowFromPoint(cursor)) return false;
    if (message == WM_LBUTTONDBLCLK) message = WM_LBUTTONDOWN;
    return kit_menu_mouse(message, cursor.x, cursor.y + kit_menu_height());
}

/* `extra` is the number of an X button, and 0 for all else. */
static void mouse_message(UINT message, WORD extra)
{
    if (kit_raw_replaces(false) || menu_takes(message)) return;
    HWND hwnd = window_of(capture) ? capture : WindowFromPoint(cursor);
    Window *window = window_of(hwnd);
    if (message == WM_MOUSEMOVE) kit_mouse_over(hwnd);
    if (!window || !enabled(window)) return;
    if (!window_of(capture)) SendMessageA(hwnd, WM_SETCURSOR, (WPARAM)hwnd, MAKELPARAM(HTCLIENT, message)); /* it may change the shape */
    if (window_of(hwnd) != window) return;
    POINT origin = kit_origin(window);
    PostMessageA(hwnd, message, kit_held_keys() | (WPARAM)extra << 16, MAKELPARAM(cursor.x - origin.x, cursor.y - origin.y));
}

void kit_mouse_move(POINT at)
{
    last_pump = kit_ticks();
    if (kit_device_input && at.x != cursor.x) kit_device_input(0, 0, at.x - cursor.x);
    if (kit_device_input && at.y != cursor.y) kit_device_input(0, 4, at.y - cursor.y);
    kit_raw_mouse(0, 0, at.x - cursor.x, at.y - cursor.y);
    cursor = at;
    mouse_message(WM_MOUSEMOVE, 0);
}

/* Who holds the mouse, so that SDL tells of its movement and not of a place that ends at the edge of the screen. */
static bool exclusive;  /* DirectInput: the cursor stays where it is */
static bool raw_held;   /* a program that reads raw movement and shows no cursor, which still has a place */
static bool clipped;
static RECT clip;

static bool cursor_shows(void) { return cursor_count >= 0 && shape; }
bool kit_cursor_shows(void) { return cursor_shows(); }

/* Puts the Mac's pointer where the program's cursor is. */
static void place_pointer(void)
{
    float across = (float)cursor.x, down = (float)(cursor.y + kit_menu_height());
    if (kit_display_is_open()) {
        SDL_FRect area = kit_display_area();
        float density = SDL_GetWindowPixelDensity(kit_shown());
        across = (area.x + across * area.w / (float)GetSystemMetrics(SM_CXSCREEN)) / density;
        down = (area.y + down * area.h / (float)GetSystemMetrics(SM_CYSCREEN)) / density;
    } else if (kit_settings_fitted()) { /* the other way round of kit_display_point */
        const Window *window = kit_main_window();
        int wide = max(width_of(window), 1), high = max(height_of(window) + kit_menu_height(), 1);
        SDL_FRect area = kit_settings_area(wide, high, false);
        across = area.x + across * area.w / (float)wide, down = area.y + down * area.h / (float)high;
    }
    SDL_WarpMouseInWindow(kit_shown(), across, down);
}

void kit_mouse_hold(void)
{
    SDL_Window *window = kit_shown();
    if (!window) return;
    bool grab = clipped || kit_raw_keeps_clicks();
    if (grab != SDL_GetWindowMouseGrab(window)) SDL_SetWindowMouseGrab(window, grab);
    if (kit_scripted()) return;
    bool held = raw_held;
    raw_held = !exclusive && kit_raw_reads_mouse() && !cursor_shows();
    if ((exclusive || raw_held) != SDL_GetWindowRelativeMouseMode(window)) SDL_SetWindowRelativeMouseMode(window, exclusive || raw_held);
    kit_counts_follow(exclusive || raw_held);
    if (held && !raw_held && !exclusive && app_active) place_pointer();
}

/* The cursor of a program that holds the mouse through raw input moves as Windows would move it. */
static void move_cursor(float across, float down)
{
    static float x, y;
    const Window *main = kit_main_window();
    if (!main) return;
    float scale = kit_display_scale();
    x += across * scale, y += down * scale;
    POINT at = {cursor.x + (int)x, cursor.y + (int)y};
    x -= (float)(int)x, y -= (float)(int)y;
    RECT all = {0, 0, width_of(main), height_of(main)}, room = all;
    if (kit_display_is_open()) all = (RECT){0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (!clipped || !IntersectRect(&room, &all, &clip)) room = all;
    at.x = max(min(at.x, room.right - 1), room.left), at.y = max(min(at.y, room.bottom - 1), room.top);
    if (at.x == cursor.x && at.y == cursor.y) return;
    cursor = at;
    mouse_message(WM_MOUSEMOVE, 0);
}

void kit_mouse_relative(float across, float down, float mouse_across, float mouse_down)
{
    static float x, y;
    x += mouse_across, y += mouse_down;
    int whole_x = (int)x, whole_y = (int)y;
    x -= (float)whole_x, y -= (float)whole_y;
    last_pump = kit_ticks();
    if (kit_device_input && whole_x) kit_device_input(0, 0, whole_x);
    if (kit_device_input && whole_y) kit_device_input(0, 4, whole_y);
    kit_raw_mouse(0, 0, whole_x, whole_y);
    if (raw_held) move_cursor(across, down);
}

void kit_mouse_exclusive(bool on)
{
    exclusive = on;
    kit_mouse_hold();
}

void kit_mouse_button(UINT button, bool down)
{
    static const UINT messages[5] = {WM_LBUTTONDOWN, WM_RBUTTONDOWN, WM_MBUTTONDOWN, WM_XBUTTONDOWN, WM_XBUTTONDOWN};
    static const int codes[5] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    static struct { Uint64 time; UINT button; POINT at; HWND hwnd; } last;
    last_pump = kit_ticks();
    if (down) kit_box_after_input();
    if (kit_device_input && button < 8) kit_device_input(0, 12 + (int)button, down ? 0x80 : 0);
    if (button > 4) return;
    kit_raw_mouse((UINT)(down ? RI_MOUSE_LEFT_BUTTON_DOWN : RI_MOUSE_LEFT_BUTTON_UP) << 2 * button, 0, 0, 0);
    WORD extra = button == 3 ? XBUTTON1 : button == 4 ? XBUTTON2 : 0;
    hold(codes[button], down);
    if (!down) {
        mouse_message(messages[button] + 1, extra);
        return;
    }
    HWND hwnd = window_of(capture) ? capture : WindowFromPoint(cursor);
    Window *window = window_of(hwnd);
    bool again = last.time && last.button == button && last.hwnd == hwnd && last_pump - last.time <= GetDoubleClickTime() &&
                 abs(last.at.x - cursor.x) <= 2 && abs(last.at.y - cursor.y) <= 2;
    bool twice = again && window && window->class->style & CS_DBLCLKS;
    last.time = twice ? 0 : last_pump, last.button = button, last.at = cursor, last.hwnd = hwnd;
    mouse_message(messages[button] + (twice ? 2 : 0), extra);
}

/* A Windows wheel turns in whole notches of 120, and the window with the keyboard hears of it. */
static void wheel_message(UINT message, int notches)
{
    if (kit_raw_replaces(false)) return;
    for (int i = 0; i < abs(notches); ++i)
        PostMessageA(keyboard_target(), message, kit_held_keys() | (WPARAM)(WORD)(SHORT)(notches > 0 ? 120 : -120) << 16, MAKELPARAM(cursor.x, cursor.y));
}

void kit_mouse_wheel(int notches)
{
    if (kit_device_input && notches) kit_device_input(0, 8, notches * 120);
    if (notches) kit_raw_mouse(RI_MOUSE_WHEEL, notches * WHEEL_DELTA, 0, 0);
    wheel_message(WM_MOUSEWHEEL, notches);
}

void kit_mouse_wheel_across(int notches)
{
    if (notches) kit_raw_mouse(RI_MOUSE_HWHEEL, notches * WHEEL_DELTA, 0, 0);
    wheel_message(WM_MOUSEHWHEEL, notches);
}

BOOL WINAPI GetCursorPos(LPPOINT point)
{
    if (!point) return FALSE;
    refresh(100);
    *point = cursor;
    return TRUE;
}

BOOL WINAPI SetCursorPos(int x, int y)
{
    if (!kit_shown()) return cursor = (POINT){x, y}, FALSE;
    /* The Mac's pointer sits between whole points. Moving it to where it already is would lose the part
     * between, and a slow hand would never get anywhere. */
    if (cursor.x == x && cursor.y == y) return TRUE;
    cursor = (POINT){x, y};
    if (!raw_held) place_pointer();
    return TRUE;
}

BOOL WINAPI ClipCursor(const RECT *rect)
{
    clipped = rect != NULL;
    if (rect) clip = *rect;
    kit_mouse_hold();
    return TRUE;
}

static void update_cursor(void)
{
    if (cursor_shows()) SDL_ShowCursor();
    else SDL_HideCursor();
    kit_mouse_hold();
}

int WINAPI ShowCursor(BOOL show)
{
    cursor_count += show ? 1 : -1;
    update_cursor();
    return cursor_count;
}

HCURSOR WINAPI SetCursor(HCURSOR cursor_)
{
    HCURSOR before = shape;
    shape = cursor_;
    if (shape && shape != before) kit_show_cursor_shape(shape);
    update_cursor();
    return before;
}

HCURSOR WINAPI GetCursor(void) { return shape; }
POINT kit_cursor_place(void) { return cursor; }

HWND WINAPI SetCapture(HWND hwnd)
{
    HWND before = capture;
    capture = hwnd;
    SDL_CaptureMouse(hwnd != NULL);
    if (before && before != hwnd) SendMessageA(before, WM_CAPTURECHANGED, 0, (LPARAM)hwnd);
    return before;
}

BOOL WINAPI ReleaseCapture(void) { SetCapture(NULL); return TRUE; }
HWND WINAPI GetCapture(void) { return capture; }

/* Focus */

HWND WINAPI GetFocus(void) { return focus; }
bool kit_is_active(void) { return app_active; }

HWND WINAPI SetFocus(HWND hwnd)
{
    HWND before = focus;
    if (hwnd && (!window_of(hwnd) || !enabled(window_of(hwnd)))) return NULL;
    if (hwnd == before) return before;
    focus = hwnd;
    if (window_of(before)) SendMessageA(before, WM_KILLFOCUS, (WPARAM)hwnd, 0);
    if (hwnd && focus == hwnd) SendMessageA(hwnd, WM_SETFOCUS, (WPARAM)before, 0);
    return before;
}

/* All of the program's windows hear that it comes to the front or leaves it. */
static void tell_all(bool active)
{
    HWND main = handle_of(kit_main_window());
    SendMessageA(main, WM_ACTIVATEAPP, active, 0);
    for (int i = 0; i < WINDOWS; ++i) {
        const Window *window = &kit_windows[i];
        if (window->used && !is_child(window) && handle_of(window) != main) SendMessageA(handle_of(window), WM_ACTIVATEAPP, active, 0);
    }
}

void kit_role_moved(HWND before)
{
    if (!app_active || !kit_main_window()) return;
    HWND now = handle_of(kit_main_window());
    SendMessageA(before, WM_ACTIVATE, WA_INACTIVE, (LPARAM)now);
    SendMessageA(now, WM_ACTIVATE, WA_ACTIVE, (LPARAM)before);
    if (!focus || focus == before) SetFocus(now);
}

void kit_activate(bool active)
{
    Window *main = kit_main_window();
    if (!main || app_active == active) return;
    app_active = active;
    HWND hwnd = handle_of(main);
    kit_mouse_hold(); /* the window may be a new one */
    if (active) tell_all(active);
    SendMessageA(hwnd, WM_ACTIVATE, active ? WA_ACTIVE : WA_INACTIVE, 0);
    if (!active) tell_all(active);
    if (active) {
        if (!focus) SetFocus(GetActiveWindow());
        return;
    }
    kit_menu_close();
    SetFocus(NULL);
    /* Windows sends no key releases to a program in the background, but the keys do go up. */
    for (int i = 0; i < 256; ++i) keys[i] &= 1, tapped[i] = 0;
}

/* A window that the program shows beside its main one is the active one and has the keyboard until it goes: a program's own
 * dialogs. Those of kit_dialog_proc see to that themselves. */
static HWND front;

static bool lies_in(HWND inner, HWND outer)
{
    for (const Window *window = window_of(inner); window; window = is_child(window) ? window_of(window->parent) : NULL) {
        if (handle_of(window) == outer) return true;
    }
    return false;
}

void kit_window_shown(const Window *window)
{
    HWND hwnd = handle_of(window), before = window_of(front) ? front : kit_main_window() ? handle_of(kit_main_window()) : NULL;
    if (!app_active || !before || before == hwnd || is_child(window) || window->empty || window->ex_style & WS_EX_NOACTIVATE || window->proc == kit_dialog_proc) return;
    BringWindowToTop(hwnd);
    front = hwnd;
    SendMessageA(before, WM_ACTIVATE, WA_INACTIVE, (LPARAM)hwnd);
    SendMessageA(hwnd, WM_ACTIVATE, WA_ACTIVE, (LPARAM)before);
    if (front == hwnd && !lies_in(focus, hwnd)) SetFocus(hwnd);
}

void kit_window_gone(HWND hwnd)
{
    if (!hwnd || hwnd != front) return;
    front = NULL;
    HWND now = GetActiveWindow();
    if (!app_active || !now) return;
    const Window *main = kit_main_window();
    if (now != handle_of(main) && window_of(now)->proc != kit_dialog_proc) front = now;
    SendMessageA(now, WM_ACTIVATE, WA_ACTIVE, (LPARAM)hwnd);
    if (!window_of(focus) || lies_in(focus, hwnd)) SetFocus(now);
}

void kit_forget_window(HWND hwnd)
{
    if (focus == hwnd) focus = NULL;
    if (capture == hwnd) capture = NULL;
    kit_raw_forget(hwnd);
    if (!kit_main_window() || hwnd == handle_of(kit_main_window())) app_active = false;
    kit_window_gone(hwnd);
}

/* DestroyWindow does not send WM_ACTIVATE on Windows, only WM_KILLFOCUS before WM_DESTROY. */
void kit_destroying_window(HWND hwnd)
{
    Window *main = kit_main_window();
    if (!main || hwnd != handle_of(main)) return;
    app_active = false;
    kit_menu_close();
    if (focus == hwnd) SetFocus(NULL);
    for (int i = 0; i < 256; ++i) keys[i] &= 1, tapped[i] = 0;
}
