/* What the files of the window layer share. */
#ifndef KIT_WINDOW_H
#define KIT_WINDOW_H

#include "kit.h"

#include <SDL3/SDL.h>

enum { WINDOWS = 256, FRAME = 3, CAPTION = 19 };

/* What a scroll bar knows: the window's own two, and that of a scroll bar control. */
typedef struct ScrollState { int least, most, page, position, track; UINT disabled; bool shown; } ScrollState;

/* Screen coordinates are the main window's client coordinates: the SDL window is this program's whole screen. */
typedef struct Window {
    bool used, visible, erase, invalid;
    bool asked; /* RDW_INTERNALPAINT: to paint once, whether or not a place needs it */
    const WNDCLASSA *class;
    HWND parent; /* or the owner, when this is not a child */
    RECT place;  /* client area, in the parent's client area; in screen coordinates when this is not a child */
    RECT update;
    HDC dc;
    HBITMAP bitmap;
    HFONT font;
    HDC frame_dc; /* a dialog's border and title bar */
    int edge;     /* how wide that border is */
    HBITMAP frame;
    WNDPROC proc;
    DWORD style, ex_style;
    LONG_PTR id, user;
    char *text;
    BYTE *extra; /* cbWndExtra bytes */
    void *data;  /* what a standard control keeps */
    DWORD thread; /* the program thread that created the window */
    int level;    /* a window with a higher one covers its neighbours */
    bool placed;  /* the program has said where it stands among them */
    bool empty;   /* made with hardly any size, to be there for its messages */
    bool zoomed;  /* maximised, with the place from before in `normal` */
    bool small;   /* minimised */
    RECT normal;
    HRGN shape;   /* SetWindowRgn */
    HMENU system; /* once the program has asked for it */
    ScrollState bars[3]; /* SB_HORZ, SB_VERT, SB_CTL */
    int pixel_format; /* for OpenGL, 0 until it is set */
    short input_context; /* ime.c */
} Window;

extern Window kit_windows[WINDOWS];

static inline Window *window_of(HWND hwnd)
{
    uintptr_t index = (uintptr_t)hwnd - 0x1000;
    return index < WINDOWS && kit_windows[index].used ? &kit_windows[index] : NULL;
}
static inline HWND handle_of(const Window *window) { return (HWND)(uintptr_t)(0x1000 + (window - kit_windows)); }
static inline int edge_of(const Window *window) { return window->frame ? window->edge : 0; }
static inline int width_of(const Window *window) { return window->place.right - window->place.left; }
static inline int height_of(const Window *window) { return window->place.bottom - window->place.top; }
static inline bool is_child(const Window *window) { return (window->style & WS_CHILD) != 0; }
static inline bool has_caption(DWORD style) { return (style & WS_CAPTION) == WS_CAPTION; }

/* window.c */
/* A window that games draw in becomes the main one when that is hidden, as a console or a launcher is once the game starts. */
void kit_take_over(HWND hwnd);
void kit_show_as_main(Window *next);
void kit_give_screen(HWND hwnd);
SDL_Window *kit_drawn_on(HWND hwnd); /* the SDL window for a program's window that Direct3D draws on, or NULL */
bool kit_window_is_behind(const Window *window);
Window *kit_main_window(void); /* the one the SDL window shows, or NULL */
SDL_Window *kit_shown(void);
void kit_make_small(Window *window, bool small);
void kit_present(void);
void kit_window_changed(void);
void kit_place(Window *window, int x, int y, int width, int height);
bool kit_scripted(void);
void kit_save_picture(const char *file); /* of the window as it is now */
Uint64 kit_script_next(void); /* when the next test step is due, or UINT64_MAX */
void kit_script_run(void);
void kit_shoot(const char *file);
void kit_share_shown(bool direct); /* Direct3D has shown a picture, or DirectDraw has changed its own */

void kit_show_menu(HMENU menu);          /* the bar takes its room from the main window's client area */
void kit_run_while(const bool *going);
bool kit_posted_message(MSG *message, UINT kind, bool remove); /* the first of a kind in this thread's queue, without looking for new input */

/* queue.c: posted messages, one queue for each thread */
bool kit_queue_post(DWORD thread, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam); /* false with a last error: 10,000 wait already */
bool kit_queue_take(MSG *message, HWND hwnd, UINT first, UINT last, bool remove); /* the first of this thread's that is wanted */
void kit_queue_forget_window(HWND hwnd);
void kit_queue_forget_thread(DWORD thread);
bool kit_message_wanted(const MSG *message, HWND hwnd, UINT first, UINT last); /* window.c: whether GetMessage with these would give it */

/* classes.c */
const WNDCLASSA *kit_find_class(LPCSTR name); /* or an atom */
ATOM kit_class_atom(const WNDCLASSA *class);

/* leave.c: the player quits, and a program that goes on without a window after that */
void kit_leave(HWND hwnd);
void kit_leave_step(bool window);
void kit_leave_hidden(HWND hwnd); /* --quit: a program that stays is ended after a while */

/* keys.c */
void kit_change_key(SDL_Keycode key, bool down, bool repeat);
int kit_button_named(const char *name);

/* window_tree.c */
int kit_in_order(Window **list); /* the windows there are, the lowest first */
void kit_put_on_top(Window *window);
void kit_put_after(Window *window, HWND after); /* below that one, or HWND_TOP and the others */
void kit_note_message(const MSG *message);      /* for GetMessagePos and GetMessageTime */

/* control_picture.c */
bool kit_may_be_clear(const Window *window); /* what the program has not drawn on shows the windows below */
void kit_make_clear(HBITMAP bitmap);
bool kit_is_clear(uint32_t pixel);
bool kit_is_clear_at(const Window *window, int x, int y);

/* props.c */
void kit_forget_props(HWND hwnd);

/* marks.c: what shows above the windows without being part of their pictures */
void kit_draw_marks(SDL_Surface *picture, int top);
void kit_show_drag(const uint32_t *pixels, int width, int height, POINT at); /* a point of the screen; no pixels end it */

/* menu.c: the main window's menu bar, above its client area and so above the screen's top. */
void kit_menu_attach(HMENU menu);
int kit_menu_height(void); /* 0 when no bar shows */
void kit_menu_draw(SDL_Surface *picture);
bool kit_menu_mouse(UINT message, int x, int y); /* a point of the whole picture; true when the menu took it */
bool kit_menu_close(void); /* popup_menu.c, as are the next two; false when none was open */
bool kit_menu_key(HWND hwnd, WPARAM letter); /* Alt with a letter, or 0 for Alt alone; false when the window shows no bar, or none has that letter */

/* shapes.c: the window layer's own objects, outside the program's share of 10,000. */
HDC kit_own_dc(void);
HBITMAP kit_own_bitmap(int width, int height);
HFONT kit_own_font(const LOGFONTA *log);
void kit_fill(HDC dc, int left, int top, int right, int bottom, COLORREF color);

extern void (*kit_late_pictures)(void); /* set by OpenGL: shows a picture that has waited long enough */

/* window_info.c */
POINT kit_origin(const Window *window);
LRESULT kit_default(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
void kit_draw_frame(Window *window);

/* display.c */
bool kit_display_is_open(void);
SDL_Surface *kit_display_picture(void);
void kit_display_windows(uint32_t *pixels, int stride); /* for kit_display_open: the screen shows the program's windows */
bool kit_display_shows_windows(void);
extern DWORD kit_display_depth; /* the bits of a point that ChangeDisplaySettings was asked for, or 0 */
enum { SMALLEST = 200 }; /* the Mac's window is never smaller, and the program's grows with it */
bool kit_can_grow(int width, int height); /* whether the Mac or a person may give the main window this size */
void kit_test_size(int width, int height); /* --size: as a person pulls at the window */
bool kit_display_take(Window *window, int width, int height); /* the main window is new: a screen opened before it gives it its size */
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
void kit_role_moved(HWND before); /* another window is the main one now */
void kit_window_shown(const Window *window); /* the program shows one beside its main one */
void kit_window_gone(HWND hwnd);
POINT kit_cursor_place(void);
bool kit_cursor_shows(void);
bool kit_key_held(int code);
void kit_forget_window(HWND hwnd);
void kit_destroying_window(HWND hwnd);

/* mouse_leave.c: the mouse is over this window now, or over none */
void kit_mouse_over(HWND hwnd);

/* controls.c, edit.c, listbox.c, combo.c */
void kit_register_controls(void);
void kit_draw_centered(HDC dc, RECT all, HANDLE picture, bool icon);
bool kit_static_picture(Window *window, UINT message, WPARAM wparam, LPARAM lparam, LRESULT *result); /* true: it is answered */
bool kit_static_is_empty(const Window *window);
void kit_draw_static_picture(const Window *window, HDC dc); /* and what the program draws itself */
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
/* scroll.c, tabs.c, trackbar.c */
LRESULT CALLBACK kit_scroll_bar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_tabs_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
RECT kit_tabs_hole(const Window *window);
LRESULT CALLBACK kit_trackbar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
/* tool_tip.c */
LRESULT CALLBACK kit_tool_tip_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
void kit_tips_mouse(HWND over); /* the mouse has moved, over this window or over none */
/* progress.c, tree_view.c, rich_edit.c: the last three are of version 1, and of later ones for narrow and for wide programs */
LRESULT CALLBACK kit_progress_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_tree_view_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_rich_edit_10(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_rich_edit_20a(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_rich_edit_20w(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
/* status_bar.c, tool_bar.c, up_down.c */
LRESULT CALLBACK kit_status_bar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_tool_bar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK kit_up_down_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
void kit_bar_place(HWND hwnd, int tall, bool below); /* along the edge of its parent, by its CCS_ styles */
bool kit_up_down_key(HWND field, WPARAM code); /* an arrow key in the field beside one; true: it has moved the number */
/* message_box.c */
void kit_script_answer(const char *answer); /* <title>=<button> */
const char *kit_answer_for(const char *caption);
bool kit_is_hidden(void); /* nobody is there to look at a window of the Mac's own */
void kit_box_after_input(void); /* a key or button came: whoever runs the program is past its start */
bool kit_ask(const char *text); /* yes or no; a hidden run says no unless --answer does */
void kit_say(const char *text);

/* choose_file.c: the Mac's own window for a folder; `out` gets the name as the program writes names */
bool kit_choose_folder(HWND owner, const char *title, const char *start, char *out, size_t size);
extern DWORD kit_dialog_error; /* for CommDlgExtendedError */

void kit_show_title(const char *text); /* of the SDL window */

#endif
