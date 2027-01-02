/* USER32 windows over SDL3: one top-level window with child windows inside it. Each window keeps
 * its picture in a bitmap behind its own DC, and the top-level SDL window shows them together. */
#include "hooks.h"
#include "mouse_counts.h"
#include "raw_input.h"
#include "window.h"
#include "direct_windows.h"
#include "screen.h"
#include "settings.h"
#include "pace.h"
#include "quiet.h"
#include "clipboard.h"
#include "clock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { TIMERS = 64, TITLE_BAR = 28 /* the Mac's own */, TINY = 8, FRAME_MS = 16 };

typedef struct Timer { HWND hwnd; UINT_PTR id; Uint64 due, period; TIMERPROC proc; DWORD thread; } Timer;

Window kit_windows[WINDOWS];
static Window *const windows = kit_windows;
static Window *main_window;
static Timer timers[TIMERS];
static bool quitting, changed;
static DWORD quitting_thread;
static int quit_code;

int (*kit_cbt_hook)(HWND hwnd, const CREATESTRUCTA *create);
static SDL_Window *shown;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static int texture_width, texture_height;
static Uint64 presented;
void (*kit_take_picture)(const char *file);
void *(*kit_take_memory)(size_t size);
void (*kit_give_memory)(void *memory, size_t size);
bool kit_picture_waiting;
static bool direct_drawing; /* Direct3D or DirectDraw draws on the SDL window itself */
static struct {
    void (*show)(SDL_Renderer *renderer, KitView view); /* NULL: nobody shares */
    void (*dialogs)(SDL_Renderer *renderer, KitView view); /* for a picture that is never drawn from here, only what lies above it */
    int devices;
    bool covered;      /* Direct3D's picture is the one that shows */
    bool over;         /* with a dialog above it */
    const char *asked; /* the --shot file that waits for its next one */
} shared;
Uint64 (*kit_film_step)(void);
bool (*kit_film_shot)(const char *file);
Uint64 (*kit_joystick_step)(void);
void (*kit_let_go_of_wheels)(void);
void (*kit_late_pictures)(void);
bool kit_draws_directly(void) { return direct_drawing; }
HWND kit_first_window(void) { return main_window ? handle_of(main_window) : NULL; }

Window *kit_main_window(void) { return main_window; }
SDL_Window *kit_shown(void) { return shown; }
void kit_window_changed(void) { changed = true; }

static LRESULT send(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    return window ? window->proc(hwnd, message, wparam, lparam) : 0;
}

LRESULT WINAPI SendMessageA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return send(hwnd, message, wparam, lparam); }

BOOL WINAPI PostMessageA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (hwnd) {
        Window *window = window_of(hwnd);
        return window ? kit_queue_post(window->thread, hwnd, message, wparam, lparam) : FALSE;
    }
    return kit_queue_post(GetCurrentThreadId(), NULL, message, wparam, lparam);
}
BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam)
{
    return kit_queue_post(thread, NULL, message, wparam, lparam);
}
BOOL WINAPI PostThreadMessageA(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!thread) return SetLastError(ERROR_INVALID_THREAD_ID), FALSE;
    return kit_post_thread_message(thread, message, wparam, lparam);
}

void WINAPI PostQuitMessage(int code) { quitting = true, quitting_thread = GetCurrentThreadId(), quit_code = code; }

/* Pictures */

static bool resize_picture(Window *window)
{
    int width = max(width_of(window), 1), height = max(height_of(window), 1);
    HBITMAP bitmap = kit_own_bitmap(width, height);
    if (!bitmap) return false;
    if (!window->dc && !(window->dc = kit_own_dc())) return false;
    HBITMAP old = SelectObject(window->dc, bitmap);
    RECT all = {0, 0, width, height};
    kit_erase(window->dc, &all, window->class->hbrBackground);
    if (kit_may_be_clear(window)) kit_make_clear(bitmap);
    if (window->bitmap) DeleteObject(window->bitmap);
    window->bitmap = bitmap;
    (void)old;
    return true;
}

void kit_dc_changed(HDC dc)
{
    for (int i = 0; i < WINDOWS; ++i) changed |= windows[i].used && windows[i].dc == dc;
}

/* Anything drawn on a window's DC shows, in or out of WM_PAINT. */
static bool picture_changed(void)
{
    for (int i = 0; i < WINDOWS; ++i) changed |= windows[i].used && gdi_take_drawn(windows[i].bitmap);
    return changed;
}

static void copy_row(uint32_t *out, const uint32_t *in, int from, int to, bool clear)
{
    if (!clear && to > from) memcpy(out + from, in + from, (size_t)(to - from) * sizeof *in);
    for (int x = from; clear && x < to; ++x) if (!kit_is_clear(in[x])) out[x] = in[x];
}

/* Only what lies inside the limit shows, and what lies inside the hole stays as it was. */
static void copy_around(SDL_Surface *picture, const Window *window, HBITMAP bitmap, int left, int above, RECT hole, RECT limit)
{
    uint32_t *pixels;
    int width, height, stride;
    if (!kit_bitmap_pixels(bitmap, &pixels, &width, &height, &stride)) return;
    const bool clear = window && kit_may_be_clear(window);
    for (int y = max(0, limit.top - above); y < height && y + above < limit.bottom; ++y) {
        uint32_t *out = (uint32_t *)((uint8_t *)picture->pixels + (y + above) * picture->pitch);
        bool beside = y >= hole.top && y < hole.bottom;
        const uint32_t *in = pixels + y * stride;
        int from = max(0, limit.left - left), to = min(width, limit.right - left);
        int stop = beside ? min(to, hole.left) : to, again = beside ? max(from, hole.right) : to;
        for (int x = from; window && window->shape && x < to; ++x) { /* a window that is not a rectangle */
            if (PtInRegion(window->shape, x, y)) out[x + left] = in[x];
        }
        if (window && window->shape) continue;
        copy_row(out + left, in, from, stop, clear);
        copy_row(out + left, in, again, to, clear);
    }
}

static void copy_picture(SDL_Surface *picture, HBITMAP bitmap, int left, int above) 
{
    copy_around(picture, NULL, bitmap, left, above, (RECT){0}, (RECT){0, 0, picture->w, picture->h});
}

/* A child shows only inside its parent. */
static void copy_children(SDL_Surface *picture, const Window *parent, int left, int above, RECT limit)
{
    limit = (RECT){max(limit.left, left), max(limit.top, above), min(limit.right, left + width_of(parent)), min(limit.bottom, above + height_of(parent))};
    Window *order[WINDOWS];
    int count = kit_in_order(order);
    for (int i = 0; i < count; ++i) {
        Window *window = order[i];
        if (!window->visible || !is_child(window) || window->parent != handle_of(parent)) continue;
        copy_around(picture, window, window->bitmap, left + window->place.left, above + window->place.top, kit_control_hole(window), limit);
        copy_children(picture, window, left + window->place.left, above + window->place.top, limit);
    }
}

/* Direct3D 8 and later have the window for themselves. Only dialogs are drawn from here then. */
static bool only_over(void) { return direct_drawing && !shared.show; }

/* Whether what the program draws is shown from here. */
static bool drawing(void)
{
    if (only_over()) return false;
    if (!shared.show || !shown) return renderer != NULL;
    if (shared.covered && shared.devices) return false;
    return renderer || (renderer = SDL_CreateRenderer(shown, NULL));
}

/* Dialogs and other windows of their own, above the main one. */
static bool apart(const Window *window) { return window->visible && !window->empty && !is_child(window) && window != main_window; }
/* A full screen covers every window that is not above the one it belongs to, and a dialog in the place of its owner covers that one. */
bool kit_window_is_behind(const Window *window)
{
    return main_window && window->level < main_window->level && (kit_display_is_open() || main_window->parent == handle_of(window));
}
static void copy_apart(SDL_Surface *picture, const Window *window, int top)
{
    if (window->frame) copy_picture(picture, window->frame, window->place.left - window->edge, top + window->place.top - window->edge - CAPTION);
    copy_around(picture, window, window->bitmap, window->place.left, top + window->place.top, (RECT){0}, (RECT){0, 0, picture->w, picture->h});
    copy_children(picture, window, window->place.left, top + window->place.top, (RECT){0, 0, picture->w, picture->h});
}

static SDL_Surface *compose(void)
{
    uint32_t *pixels;
    int width, height, stride;
    if (!main_window || !kit_bitmap_pixels(main_window->bitmap, &pixels, &width, &height, &stride)) return NULL;
    int top = kit_menu_height();
    SDL_Surface *picture = kit_display_is_open() ? kit_display_picture() : SDL_CreateSurface(width, height + top, SDL_PIXELFORMAT_XRGB8888);
    if (!picture) return NULL;
    if (kit_display_shows_windows()) {
        copy_picture(picture, main_window->bitmap, 0, top);
        copy_children(picture, main_window, 0, top, (RECT){0, 0, picture->w, picture->h});
    }
    Window *order[WINDOWS];
    int count = kit_in_order(order);
    for (int i = 0; i < count; ++i) {
        if (apart(order[i]) && !kit_window_is_behind(order[i])) copy_apart(picture, order[i], top);
    }
    kit_draw_marks(picture, top);
    if (top) kit_menu_draw(picture);
    return picture;
}

/* Only the dialogs, clear all round them, while Direct3D's picture shows below. NULL when there are none. */
static SDL_Surface *compose_over(void)
{
    SDL_Surface *picture = NULL;
    if (!main_window || (only_over() ? !shared.dialogs : !shared.show || !shared.covered || !shared.devices)) return NULL;
    int width = kit_display_is_open() ? GetSystemMetrics(SM_CXSCREEN) : width_of(main_window), top = kit_menu_height();
    int height = kit_display_is_open() ? GetSystemMetrics(SM_CYSCREEN) : height_of(main_window) + top;
    Window *order[WINDOWS];
    int count = kit_in_order(order);
    for (int i = only_over() ? kit_direct_above(order, count) : 0; i < count; ++i) {
        const Window *window = order[i];
        if (!apart(window) || kit_window_is_behind(window) || !(picture || (picture = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888)))) continue;
        copy_apart(picture, window, top);
        int edge = edge_of(window), left = max(window->place.left - edge, 0), right = min(window->place.right + edge, width);
        int from = max(window->place.top + top - edge - (edge ? CAPTION : 0), 0), to = min(window->place.bottom + top + edge, height);
        for (int y = from; y < to; ++y) {
            for (int x = left; x < right; ++x) ((uint32_t *)(void *)((uint8_t *)picture->pixels + y * picture->pitch))[x] |= 0xff000000u;
        }
    }
    return picture;
}

void kit_save_picture(const char *file)
{
    SDL_Surface *picture = compose_over();
    if (!picture) picture = compose();
    if (!picture || !SDL_SavePNG(picture, file)) fprintf(stderr, "no picture: %s\n", SDL_GetError());
    SDL_DestroySurface(picture);
    fprintf(stderr, "%s: window \"%s\"\n", file, shown ? SDL_GetWindowTitle(shown) : "");
}

/* For --shot. */
void kit_shoot(const char *file)
{
    if (kit_film_shot && kit_film_shot(file)) fprintf(stderr, "%s: a film\n", file);
    else if (!drawing() && kit_take_picture && !shared.over) kit_take_picture(shared.asked = file); /* a program with a dialog open may show no other */
    else kit_save_picture(file);
}

static void present_picture(SDL_Surface *picture, bool paced)
{
    bool clear = picture->format == SDL_PIXELFORMAT_ARGB8888;
    if (!texture || texture->format != picture->format || texture_width != picture->w || texture_height != picture->h) {
        if (texture) SDL_DestroyTexture(texture);
        texture = SDL_CreateTexture(renderer, picture->format, SDL_TEXTUREACCESS_STREAMING, picture->w, picture->h);
        texture_width = picture->w, texture_height = picture->h;
    }
    if (texture) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
        SDL_UpdateTexture(texture, NULL, picture->pixels, picture->pitch);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, clear ? 0 : 255);
        SDL_RenderClear(renderer);
        bool fitted = kit_settings_fitted();
        SDL_FRect area = kit_display_is_open() ? kit_display_area() : fitted ? kit_settings_area(picture->w, picture->h, true) : (SDL_FRect){0};
        SDL_SetTextureScaleMode(texture, kit_settings_scale(kit_display_is_open() ? SDL_SCALEMODE_PIXELART : SDL_SCALEMODE_NEAREST));
        SDL_RenderTexture(renderer, texture, NULL, kit_display_is_open() || fitted ? &area : NULL);
        if (paced) kit_pace_frame();
        SDL_RenderPresent(renderer);
    }
    SDL_DestroySurface(picture);
}

static void show_over(void)
{
    SDL_Surface *picture = compose_over();
    if (!picture && !shared.over) return;
    changed = false;
    presented = kit_ticks();
    if (picture && !renderer) renderer = SDL_CreateRenderer(shown, NULL);
    if (!renderer) return SDL_DestroySurface(picture);
    if (picture) present_picture(picture, false);
    shared.over = picture;
    (shared.show ? shared.show : shared.dialogs)(renderer, picture ? KIT_VIEW_CLEAR : KIT_VIEW_AWAY);
    if (shared.over && kit_picture_waiting && shared.asked) kit_picture_waiting = false, kit_save_picture(shared.asked);
}

void kit_present(void)
{
    if (only_over()) return show_over();
    changed = false;
    presented = kit_ticks();
    bool after_direct = shared.show && shared.covered; /* that picture has had its wait */
    if (shared.show && drawing()) {
        shared.covered = shared.over = false;
        shared.show(renderer, KIT_VIEW_WHOLE);
        if (kit_picture_waiting && shared.asked) kit_picture_waiting = false, kit_save_picture(shared.asked);
    }
    SDL_Surface *picture = renderer ? compose() : NULL;
    if (picture) present_picture(picture, !after_direct);
}

/* The window that Direct3D draws on is what the player sees, and not the title picture from before it. */
static void show_direct(void)
{
    Window *next = only_over() && !quitting ? kit_direct_next(main_window) : NULL;
    if (next) kit_show_as_main(next);
}

/* Shows what has changed, if any of it can be seen. */
static void show_changes(void)
{
    if (drawing()) kit_present();
    else show_over();
}

void kit_give_up_drawing(HWND hwnd)
{
    direct_drawing = true, kit_direct_add(hwnd);
    if (kit_menu_height()) {
        kit_menu_attach(NULL);
        const SDL_Point size = kit_screen_shown(main_window->style, width_of(main_window), height_of(main_window));
        SDL_SetWindowSize(shown, size.x, size.y);
    }
    if (renderer && shared.dialogs) shared.dialogs(renderer, KIT_VIEW_AWAY); /* its last picture would stay */
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    texture = NULL, renderer = NULL;
    if (only_over()) shared.over = false, changed = true; /* a dialog that is open is drawn again */
    if (SDL_IsMainThread()) show_direct();
}

/* When the last window that Direct3D drew on has gone, the others are drawn from here again. */
static void direct_window_gone(HWND hwnd)
{
    if (!kit_direct_gone(hwnd)) return;
    direct_drawing = false, changed = true;
    if (shared.show) return;
    shared.over = false;
    if (shown && !renderer) renderer = SDL_CreateRenderer(shown, NULL);
    if (renderer && shared.dialogs) shared.dialogs(renderer, KIT_VIEW_WHOLE); /* it may have been there for dialogs only */
}

void kit_dialogs_over_direct(void (*show)(SDL_Renderer *renderer, KitView view)) { shared.dialogs = show; }

void kit_share_drawing(void (*show)(SDL_Renderer *renderer, KitView view)) { shared.show = show; }

void kit_share_devices(int more)
{
    shared.devices += more;
    if (!shared.devices) shared.covered = false, changed = true;
}

void kit_share_shown(bool direct)
{
    if (!shared.show || shared.covered == direct) return;
    shared.covered = direct;
    if (direct && renderer) shared.show(renderer, KIT_VIEW_AWAY), shared.over = false, changed = true;
}

/* A program that draws on the SDL window itself shows no bar. */
void kit_show_menu(HMENU menu)
{
    if (!renderer || direct_drawing) return;
    kit_menu_attach(menu);
    changed = true;
    int width, height;
    if (kit_display_is_open() || kit_settings_fitted() || !SDL_GetWindowSize(shown, &width, &height)) return;
    kit_place(main_window, 0, 0, width, height - kit_menu_height());
}

HDC WINAPI GetDC(HWND hwnd)
{
    static HDC screen;
    if (!hwnd) return screen ? screen : (screen = kit_own_dc());
    Window *window = window_of(hwnd);
    return window ? window->dc : NULL;
}

/* A window keeps one DC for its whole life, as CS_OWNDC asks. */
int WINAPI ReleaseDC(HWND hwnd, HDC dc) { (void)hwnd, (void)dc; return 1; }

/* Painting */

BOOL WINAPI InvalidateRect(HWND hwnd, const RECT *rect, BOOL erase)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    RECT all = {0, 0, width_of(window), height_of(window)}, part = all;
    if (rect && !IntersectRect(&part, rect, &all)) return TRUE;
    if (window->invalid) UnionRect(&window->update, &window->update, &part);
    else window->update = part;
    window->invalid = true;
    window->erase |= erase != 0;
    return TRUE;
}

BOOL WINAPI UpdateWindow(HWND hwnd)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    if (window->visible && (window->invalid || window->asked)) {
        window->asked = false;
        send(hwnd, WM_PAINT, 0, 0);
        window->invalid = false;
    }
    return TRUE;
}

HDC WINAPI BeginPaint(HWND hwnd, LPPAINTSTRUCT paint)
{
    Window *window = window_of(hwnd);
    if (!window || !paint) return NULL;
    memset(paint, 0, sizeof *paint);
    paint->hdc = window->dc;
    if (window->invalid) paint->rcPaint = window->update;
    if (window->erase) paint->fErase = !send(hwnd, WM_ERASEBKGND, (WPARAM)window->dc, 0);
    window->erase = window->invalid = false;
    return window->dc;
}

BOOL WINAPI EndPaint(HWND hwnd, const PAINTSTRUCT *paint) { (void)hwnd, (void)paint; changed = true; return TRUE; }

/* Windows */

/* width and height are the outer size asked for, and come back as the size left inside the frame. */
static bool open_shown(const char *title, DWORD style, DWORD ex_style, int x, int y, int *width, int *height)
{
    SDL_Rect area = kit_screen_room();
    if (*width == CW_USEDEFAULT) *width = area.w * 3 / 4, *height = area.h * 3 / 4;
    RECT frame = {0, 0, 0, 0};
    AdjustWindowRectEx(&frame, style, kit_menu_height() != 0, ex_style);
    if (!kit_covers_screen(style, *width, *height)) {
        *height = max(min(*height, area.h) - (frame.bottom - frame.top), SMALLEST);
        *width = max(min(*width, area.w) - (frame.right - frame.left), SMALLEST);
    }
    SDL_Point size = kit_screen_shown(style, *width, *height);
    SDL_WindowFlags flags = style & WS_THICKFRAME ? SDL_WINDOW_RESIZABLE : 0;
    SDL_SetHint(SDL_HINT_MOUSE_AUTO_CAPTURE, "0");
    shown = SDL_CreateWindow(title, size.x, size.y + kit_menu_height(), flags | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!shown) return false;
    if (!direct_drawing && !(renderer = SDL_CreateRenderer(shown, NULL))) return false;
    SDL_SetWindowMinimumSize(shown, SMALLEST, SMALLEST);
    if (x == CW_USEDEFAULT) x = (area.w - size.x) / 2, y = (area.h - size.y - TITLE_BAR) / 2;
    if (kit_covers_screen(style, *width, *height)) SDL_SetWindowPosition(shown, area.x + (area.w - size.x) / 2, area.y + (area.h - size.y) / 2);
    else SDL_SetWindowPosition(shown, area.x + x, area.y + y + TITLE_BAR);
    SDL_StartTextInput(shown);
    return true;
}

HWND WINAPI CreateWindowExA(DWORD ex_style, LPCSTR class_name, LPCSTR title, DWORD style, int x, int y, int width,
                            int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID parameter)
{
    CREATESTRUCTA create = {parameter, instance, menu, parent, height, width, y, x, (LONG)style, title, class_name, ex_style};
    kit_register_controls();
    /* Windows gives every overlapped window a title bar, asked for or not. */
    if (!(style & (WS_CHILD | WS_POPUP))) style |= WS_CAPTION;
    const WNDCLASSA *class = kit_find_class(class_name);
    Window *window = NULL;
    for (int i = 0; i < WINDOWS && !window; ++i) {
        if (!windows[i].used) window = &windows[i];
    }
    if (!class || !window || ((style & WS_CHILD) && !window_of(parent))) return NULL;
    if (parent == GetDesktopWindow()) parent = NULL;
    bool first = !main_window && !parent, empty = !(style & WS_CHILD) && width != CW_USEDEFAULT && (width < TINY || height < TINY);
    RECT edge = {0};
    int wide = width, high = height;
    if (x == CW_USEDEFAULT && !first) x = y = 0;
    if (!(style & WS_CHILD) && !menu && class->lpszMenuName) menu = LoadMenuA(instance, class->lpszMenuName);
    if (first) {
        kit_menu_attach(menu);
        if (class->lpfnWndProc == kit_dialog_proc) { /* its template gives the size inside */
            RECT outer = {0, 0, width, height};
            AdjustWindowRectEx(&outer, style, kit_menu_height() != 0, ex_style);
            wide = width = outer.right - outer.left, high = height = outer.bottom - outer.top;
        }
        if (!open_shown(title ? title : "", style, ex_style, x, y, &width, &height)) return kit_menu_attach(NULL), NULL;
        main_window = window;
        x = y = 0;
    } else if (!(style & WS_CHILD) && has_caption(style) && class->lpfnWndProc != kit_dialog_proc) {
        AdjustWindowRectEx(&edge, style, FALSE, ex_style);
        if (width == CW_USEDEFAULT) width = kit_screen_room().w * 3 / 4, height = kit_screen_room().h * 3 / 4;
        x -= edge.left, y -= edge.top, width = max(width - edge.right + edge.left, 0), height = max(height - edge.bottom + edge.top, 0);
    }
    *window = (Window){.used = true, .class = class, .parent = parent, .place = {x, y, x + width, y + height}, .proc = class->lpfnWndProc,
                       .style = style & ~(DWORD)WS_VISIBLE, .ex_style = ex_style, .id = (LONG_PTR)menu,
                       .extra = calloc(1, (size_t)max(class->cbWndExtra, 0) + sizeof(LONG_PTR)), .thread = GetCurrentThreadId(), .empty = empty};
    if (first) kit_display_take(window, wide, high);
    HWND hwnd = handle_of(window);
    kit_put_on_top(window);
    if (title && !IS_INTRESOURCE(title)) window->text = strdup(title);
    if (edge.top) kit_draw_frame(window);
    if (window->proc == kit_dialog_proc && !kit_dialog_prepare(window)) {
        DestroyWindow(hwnd);
        return NULL;
    }
    if (kit_cbt_hook) (void)kit_cbt_hook(hwnd, &create);
    if (!resize_picture(window) || !(BOOL)send(hwnd, WM_NCCREATE, 0, (LPARAM)&create) ||
        (LONG)send(hwnd, WM_CREATE, 0, (LPARAM)&create) == -1) {
        if (window_of(hwnd)) DestroyWindow(hwnd);
        return NULL;
    }
    if (style & WS_VISIBLE) ShowWindow(hwnd, style & WS_MAXIMIZE ? SW_SHOWMAXIMIZED : SW_SHOW);
    return hwnd;
}

/* This one is what the SDL window shows from now on, with the Mac's title bar in place of the drawn one. */
void kit_show_as_main(Window *next)
{
    HWND before = main_window ? handle_of(main_window) : NULL;
    int width = width_of(next), height = height_of(next);
    if (main_window && main_window->empty) main_window->place.right = main_window->place.left, main_window->place.bottom = main_window->place.top;
    if (renderer && !direct_drawing) kit_menu_attach((HMENU)next->id);
    if (shown) {
        kit_show_title(next->text);
        SDL_SetWindowResizable(shown, (next->style & WS_THICKFRAME) != 0);
        const SDL_Point size = kit_screen_shown(next->style, width, height);
        SDL_SetWindowSize(shown, size.x, size.y + kit_menu_height());
        if (SDL_GetWindowFlags(shown) & SDL_WINDOW_HIDDEN) SDL_SetWindowPosition(shown, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    } else {
        RECT outer = {0, 0, width, height};
        AdjustWindowRectEx(&outer, next->style, FALSE, next->ex_style);
        width = outer.right - outer.left, height = outer.bottom - outer.top;
        if (!open_shown(next->text ? next->text : "", next->style, next->ex_style, CW_USEDEFAULT, 0, &width, &height)) return;
    }
    if (next->frame_dc) DeleteDC(next->frame_dc);
    if (next->frame) DeleteObject(next->frame);
    next->frame_dc = NULL, next->frame = NULL;
    main_window = next;
    kit_put_on_top(next);
    kit_place(next, 0, 0, width, height);
    kit_display_take(next, width, height);
    if (next->visible) SDL_ShowWindow(shown), SDL_RaiseWindow(shown);
    if (before) kit_role_moved(before);
    if (next->visible) kit_activate(true);
}

/* The main window has gone while another one stays, as a dialog does when the title picture behind it closes. */
static void show_next(void)
{
    Window *order[WINDOWS], *next = NULL;
    int count = kit_in_order(order);
    for (int i = 0; i < count && !next; ++i) {
        if (apart(order[i])) next = order[i];
    }
    if (next && !quitting) kit_show_as_main(next);
}

/* A program may make a window first that nobody is to see: of no size, for its messages and its place in the task bar, or one that
 * it never shows. What the player sees is the first real one, and later the one that a title picture belonged to. A dialog that is
 * larger than the one it was opened from would be cut off inside that one, with its buttons out of reach: it is shown in its place. */
static bool larger_dialog(const Window *window)
{
    return main_window && window->class->lpfnWndProc == kit_dialog_proc && main_window->class->lpfnWndProc == kit_dialog_proc
        && (width_of(window) > width_of(main_window) || height_of(window) > height_of(main_window));
}
static bool takes_role(const Window *window)
{
    if (is_child(window) || window == main_window || window->empty || !kit_display_shows_windows() || direct_drawing || shared.devices) return false;
    if (larger_dialog(window)) return true;
    return !main_window || !main_window->visible || main_window->empty || main_window->parent == handle_of(window);
}

/* A program that asks for the whole screen names the window it is for. */
void kit_give_screen(HWND hwnd)
{
    Window *window = window_of(hwnd);
    if (!window || window == main_window || is_child(window) || direct_drawing || shared.devices) return;
    kit_show_as_main(window);
}

BOOL WINAPI DestroyWindow(HWND hwnd)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    bool was_main = window == main_window;
    if (was_main) kit_destroying_window(hwnd);
    kit_clipboard_window_gone(hwnd);
    window->visible = false;
    changed = true;
    send(hwnd, WM_DESTROY, 0, 0);
    if (!window->used) return TRUE; /* the program did it itself meanwhile */
    for (int i = 0; i < WINDOWS; ++i) {
        if (windows[i].used && &windows[i] != window && windows[i].parent == hwnd) DestroyWindow(handle_of(&windows[i]));
    }
    send(hwnd, WM_NCDESTROY, 0, 0);
    for (int i = 0; i < TIMERS; ++i) {
        if (timers[i].hwnd == hwnd) timers[i] = (Timer){0};
    }
    kit_queue_forget_window(hwnd);
    if (window->dc) DeleteDC(window->dc);
    if (window->bitmap) DeleteObject(window->bitmap);
    if (window->frame_dc) DeleteDC(window->frame_dc);
    if (window->frame) DeleteObject(window->frame);
    free(window->text);
    free(window->extra);
    if (window == main_window) {
        kit_menu_attach(NULL);
        bool another = false;
        for (int i = 0; i < WINDOWS; ++i) {
            if (windows[i].used && &windows[i] != window && apart(&windows[i])) another = true;
        }
        if (!another) {
            if (texture) SDL_DestroyTexture(texture);
            if (renderer) SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(shown);
            texture = NULL, renderer = NULL, shown = NULL, shared.covered = shared.over = false;
        }
        main_window = NULL;
    }
    if (window->shape) DeleteObject(window->shape);
    if (window->system) DestroyMenu(window->system);
    window->used = false;
    kit_forget_window(hwnd);
    kit_forget_props(hwnd);
    direct_window_gone(hwnd);
    if (was_main) show_next();
    if (!direct_drawing && !shared.show && kit_picture_waiting && shared.asked) kit_picture_waiting = false, kit_save_picture(shared.asked); /* nobody else will */
    return TRUE;
}

/* Windows tells of a new place with WM_WINDOWPOSCHANGED, and DefWindowProc makes WM_MOVE and WM_SIZE out of that. */
void kit_place(Window *window, int x, int y, int width, int height)
{
    bool resized = width != width_of(window) || height != height_of(window), moved = x != window->place.left || y != window->place.top;
    HWND hwnd = handle_of(window);
    window->place = (RECT){x, y, x + width, y + height};
    changed = true;
    if (width >= TINY && height >= TINY) window->empty = false;
    if (!resized && !moved) return;
    if (resized) {
        resize_picture(window);
        if (window->frame) {
            DeleteDC(window->frame_dc), DeleteObject(window->frame);
            window->frame_dc = NULL, window->frame = NULL;
            kit_draw_frame(window);
        }
    }
    RECT outer = window->place;
    if (!is_child(window)) GetWindowRect(hwnd, &outer);
    WINDOWPOS place = {hwnd, NULL, outer.left, outer.top, outer.right - outer.left, outer.bottom - outer.top,
                       SWP_NOZORDER | SWP_NOACTIVATE | (moved ? 0u : SWP_NOMOVE) | (resized ? 0u : SWP_NOSIZE)};
    send(hwnd, WM_WINDOWPOSCHANGED, 0, (LPARAM)&place);
    if (resized) InvalidateRect(hwnd, NULL, TRUE);
}

/* The main window's size with its border and title, as Windows counts it. The Mac decides where it stands. */
static void resize_main(int width, int height)
{
    const SDL_Rect area = kit_screen_room();
    RECT frame = {0, 0, 0, 0};
    if (kit_display_is_open()) return;
    const bool covers = kit_covers_screen(main_window->style, width, height);
    if (covers && width == INT32_MAX) width = GetSystemMetrics(SM_CXSCREEN), height = GetSystemMetrics(SM_CYSCREEN);
    AdjustWindowRectEx(&frame, main_window->style, kit_menu_height() != 0, main_window->ex_style);
    if (!covers) height = max(min(height, area.h) - (frame.bottom - frame.top), SMALLEST), width = max(min(width, area.w) - (frame.right - frame.left), SMALLEST);
    bool appears = main_window->empty && main_window->visible;
    main_window->empty = false;
    if (width == width_of(main_window) && height == height_of(main_window) && !appears) return;
    const SDL_Point size = kit_screen_shown(main_window->style, width, height);
    const int bar = covers ? 0 : TITLE_BAR;
    SDL_SetWindowSize(shown, size.x, size.y + kit_menu_height());
    SDL_SetWindowPosition(shown, area.x + (area.w - size.x) / 2, area.y + bar + max(area.h - size.y - bar, 0) / 2);
    kit_place(main_window, 0, 0, width, height);
    if (appears) SDL_ShowWindow(shown), SDL_RaiseWindow(shown), kit_activate(true);
}

BOOL WINAPI MoveWindow(HWND hwnd, int x, int y, int width, int height, BOOL repaint)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    if (window == main_window && window->empty && (width < TINY || height < TINY)) return TRUE;
    if (window == main_window) return resize_main(width, height), TRUE;
    if (window->frame) x += window->edge, y += window->edge + CAPTION, width -= 2 * window->edge, height -= 2 * window->edge + CAPTION;
    kit_place(window, x, y, max(width, 0), max(height, 0));
    if (repaint) InvalidateRect(hwnd, NULL, TRUE);
    return TRUE;
}

/* Fills the screen, or goes back to the size from before. */
static void set_zoomed(Window *window, bool zoomed)
{
    if (window->zoomed == zoomed) return;
    window->zoomed = zoomed;
    if (zoomed) window->normal = window->place;
    if (window == main_window) {
        RECT back = window->normal;
        AdjustWindowRectEx(&back, window->style, kit_menu_height() != 0, window->ex_style);
        if (zoomed) resize_main(INT32_MAX, INT32_MAX);
        else resize_main(back.right - back.left, back.bottom - back.top);
        return;
    }
    const SDL_Rect area = kit_screen_room();
    RECT all = {0, 0, area.w, area.h}; /* as large as the main window gets */
    if (is_child(window)) GetClientRect(window->parent, &all);
    else if (window->frame) all = (RECT){window->edge, window->edge + CAPTION, all.right - window->edge, all.bottom - window->edge};
    if (!zoomed) all = window->normal;
    kit_place(window, all.left, all.top, all.right - all.left, all.bottom - all.top);
}

BOOL WINAPI ShowWindow(HWND hwnd, int command)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    bool before = window->visible, show = command != SW_HIDE;
    if (before && (command == SW_MINIMIZE || command == SW_SHOWMINIMIZED || command == SW_SHOWMINNOACTIVE)) return kit_make_small(window, true), before;
    if (command == SW_RESTORE || command == SW_SHOWNORMAL || command == SW_SHOWMAXIMIZED) kit_make_small(window, false);
    if (show && takes_role(window)) kit_show_as_main(window);
    if (command == SW_SHOWMAXIMIZED) set_zoomed(window, true);
    if (command == SW_RESTORE || command == SW_SHOWNORMAL) set_zoomed(window, false);
    if (show != before) send(hwnd, WM_SHOWWINDOW, show, 0);
    if (window_of(hwnd) != window) return before;
    window->visible = show;
    if (show && !before) {
        if (window == main_window && !window->empty) {
            SDL_ShowWindow(shown);
            SDL_RaiseWindow(shown);
            kit_activate(true);
        }
        send(hwnd, WM_SIZE, window->zoomed ? SIZE_MAXIMIZED : SIZE_RESTORED, MAKELPARAM(width_of(window), height_of(window)));
        InvalidateRect(hwnd, NULL, TRUE);
        if (command != SW_SHOWNA && command != SW_SHOWNOACTIVATE && window_of(hwnd) == window && window != main_window) kit_window_shown(window);
    } else if (before && !show) {
        kit_window_gone(hwnd);
    }
    show_direct();
    changed = true;
    return before;
}

BOOL WINAPI SetWindowPos(HWND hwnd, HWND after, int x, int y, int width, int height, UINT flags)
{
    Window *window = window_of(hwnd);
    RECT now;
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    WINDOWPOS place = {hwnd, after, x, y, width, height, flags};
    if (!(flags & SWP_NOSENDCHANGING)) send(hwnd, WM_WINDOWPOSCHANGING, 0, (LPARAM)&place);
    x = place.x, y = place.y, width = place.cx, height = place.cy, flags = place.flags, after = place.hwndInsertAfter;
    if (!(flags & SWP_NOZORDER)) kit_put_after(window, after);
    if (window == main_window && !(flags & SWP_NOSIZE)) MoveWindow(hwnd, 0, 0, width, height, FALSE);
    if (window != main_window && (flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE) && GetWindowRect(hwnd, &now)) {
        POINT corner = {now.left, now.top};
        if (is_child(window)) ScreenToClient(window->parent, &corner);
        MoveWindow(hwnd, flags & SWP_NOMOVE ? corner.x : x, flags & SWP_NOMOVE ? corner.y : y, flags & SWP_NOSIZE ? now.right - now.left : width,
                   flags & SWP_NOSIZE ? now.bottom - now.top : height, !(flags & SWP_NOREDRAW));
    }
    if (flags & (SWP_SHOWWINDOW | SWP_HIDEWINDOW)) ShowWindow(hwnd, flags & SWP_HIDEWINDOW ? SW_HIDE : SW_SHOWNA);
    return TRUE;
}

LRESULT WINAPI DefWindowProcA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CLOSE) return DestroyWindow(hwnd), 0;
    return kit_default(hwnd, message, wparam, lparam);
}

/* Timers and messages */

UINT_PTR WINAPI SetTimer(HWND hwnd, UINT_PTR id, UINT elapse, TIMERPROC proc)
{
    Timer *timer = NULL;
    for (int i = 0; i < TIMERS; ++i) {
        if (timers[i].period && timers[i].hwnd == hwnd && timers[i].id == id) timer = &timers[i];
    }
    for (int i = 0; i < TIMERS && !timer; ++i) {
        if (!timers[i].period) timer = &timers[i];
    }
    if (!timer) return 0;
    static UINT_PTR given = 0x7000; /* a timer with no window is numbered by Windows, unless it replaces one */
    if (!hwnd && !timer->period) id = ++given;
    Uint64 period = max(elapse, 10u);
    *timer = (Timer){hwnd, id, kit_ticks() + period, period, proc, GetCurrentThreadId()};
    return id ? id : 1; /* 0 would mean failure */
}

BOOL WINAPI KillTimer(HWND hwnd, UINT_PTR id)
{
    for (int i = 0; i < TIMERS; ++i) {
        if (timers[i].period && timers[i].hwnd == hwnd && timers[i].id == id) return timers[i] = (Timer){0}, TRUE;
    }
    return FALSE;
}

static void take_event(const SDL_Event *event)
{
    if (event->type == SDL_EVENT_DISPLAY_DESKTOP_MODE_CHANGED || event->type == SDL_EVENT_DISPLAY_ADDED || event->type == SDL_EVENT_DISPLAY_REMOVED) kit_screen_look();
    if (!main_window) return event->type == SDL_EVENT_QUIT ? kit_leave(NULL) : (void)0;
    bool about_window = event->type >= SDL_EVENT_WINDOW_FIRST && event->type <= SDL_EVENT_WINDOW_LAST;
    if (about_window && event->window.windowID != SDL_GetWindowID(shown)) return; /* a late word about one that has gone */
    if (about_window) kit_quiet_seen(!(SDL_GetWindowFlags(shown) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)));
    HWND hwnd = handle_of(main_window);
    switch (event->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        kit_leave(hwnd); /* or the dialog that is open over it */
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: /* SDL hides and shows the window for a new renderer: by now it is as it was */
    case SDL_EVENT_WINDOW_FOCUS_LOST: kit_activate((SDL_GetWindowFlags(shown) & SDL_WINDOW_INPUT_FOCUS) != 0); break;
    case SDL_EVENT_WINDOW_MINIMIZED: kit_make_small(main_window, true); break;
    case SDL_EVENT_WINDOW_RESTORED:
        if (main_window->small) kit_make_small(main_window, false);
        else send(hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM(width_of(main_window), height_of(main_window)));
        break;
    case SDL_EVENT_WINDOW_RESIZED:
        if (!kit_display_is_open() && !kit_settings_fitted() && kit_can_grow(event->window.data1, event->window.data2)) kit_place(main_window, 0, 0, event->window.data1, event->window.data2 - kit_menu_height());
        changed = true;
        break;
    case SDL_EVENT_WINDOW_EXPOSED: changed = true; break;
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED: kit_raw_pads_changed(); break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        /* Mac laptops have no Pause key: Command and P stands in for it. */
        kit_trace("key", "sdl %s key=0x%x name=%s scan=%u repeat=%d mod=0x%x", event->key.down ? "down" : "up",
            event->key.key, SDL_GetKeyName(event->key.key), event->key.scancode, event->key.repeat, event->key.mod);
        kit_change_key(event->key.mod & SDL_KMOD_GUI && event->key.key == SDLK_P ? SDLK_PAUSE : event->key.key, event->key.down, event->key.repeat);
        break;
    case SDL_EVENT_TEXT_INPUT: kit_text(event->text.text); break;
    case SDL_EVENT_MOUSE_MOTION: {
        float across = event->motion.xrel, down = event->motion.yrel;
        bool counted = kit_counts_of(&event->motion, &across, &down);
        if (SDL_GetWindowRelativeMouseMode(shown)) kit_mouse_relative(event->motion.xrel, event->motion.yrel, across, down);
        else if (!counted) kit_mouse_move(kit_display_point(event->motion.x, event->motion.y));
        break;
    }
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: kit_mouse_over(GetCapture()); break;
    case SDL_EVENT_MOUSE_WHEEL:
        kit_mouse_wheel(event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event->wheel.integer_y : event->wheel.integer_y);
        return kit_mouse_wheel_across(event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event->wheel.integer_x : event->wheel.integer_x);
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (!SDL_GetWindowRelativeMouseMode(shown)) kit_mouse_move(kit_display_point(event->button.x, event->button.y));
        kit_mouse_button(event->button.button == SDL_BUTTON_LEFT ? 0 : event->button.button == SDL_BUTTON_RIGHT ? 1 : event->button.button == SDL_BUTTON_MIDDLE ? 2 : event->button.button - 1, event->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        break;
    }
}

/* SDL's window events belong to the guest thread that made the main window, as a window's messages do on Windows. */
static bool owns_windows(void) { return !main_window || main_window->thread == GetCurrentThreadId(); }

void kit_pump(void)
{
    if (!SDL_IsMainThread()) return; /* macOS has them for its main thread alone, which reads them in its own turn */
    if (!owns_windows()) return;
    SDL_Event event;
    for (;;) {
        kit_quiet_outside(true); /* a title bar that is held down keeps SDL here */
        bool more = SDL_PollEvent(&event);
        kit_quiet_outside(false);
        if (!more) break;
        take_event(&event);
    }
    float across, down;
    if (kit_counts_left(&across, &down)) kit_mouse_relative(0, 0, across, down);
    kit_settings_follow();
    if (kit_film_step) kit_film_step(), kit_quiet_alive();
    if (kit_late_pictures) kit_late_pictures();
    kit_script_run();
    kit_leave_step(main_window && main_window->visible && !main_window->empty);
    if (kit_joystick_step) kit_joystick_step();
}

bool kit_message_wanted(const MSG *message, HWND hwnd, UINT first, UINT last)
{
    /* -1: only what was sent to the thread itself. */
    return (!hwnd || message->hwnd == (hwnd == (HWND)-1 ? NULL : hwnd)) && ((!first && !last) || (message->message >= first && message->message <= last));
}

bool kit_posted_message(MSG *message, UINT kind, bool remove) { return kit_queue_take(message, NULL, kind, kind, remove); }

/* The next message in Windows' order: posted ones, quitting, painting, timers. */
static bool next_message(MSG *message, HWND hwnd, UINT first, UINT last, bool remove)
{
    DWORD self = GetCurrentThreadId();
    if (kit_queue_take(message, hwnd, first, last, remove)) return true;
    if (quitting && quitting_thread == self) {
        if (remove) quitting = false, quitting_thread = 0;
        return *message = (MSG){.message = WM_QUIT, .wParam = (WPARAM)quit_code}, true;
    }
    for (int i = 0; i < WINDOWS; ++i) {
        if (!windows[i].used || !windows[i].visible || !(windows[i].invalid || windows[i].asked) || windows[i].thread != self) continue;
        *message = (MSG){.hwnd = handle_of(&windows[i]), .message = WM_PAINT, .time = GetTickCount(), .pt = kit_cursor_place()};
        if (!kit_message_wanted(message, hwnd, first, last)) continue;
        if (remove) windows[i].asked = false;
        return true;
    }
    Uint64 now = kit_ticks();
    for (int i = 0; i < TIMERS; ++i) {
        Timer *timer = &timers[i];
        if (!timer->period || timer->thread != self || timer->due > now) continue;
        *message = (MSG){.hwnd = timer->hwnd, .message = WM_TIMER, .wParam = timer->id, .lParam = (LPARAM)timer->proc,
                         .time = GetTickCount(), .pt = kit_cursor_place()};
        if (!kit_message_wanted(message, hwnd, first, last)) continue;
        if (remove) timer->due = max(timer->due + timer->period, now + 1);
        return true;
    }
    return false;
}

/* The same after the program's hooks have seen it. What one of them keeps for itself is gone. */
static bool hooked_message(MSG *message, HWND hwnd, UINT first, UINT last, bool remove)
{
    while (next_message(message, hwnd, first, last, remove)) {
        if (!kit_message_hooks || message->message == WM_QUIT || kit_message_hooks(message, remove)) return kit_note_message(message), true;
        if (!remove) next_message(message, hwnd, first, last, true);
    }
    return false;
}

/* Waits for something to happen, or for a timer or test step to be due. */
static void wait_message(void)
{
    if (picture_changed()) show_changes();
    Uint64 now = kit_ticks(), until = now + 250;
    for (int i = 0; i < TIMERS; ++i) {
        if (timers[i].period) until = min(until, timers[i].due);
    }
    until = min(until, kit_script_next());
    if (kit_film_step) until = min(until, now + kit_film_step());
    if (kit_joystick_step) until = min(until, now + kit_joystick_step());
    if (kit_other_threads) until = min(until, now + 1); /* one of them may send a message */
    if (kit_clock_skip_to(until)) return;
    if (!SDL_IsMainThread() || !owns_windows()) return SDL_Delay((Uint32)SDL_min(until - min(now, until), 10));
    SDL_Event event;
    if (until > now && SDL_WaitEventTimeout(&event, (Sint32)(until - now))) take_event(&event);
}

BOOL WINAPI GetMessageA(LPMSG message, HWND hwnd, UINT first, UINT last)
{
    for (;; wait_message()) {
        kit_quiet_alive();
        if (kit_handle_sent) kit_handle_sent();
        kit_pump();
        /* A program busy with timers never empties the queue, but Windows shows its drawing all the same. */
        if (changed && kit_ticks() - presented >= FRAME_MS) show_changes();
        if (hooked_message(message, hwnd, first, last, true)) return message->message != WM_QUIT;
    }
}

BOOL WINAPI PeekMessageA(LPMSG message, HWND hwnd, UINT first, UINT last, UINT flags)
{
    static Uint64 idle_since;
    kit_quiet_alive();
    if (kit_handle_sent) kit_handle_sent();
    kit_pump();
    if (hooked_message(message, hwnd, first, last, flags & PM_REMOVE)) return idle_since = 0, TRUE;
    if (picture_changed()) show_changes();
    /* A program that only asks again and again would keep the processor busy for nothing. */
    if (kit_other_threads && kit_other_threads(0)) return FALSE;
    if (kit_clock_advance(kit_ticks() + 1)) return FALSE;
    if (idle_since && SDL_GetTicksNS() - idle_since < 100000) SDL_Delay(1);
    idle_since = SDL_GetTicksNS();
    return FALSE;
}

/* Runs messages until going is cleared, as Windows does inside an open menu. */
void kit_run_while(const bool *going)
{
    MSG message;
    while (*going) {
        if (!GetMessageA(&message, NULL, 0, 0)) return PostQuitMessage((int)message.wParam);
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

BOOL WINAPI WaitMessage(void)
{
    MSG message;
    while (!PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE)) wait_message();
    return TRUE;
}

LRESULT WINAPI DispatchMessageA(const MSG *message)
{
    if (message->message == WM_TIMER && message->lParam) {
        ((TIMERPROC)message->lParam)(message->hwnd, WM_TIMER, message->wParam, GetTickCount());
        return 0;
    }
    return send(message->hwnd, message->message, message->wParam, message->lParam);
}
