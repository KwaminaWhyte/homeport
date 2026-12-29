/* What the files of the window layer share. */
#ifndef KIT_WINDOW_H
#define KIT_WINDOW_H

#include "kit.h"

#include <SDL3/SDL.h>

enum { WINDOWS = 256, FRAME = 3, CAPTION = 18 };

/* Screen coordinates are the main window's client coordinates: the SDL window is this program's whole screen. */
typedef struct Window {
    bool used, visible, erase, invalid;
    const WNDCLASSA *class;
    HWND parent; /* or the owner, when this is not a child */
    RECT place;  /* client area, in the parent's client area; in screen coordinates when this is not a child */
    RECT update;
    HDC dc;
    HBITMAP bitmap;
    HFONT font;
    HDC frame_dc; /* a dialog's border and title bar */
    HBITMAP frame;
    WNDPROC proc;
    DWORD style, ex_style;
    LONG_PTR id, user;
    char *text;
    BYTE *extra; /* cbWndExtra bytes */
    void *data;  /* what a standard control keeps */
    DWORD thread; /* the program thread that created the window */
} Window;

extern Window kit_windows[WINDOWS];

static inline Window *window_of(HWND hwnd)
{
    uintptr_t index = (uintptr_t)hwnd - 0x1000;
    return index < WINDOWS && kit_windows[index].used ? &kit_windows[index] : NULL;
}
static inline HWND handle_of(const Window *window) { return (HWND)(uintptr_t)(0x1000 + (window - kit_windows)); }
static inline int width_of(const Window *window) { return window->place.right - window->place.left; }
static inline int height_of(const Window *window) { return window->place.bottom - window->place.top; }
static inline bool is_child(const Window *window) { return (window->style & WS_CHILD) != 0; }
static inline bool has_caption(DWORD style) { return (style & WS_CAPTION) == WS_CAPTION; }

/* window.c */
Window *kit_main_window(void); /* the one the SDL window shows, or NULL */
SDL_Window *kit_shown(void);
void kit_present(void);
void kit_window_changed(void);
void kit_place(Window *window, int x, int y, int width, int height);
bool kit_scripted(void);
void kit_share_shown(bool direct); /* Direct3D has shown a picture, or DirectDraw has changed its own */

void kit_show_menu(HMENU menu);          /* the bar takes its room from the main window's client area */
void kit_run_while(const bool *going);
bool kit_posted_message(MSG *message, UINT kind, bool remove); /* the first of a kind in this thread's queue, without looking for new input */

/* menu.c: the main window's menu bar, above its client area and so above the screen's top. */
void kit_menu_attach(HMENU menu);
int kit_menu_height(void); /* 0 when no bar shows */
bool kit_menu_is_open(void);
void kit_menu_draw(SDL_Surface *picture);
bool kit_menu_mouse(UINT message, int x, int y); /* a point of the whole picture; true when the menu took it */
bool kit_menu_close(void);

/* shapes.c: the window layer's own objects, outside the program's share of 10,000. */
HDC kit_own_dc(void);
HBITMAP kit_own_bitmap(int width, int height);
HFONT kit_own_font(const LOGFONTA *log);
void kit_fill(HDC dc, int left, int top, int right, int bottom, COLORREF color);

/* window_info.c */
POINT kit_origin(const Window *window);
LRESULT kit_default(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
void kit_draw_frame(Window *window);

/* display.c */
bool kit_display_is_open(void);
SDL_Surface *kit_display_picture(void);
SDL_FRect kit_display_area(void); /* where the picture goes in the SDL window, in its pixels */
POINT kit_display_point(float x, float y);
float kit_display_scale(void); /* the program's pixels in one point of the SDL window */

/* input.c */
void kit_key(WPARAM code, bool down, bool repeat);
void kit_key_at(WPARAM code, BYTE scan, bool down, bool repeat); /* for a key that shares its code: scan is its DIK_ code */
void kit_text(const char *text);
void kit_mouse_move(POINT at);
/* As the Mac moves its pointer, which the cursor follows, and as the mouse itself went, which DirectInput and raw input tell. */
void kit_mouse_relative(float across, float down, float mouse_across, float mouse_down);
void kit_mouse_button(UINT button, bool down);
WPARAM kit_held_keys(void); /* MK_LBUTTON and the others */
void kit_mouse_wheel(int notches);
void kit_mouse_wheel_across(int notches); /* to the right, or to the left below 0 */
void kit_mouse_hold(void); /* after a change in what a program does with the mouse */
void kit_activate(bool active);
bool kit_is_active(void);
bool kit_key_held(int code);
void kit_forget_window(HWND hwnd);
void kit_destroying_window(HWND hwnd);

/* mouse_leave.c: the mouse is over this window now, or over none */
void kit_mouse_over(HWND hwnd);

/* controls.c, listbox.c */
void kit_register_controls(void);
void kit_control_text(HDC dc, const Window *window, RECT rect, UINT format);
void kit_control_notify(const Window *window, UINT code);
HBRUSH kit_control_colors(const Window *window, HDC dc, UINT message);
RECT kit_control_hole(const Window *window); /* the part of its picture that a control leaves alone */
void kit_sunken(HDC dc, RECT rect);
LRESULT CALLBACK kit_edit_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_list_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_combo_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

/* listview.c */
LRESULT CALLBACK kit_list_view_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

/* wide.c: a copy to give back to kit_narrow_free; NULL and resource numbers stay what they are. */
char *kit_narrow(const WCHAR *text, int count);
void kit_narrow_free(char *text);
int kit_wide_copy(const char *text, WCHAR *out, int size); /* cut to fit; the length without the final zero */

/* dialog.c */
LRESULT CALLBACK kit_dialog_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
bool kit_dialog_prepare(Window *window);
SIZE kit_page_shape(HINSTANCE instance, LPCSTR resource, const void *memory, char *title, size_t room); /* in the units of a sheet, whatever font the page has */
HWND kit_make_page(HINSTANCE instance, LPCSTR resource, const void *memory, HWND sheet, POINT at, DLGPROC proc, LPARAM parameter);
/* tabs.c, trackbar.c */
LRESULT CALLBACK kit_tabs_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
RECT kit_tabs_hole(const Window *window);
LRESULT CALLBACK kit_trackbar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
/* message_box.c */
void kit_script_answer(const char *button);

#endif
