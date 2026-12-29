/* USER32 windows over SDL3: one top-level window with child windows inside it. Each window keeps
 * its picture in a bitmap behind its own DC, and the top-level SDL window shows them together. */
#include "hooks.h"
#include "mouse_counts.h"
#include "raw_input.h"
#include "window.h"
#include "settings.h"
#include "pace.h"
#include "quiet.h"
#include "clock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { CLASSES = 64, TIMERS = 64, QUEUE = 256, SCRIPT = 8192, TITLE_BAR = 28 /* the Mac's own */, SMALLEST = 200, FRAME_MS = 16 };

typedef struct Timer { HWND hwnd; UINT_PTR id; Uint64 due, period; TIMERPROC proc; DWORD thread; } Timer;
typedef struct Script { Uint64 at; char kind; char text[1024]; } Script;

static WNDCLASSA classes[CLASSES];
static char class_names[CLASSES][64], class_menus[CLASSES][64];
static int class_count;
Window kit_windows[WINDOWS];
static Window *const windows = kit_windows;
static Window *main_window;
static Timer timers[TIMERS];
static MSG queue[QUEUE];
static DWORD queue_thread[QUEUE];
static unsigned queue_head, queue_tail;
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
    int devices;
    bool covered;      /* Direct3D's picture is the one that shows */
    bool over;         /* with a dialog above it */
    const char *asked; /* the --shot file that waits for its next one */
} shared;
Uint64 (*kit_film_step)(void);
bool (*kit_film_shot)(const char *file);
Uint64 (*kit_joystick_step)(void);
void (*kit_let_go_of_wheels)(void);
bool kit_draws_directly(void) { return direct_drawing; }
HWND kit_first_window(void) { return main_window ? handle_of(main_window) : NULL; }

static Script script[SCRIPT];
static int script_count, script_next;

Window *kit_main_window(void) { return main_window; }
SDL_Window *kit_shown(void) { return shown; }
void kit_window_changed(void) { changed = true; }
bool kit_scripted(void) { return script_count != 0; }

static LRESULT send(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    return window ? window->proc(hwnd, message, wparam, lparam) : 0;
}

LRESULT WINAPI SendMessageA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return send(hwnd, message, wparam, lparam); }

static BOOL post_to_thread(DWORD thread, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!thread || queue_tail - queue_head == QUEUE) return FALSE;
    unsigned last = (queue_tail - 1) % QUEUE;
    MSG *before = queue_tail != queue_head ? &queue[last] : NULL;
    /* Windows keeps one WM_MOUSEMOVE, however far the mouse has gone. */
    if (message == WM_MOUSEMOVE && before && before->message == message && before->hwnd == hwnd && queue_thread[last] == thread) {
        before->wParam = wparam, before->lParam = lparam;
        return TRUE;
    }
    unsigned at = queue_tail++ % QUEUE;
    queue[at] = (MSG){.hwnd = hwnd, .message = message, .wParam = wparam, .lParam = lparam, .time = GetTickCount()};
    queue_thread[at] = thread;
    return TRUE;
}

BOOL WINAPI PostMessageA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (hwnd) {
        Window *window = window_of(hwnd);
        return window ? post_to_thread(window->thread, hwnd, message, wparam, lparam) : FALSE;
    }
    return post_to_thread(GetCurrentThreadId(), NULL, message, wparam, lparam);
}
BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam)
{
    return post_to_thread(thread, NULL, message, wparam, lparam);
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

/* Only what lies inside the limit shows, and what lies inside the hole stays as it was. */
static void copy_around(SDL_Surface *picture, HBITMAP bitmap, int left, int above, RECT hole, RECT limit)
{
    uint32_t *pixels;
    int width, height, stride;
    if (!kit_bitmap_pixels(bitmap, &pixels, &width, &height, &stride)) return;
    for (int y = max(0, limit.top - above); y < height && y + above < limit.bottom; ++y) {
        uint32_t *out = (uint32_t *)((uint8_t *)picture->pixels + (y + above) * picture->pitch);
        bool beside = y >= hole.top && y < hole.bottom;
        const uint32_t *in = pixels + y * stride;
        int from = max(0, limit.left - left), to = min(width, limit.right - left);
        int stop = beside ? min(to, hole.left) : to, again = beside ? max(from, hole.right) : to;
        if (stop > from) memcpy(out + from + left, in + from, (size_t)(stop - from) * sizeof *in);
        if (to > again) memcpy(out + again + left, in + again, (size_t)(to - again) * sizeof *in);
    }
}

static void copy_picture(SDL_Surface *picture, HBITMAP bitmap, int left, int above) 
{
    copy_around(picture, bitmap, left, above, (RECT){0}, (RECT){0, 0, picture->w, picture->h});
}

/* A child shows only inside its parent. */
static void copy_children(SDL_Surface *picture, const Window *parent, int left, int above, RECT limit)
{
    limit = (RECT){max(limit.left, left), max(limit.top, above), min(limit.right, left + width_of(parent)), min(limit.bottom, above + height_of(parent))};
    for (int i = 0; i < WINDOWS; ++i) {
        Window *window = &windows[i];
        if (!window->used || !window->visible || !is_child(window) || window->parent != handle_of(parent)) continue;
        copy_around(picture, window->bitmap, left + window->place.left, above + window->place.top, kit_control_hole(window), limit);
        copy_children(picture, window, left + window->place.left, above + window->place.top, limit);
    }
}

/* Whether what the program draws is shown from here. */
static bool drawing(void)
{
    if (!shared.show || !shown) return renderer != NULL;
    if (shared.covered && shared.devices) return false;
    return renderer || (renderer = SDL_CreateRenderer(shown, NULL));
}

/* Dialogs and other windows of their own, above the main one. */
static bool apart(const Window *window) { return window->used && window->visible && !is_child(window) && window != main_window; }
static void copy_apart(SDL_Surface *picture, const Window *window, int top)
{
    if (window->frame) copy_picture(picture, window->frame, window->place.left - FRAME, top + window->place.top - FRAME - CAPTION);
    copy_picture(picture, window->bitmap, window->place.left, top + window->place.top);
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
    if (!kit_display_is_open()) {
        copy_picture(picture, main_window->bitmap, 0, top);
        copy_children(picture, main_window, 0, top, (RECT){0, 0, picture->w, picture->h});
    }
    for (int i = 0; i < WINDOWS; ++i) {
        if (apart(&windows[i])) copy_apart(picture, &windows[i], top);
    }
    if (top) kit_menu_draw(picture);
    return picture;
}

/* Only the dialogs, clear all round them, while Direct3D's picture shows below. NULL when there are none. */
static SDL_Surface *compose_over(void)
{
    SDL_Surface *picture = NULL;
    if (!shared.show || !shared.covered || !shared.devices || !main_window) return NULL;
    int width = kit_display_is_open() ? GetSystemMetrics(SM_CXSCREEN) : width_of(main_window), top = kit_menu_height();
    int height = kit_display_is_open() ? GetSystemMetrics(SM_CYSCREEN) : height_of(main_window) + top;
    for (int i = 0; i < WINDOWS; ++i) {
        const Window *window = &windows[i];
        if (!apart(window) || !(picture || (picture = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888)))) continue;
        copy_apart(picture, window, top);
        int edge = window->frame ? FRAME : 0, left = max(window->place.left - edge, 0), right = min(window->place.right + edge, width);
        int from = max(window->place.top + top - edge - (edge ? CAPTION : 0), 0), to = min(window->place.bottom + top + edge, height);
        for (int y = from; y < to; ++y) {
            for (int x = left; x < right; ++x) ((uint32_t *)(void *)((uint8_t *)picture->pixels + y * picture->pitch))[x] |= 0xff000000u;
        }
    }
    return picture;
}

static void save_picture(const char *file)
{
    SDL_Surface *picture = compose_over();
    if (!picture) picture = compose();
    if (!picture || !SDL_SavePNG(picture, file)) fprintf(stderr, "no picture: %s\n", SDL_GetError());
    SDL_DestroySurface(picture);
    fprintf(stderr, "%s: window \"%s\"\n", file, shown ? SDL_GetWindowTitle(shown) : "");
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

void kit_present(void)
{
    changed = false;
    presented = kit_ticks();
    bool after_direct = shared.show && shared.covered; /* that picture has had its wait */
    if (shared.show && drawing()) {
        shared.covered = shared.over = false;
        shared.show(renderer, KIT_VIEW_WHOLE);
        if (kit_picture_waiting && shared.asked) kit_picture_waiting = false, save_picture(shared.asked);
    }
    SDL_Surface *picture = renderer ? compose() : NULL;
    if (picture) present_picture(picture, !after_direct);
}

/* Shows what has changed, if any of it can be seen. */
static void show_changes(void)
{
    if (drawing()) return kit_present();
    SDL_Surface *picture = compose_over();
    if (!picture && !shared.over) return;
    changed = false;
    presented = kit_ticks();
    if (picture && !renderer) renderer = SDL_CreateRenderer(shown, NULL);
    if (!renderer) return SDL_DestroySurface(picture);
    if (picture) present_picture(picture, false);
    shared.over = picture;
    shared.show(renderer, picture ? KIT_VIEW_CLEAR : KIT_VIEW_AWAY);
    if (shared.over && kit_picture_waiting && shared.asked) kit_picture_waiting = false, save_picture(shared.asked);
}

void kit_give_up_drawing(void)
{
    direct_drawing = true;
    if (kit_menu_height()) {
        kit_menu_attach(NULL);
        SDL_SetWindowSize(shown, width_of(main_window), height_of(main_window));
    }
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    texture = NULL, renderer = NULL;
}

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

int WINAPI GetDeviceCaps(HDC dc, int index)
{
    (void)dc;
    if (index == LOGPIXELSX || index == LOGPIXELSY) return 96;
    if (index == BITSPIXEL) return 32;
    if (index == PLANES) return 1;
    SDL_Rect area = {0, 0, 640, 480};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area);
    return index == HORZRES ? area.w : index == VERTRES ? area.h : 0;
}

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
    if (window->visible && window->invalid) {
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

ATOM WINAPI RegisterClassA(const WNDCLASSA *class)
{
    if (class_count == CLASSES || !class->lpszClassName) return 0;
    snprintf(class_names[class_count], sizeof class_names[0], "%s", class->lpszClassName);
    classes[class_count] = *class;
    if ((UINT_PTR)class->hbrBackground - 1 < 32) /* a system colour's number plus one stands for its brush */
        classes[class_count].hbrBackground = CreateSolidBrush(GetSysColor((int)(UINT_PTR)class->hbrBackground - 1));
    classes[class_count].lpszClassName = class_names[class_count];
    if (!IS_INTRESOURCE(class->lpszMenuName)) {
        snprintf(class_menus[class_count], sizeof class_menus[0], "%s", class->lpszMenuName);
        classes[class_count].lpszMenuName = class_menus[class_count];
    }
    return (ATOM)(0xc000 + ++class_count);
}

/* width and height are the outer size asked for, and come back as the size left inside the frame. */
static bool open_shown(const char *title, DWORD style, DWORD ex_style, int x, int y, int *width, int *height)
{
    SDL_Rect area = {0, 0, 640, 480};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area);
    if (*width == CW_USEDEFAULT) *width = area.w * 3 / 4, *height = area.h * 3 / 4;
    RECT frame = {0, 0, 0, 0};
    AdjustWindowRectEx(&frame, style, kit_menu_height() != 0, ex_style);
    *height = max(min(*height, area.h) - (frame.bottom - frame.top), SMALLEST);
    *width = max(min(*width, area.w) - (frame.right - frame.left), SMALLEST);
    SDL_WindowFlags flags = style & WS_THICKFRAME ? SDL_WINDOW_RESIZABLE : 0;
    SDL_SetHint(SDL_HINT_MOUSE_AUTO_CAPTURE, "0");
    shown = SDL_CreateWindow(title, *width, *height + kit_menu_height(), flags | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!shown) return false;
    if (!direct_drawing && !(renderer = SDL_CreateRenderer(shown, NULL))) return false;
    SDL_SetWindowMinimumSize(shown, SMALLEST, SMALLEST);
    if (x == CW_USEDEFAULT) x = (area.w - *width) / 2, y = (area.h - *height - TITLE_BAR) / 2;
    SDL_SetWindowPosition(shown, area.x + x, area.y + y + TITLE_BAR);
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
    const WNDCLASSA *class = NULL;
    for (int i = 0; i < class_count; ++i) {
        bool same = IS_INTRESOURCE(class_name) ? (UINT_PTR)class_name == 0xc001u + (UINT_PTR)i : !strcasecmp(class_names[i], class_name);
        if (same) class = &classes[i];
    }
    Window *window = NULL;
    for (int i = 0; i < WINDOWS && !window; ++i) {
        if (!windows[i].used) window = &windows[i];
    }
    if (!class || !window || ((style & WS_CHILD) && !window_of(parent))) return NULL;
    bool first = !main_window && !parent;
    if (x == CW_USEDEFAULT && !first) x = y = 0;
    if (!(style & WS_CHILD) && !menu && class->lpszMenuName) menu = LoadMenuA(instance, class->lpszMenuName);
    if (first) {
        kit_menu_attach(menu);
        if (!open_shown(title ? title : "", style, ex_style, x, y, &width, &height)) return kit_menu_attach(NULL), NULL;
        main_window = window;
        x = y = 0;
    }
    *window = (Window){.used = true, .class = class, .parent = parent, .place = {x, y, x + width, y + height}, .proc = class->lpfnWndProc,
                       .style = style & ~(DWORD)WS_VISIBLE, .ex_style = ex_style, .id = (LONG_PTR)menu,
                       .extra = calloc(1, (size_t)max(class->cbWndExtra, 0) + sizeof(LONG_PTR)), .thread = GetCurrentThreadId()};
    HWND hwnd = handle_of(window);
    if (title && !IS_INTRESOURCE(title)) window->text = strdup(title);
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
    if (style & WS_VISIBLE) ShowWindow(hwnd, SW_SHOW);
    return hwnd;
}

/* The main window has gone while another one stays, as a dialog does when the title picture behind it closes.
 * That one becomes the main window, with the Mac's title bar in place of the drawn one. */
static void show_next(void)
{
    Window *next = NULL;
    for (int i = 0; i < WINDOWS && !next; ++i) {
        if (windows[i].used && windows[i].visible && !is_child(&windows[i])) next = &windows[i];
    }
    if (!next || quitting) return;
    int width = width_of(next), height = height_of(next);
    if (shown) {
        SDL_SetWindowTitle(shown, next->text ? next->text : "");
        SDL_SetWindowSize(shown, width, height + kit_menu_height());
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
    kit_place(next, 0, 0, width, height);
    SDL_ShowWindow(shown);
    SDL_RaiseWindow(shown);
    kit_activate(true);
}

BOOL WINAPI DestroyWindow(HWND hwnd)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    bool was_main = window == main_window;
    if (was_main) kit_destroying_window(hwnd);
    window->visible = false;
    changed = true;
    send(hwnd, WM_DESTROY, 0, 0);
    for (int i = 0; i < WINDOWS; ++i) {
        if (windows[i].used && &windows[i] != window && windows[i].parent == hwnd) DestroyWindow(handle_of(&windows[i]));
    }
    send(hwnd, WM_NCDESTROY, 0, 0);
    for (int i = 0; i < TIMERS; ++i) {
        if (timers[i].hwnd == hwnd) timers[i] = (Timer){0};
    }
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
            if (windows[i].used && &windows[i] != window && windows[i].visible && !is_child(&windows[i])) another = true;
        }
        if (!another) {
            if (texture) SDL_DestroyTexture(texture);
            if (renderer) SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(shown);
            texture = NULL, renderer = NULL, shown = NULL, shared.covered = shared.over = false;
        }
        main_window = NULL;
    }
    window->used = false;
    kit_forget_window(hwnd);
    if (was_main) show_next();
    return TRUE;
}

void kit_place(Window *window, int x, int y, int width, int height)
{
    bool resized = width != width_of(window) || height != height_of(window);
    window->place = (RECT){x, y, x + width, y + height};
    changed = true;
    if (!resized) return;
    resize_picture(window);
    send(handle_of(window), WM_SIZE, SIZE_RESTORED, MAKELPARAM(width, height));
    InvalidateRect(handle_of(window), NULL, TRUE);
}

/* The main window's size with its border and title, as Windows counts it. The Mac decides where it stands. */
static void resize_main(int width, int height)
{
    SDL_Rect area = {0, 0, 640, 480};
    RECT frame = {0, 0, 0, 0};
    if (kit_display_is_open()) return;
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area);
    AdjustWindowRectEx(&frame, main_window->style, kit_menu_height() != 0, main_window->ex_style);
    height = max(min(height, area.h) - (frame.bottom - frame.top), SMALLEST);
    width = max(min(width, area.w) - (frame.right - frame.left), SMALLEST);
    if (width == width_of(main_window) && height == height_of(main_window)) return;
    SDL_SetWindowSize(shown, width, height + kit_menu_height());
    SDL_SetWindowPosition(shown, area.x + (area.w - width) / 2, area.y + TITLE_BAR + max(area.h - height - TITLE_BAR, 0) / 2);
    kit_place(main_window, 0, 0, width, height);
}

BOOL WINAPI MoveWindow(HWND hwnd, int x, int y, int width, int height, BOOL repaint)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    if (window == main_window) return resize_main(width, height), TRUE;
    if (window->frame) x += FRAME, y += FRAME + CAPTION, width -= 2 * FRAME, height -= 2 * FRAME + CAPTION;
    kit_place(window, x, y, max(width, 0), max(height, 0));
    if (repaint) InvalidateRect(hwnd, NULL, TRUE);
    return TRUE;
}

BOOL WINAPI ShowWindow(HWND hwnd, int command)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    bool before = window->visible;
    if (window == main_window && command == SW_MINIMIZE) return SDL_MinimizeWindow(shown), before;
    if (window == main_window && command == SW_SHOWMAXIMIZED) resize_main(INT32_MAX, INT32_MAX);
    window->visible = command != SW_HIDE;
    if (window->visible && !before) {
        if (window == main_window) {
            SDL_ShowWindow(shown);
            SDL_RaiseWindow(shown);
            kit_activate(true);
        }
        send(hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM(width_of(window), height_of(window)));
        InvalidateRect(hwnd, NULL, TRUE);
    }
    changed = true;
    return before;
}

BOOL WINAPI GetClientRect(HWND hwnd, LPRECT rect)
{
    Window *window = window_of(hwnd);
    if (!window) return FALSE;
    *rect = (RECT){0, 0, width_of(window), height_of(window)};
    return TRUE;
}

BOOL WINAPI IsIconic(HWND hwnd) { return window_of(hwnd) && (SDL_GetWindowFlags(shown) & SDL_WINDOW_MINIMIZED) != 0; }
BOOL WINAPI OpenIcon(HWND hwnd) { return window_of(hwnd) && SDL_RestoreWindow(shown); }
/* Only used to find another running copy; macOS already keeps an app to one. */
HWND WINAPI FindWindowA(LPCSTR class_name, LPCSTR title) { (void)class_name, (void)title; return NULL; }
BOOL WINAPI SetWindowPos(HWND hwnd, HWND after, int x, int y, int width, int height, UINT flags)
{
    (void)after;
    const Window *window = window_of(hwnd);
    RECT now;
    if (!window) return FALSE;
    if (window == main_window && !(flags & SWP_NOSIZE)) resize_main(width, height);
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

static WPARAM virtual_key(SDL_Keycode key)
{
    static const struct { SDL_Keycode key; WPARAM code; } keys[] = {
        {SDLK_LEFT, VK_LEFT}, {SDLK_RIGHT, VK_RIGHT}, {SDLK_UP, VK_UP}, {SDLK_DOWN, VK_DOWN}, {SDLK_HOME, VK_HOME},
        {SDLK_END, VK_END}, {SDLK_PAGEUP, VK_PRIOR}, {SDLK_PAGEDOWN, VK_NEXT}, {SDLK_INSERT, VK_INSERT},
        {SDLK_RETURN, VK_RETURN}, {SDLK_KP_ENTER, VK_RETURN}, {SDLK_ESCAPE, VK_ESCAPE}, {SDLK_SPACE, VK_SPACE},
        {SDLK_KP_0, VK_NUMPAD0},
        {SDLK_BACKSPACE, VK_BACK}, {SDLK_TAB, VK_TAB}, {SDLK_DELETE, VK_DELETE}, {SDLK_CAPSLOCK, VK_CAPITAL},
        {SDLK_LSHIFT, VK_LSHIFT}, {SDLK_RSHIFT, VK_RSHIFT}, {SDLK_LCTRL, VK_LCONTROL}, {SDLK_RCTRL, VK_RCONTROL},
        {SDLK_LALT, VK_LMENU}, {SDLK_RALT, VK_RMENU}, {SDLK_PAUSE, VK_PAUSE}, {SDLK_KP_PLUS, VK_ADD},
        {SDLK_KP_MINUS, VK_SUBTRACT}, {SDLK_KP_MULTIPLY, VK_MULTIPLY}, {SDLK_KP_DIVIDE, VK_DIVIDE}, {SDLK_KP_PERIOD, VK_DECIMAL},
        {SDLK_SEMICOLON, VK_OEM_1}, {SDLK_EQUALS, VK_OEM_PLUS}, {SDLK_COMMA, VK_OEM_COMMA}, {SDLK_MINUS, VK_OEM_MINUS},
        {SDLK_PERIOD, VK_OEM_PERIOD}, {SDLK_SLASH, VK_OEM_2}, {SDLK_GRAVE, VK_OEM_3}, {SDLK_LEFTBRACKET, VK_OEM_4},
        {SDLK_BACKSLASH, VK_OEM_5}, {SDLK_RIGHTBRACKET, VK_OEM_6}, {SDLK_APOSTROPHE, VK_OEM_7}};
    for (size_t i = 0; i < SDL_arraysize(keys); ++i) {
        if (keys[i].key == key) return keys[i].code;
    }
    if (key >= SDLK_KP_1 && key <= SDLK_KP_9) return VK_NUMPAD0 + 1 + (key - SDLK_KP_1);
    if (key >= SDLK_F1 && key <= SDLK_F12) return VK_F1 + (key - SDLK_F1);
    if (key >= 'a' && key <= 'z') return key - 'a' + 'A';
    return key >= '0' && key <= '9' ? key : 0;
}

/* The two Enter keys have one code on Windows too, and differ in the scan code. */
static void change_key(SDL_Keycode key, bool down, bool repeat)
{
    enum { NUMPAD_ENTER = 0x9C };
    if (key == SDLK_KP_ENTER) kit_key_at(VK_RETURN, NUMPAD_ENTER, down, repeat);
    else kit_key(virtual_key(key), down, repeat);
}

/* A mouse button's name in the test options, or -1. */
static int button_named(const char *name)
{
    static const char *const names[] = {"Mouse", "Mouse Right", "Mouse Middle", "Mouse 4", "Mouse 5"};
    for (int i = 0; i < (int)SDL_arraysize(names); ++i) {
        if (!strcmp(name, names[i])) return i;
    }
    return -1;
}

static void add_script(Uint64 at, char kind, const char *text)
{
    if (script_count == SCRIPT) {
        fprintf(stderr, "too many test steps: at most %d\n", SCRIPT);
        exit(2);
    }
    int place = script_count++;
    for (; place && script[place - 1].at > at; --place) script[place] = script[place - 1];
    script[place] = (Script){.at = at, .kind = kind};
    snprintf(script[place].text, sizeof script[place].text, "%s", text);
}

int kit_test_option(const char *name, const char *value)
{
    static const struct { const char *name; char kind; } options[] = {
        {"--press", 'k'}, {"--hold", 'h'}, {"--shot", 's'}, {"--quit", 'q'}, {"--mouse", 'm'}, {"--size", 'z'},
        {"--click", 'l'}, {"--right-click", 'r'}, {"--double-click", 'd'}, {"--answer", 'a'},
        {"--wheel", 'w'}, {"--wheel-across", 'x'}, {"--focus", 'f'}, {"--pad", 'p'}};
    enum { TAP = 80 }; /* how long a person holds a key or button; shorter is missed by programs that look now and then */
    char kind = 0, text[sizeof script[0].text], *end;
    for (size_t i = 0; i < SDL_arraysize(options); ++i) {
        if (!strcmp(name, options[i].name)) kind = options[i].kind;
    }
    if (value && !strcmp(name, "--clock") && !strcmp(value, "virtual")) {
        kit_clock_virtual();
        return 2;
    }
    if (!value || !kind) return 0;
    Uint64 at = strtoull(value, &end, 10), length = TAP;
    if (kind != 'q' && *end != ':') return 0;
    /* The program is about to move to its own folder. */
    char *folder = kind == 's' && end[1] != '/' ? SDL_GetCurrentDirectory() : NULL;
    snprintf(text, sizeof text, "%s%s", folder ? folder : "", kind == 'q' ? "" : end + 1);
    SDL_free(folder);
    char *last = kind == 'h' ? strrchr(text, ':') : NULL;
    if (kind == 'h' && !last) last = strrchr(text, ',');
    if (last) *last = 0, length = strtoull(last + 1, NULL, 10), kind = 'k';
    if (last && sscanf(text, "%*d,%d", &(int){0}) == 1) kind = 'l'; /* a place holds the left button there */
    add_script(at, kind, text);
    if (kind == 'k') add_script(at + length, 'u', text);
    if (kind == 'l' || kind == 'r') add_script(at + length, kind == 'l' ? 'L' : 'R', text);
    if (kind == 'd') add_script(at + TAP, 'L', text), add_script(at + TAP * 2, 'l', text), add_script(at + TAP * 3, 'L', text);
    return 2;
}

static void run_script(void)
{
    while (script_next < script_count && script[script_next].at <= kit_ticks()) {
        if (kit_picture_waiting && script[script_next].kind != 'q') return; /* it must show what came before */
        const Script *entry = &script[script_next++];
        int x = 0, y = 0;
        if (entry->kind == 'q') PostMessageA(main_window ? handle_of(main_window) : NULL, WM_CLOSE, 0, 0);
        else if (entry->kind == 'a') kit_script_answer(entry->text);
        else if (entry->kind == 'f') kit_activate(entry->text[0] != '0');
        else if (entry->kind == 'p') kit_test_pad(entry->text);
        else if (entry->kind == 'w') kit_mouse_wheel(SDL_atoi(entry->text));
        else if (entry->kind == 'x') kit_mouse_wheel_across(SDL_atoi(entry->text));
        else if ((entry->kind == 'k' || entry->kind == 'u') && button_named(entry->text) >= 0) kit_mouse_button((UINT)button_named(entry->text), entry->kind == 'k');
        else if (entry->kind == 'k' || entry->kind == 'u') {
            SDL_Keycode pressed = SDL_GetKeyFromName(entry->text), key = kit_settings_key(pressed);
            change_key(key, entry->kind == 'k', false);
            if (entry->kind == 'k' && key == pressed && strlen(entry->text) == 1) kit_text(entry->text);
            if (entry->kind == 'k' && key == pressed && !strcmp(entry->text, "Space")) kit_text(" ");
        } else if (entry->kind == 's' && kit_film_shot && kit_film_shot(entry->text)) {
            fprintf(stderr, "%s: a film\n", entry->text);
        } else if (entry->kind == 's' && !drawing() && kit_take_picture && !shared.over) { /* a program with a dialog open may show no other */
            kit_take_picture(shared.asked = entry->text);
        } else if (entry->kind == 's') {
            save_picture(entry->text);
        } else if (sscanf(entry->text, "%d,%d", &x, &y) == 2) {
            if (entry->kind == 'z') {
                SDL_SetWindowSize(shown, x, y);
                continue;
            }
            kit_mouse_move((POINT){x, y - kit_menu_height()});
            if (entry->kind != 'm') kit_mouse_button(entry->kind == 'r' || entry->kind == 'R', entry->kind == 'l' || entry->kind == 'r' || entry->kind == 'd');
        }
    }
}

static void take_event(const SDL_Event *event)
{
    if (!main_window) return;
    bool about_window = event->type >= SDL_EVENT_WINDOW_FIRST && event->type <= SDL_EVENT_WINDOW_LAST;
    if (about_window && event->window.windowID != SDL_GetWindowID(shown)) return; /* a late word about one that has gone */
    if (about_window) kit_quiet_seen(!(SDL_GetWindowFlags(shown) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)));
    HWND hwnd = handle_of(main_window);
    switch (event->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if (IsWindowEnabled(hwnd)) PostMessageA(hwnd, WM_CLOSE, 0, 0); /* not under an open dialog */
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: /* SDL hides and shows the window for a new renderer: by now it is as it was */
    case SDL_EVENT_WINDOW_FOCUS_LOST: kit_activate((SDL_GetWindowFlags(shown) & SDL_WINDOW_INPUT_FOCUS) != 0); break;
    case SDL_EVENT_WINDOW_MINIMIZED: send(hwnd, WM_SIZE, SIZE_MINIMIZED, 0); break;
    case SDL_EVENT_WINDOW_RESTORED: send(hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM(width_of(main_window), height_of(main_window))); break;
    case SDL_EVENT_WINDOW_RESIZED:
        if (!kit_display_is_open() && !kit_settings_fitted()) kit_place(main_window, 0, 0, event->window.data1, event->window.data2 - kit_menu_height());
        changed = true;
        break;
    case SDL_EVENT_WINDOW_EXPOSED: changed = true; break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        /* Mac laptops have no Pause key: Command and P stands in for it. */
        kit_trace("key", "sdl %s key=0x%x name=%s scan=%u repeat=%d mod=0x%x", event->key.down ? "down" : "up",
            event->key.key, SDL_GetKeyName(event->key.key), event->key.scancode, event->key.repeat, event->key.mod);
        change_key(event->key.mod & SDL_KMOD_GUI && event->key.key == SDLK_P ? SDLK_PAUSE : event->key.key, event->key.down, event->key.repeat);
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
        kit_mouse_wheel_across(event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event->wheel.integer_x : event->wheel.integer_x);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (!SDL_GetWindowRelativeMouseMode(shown)) kit_mouse_move(kit_display_point(event->button.x, event->button.y));
        kit_mouse_button(event->button.button == SDL_BUTTON_LEFT ? 0 : event->button.button == SDL_BUTTON_RIGHT ? 1 : event->button.button == SDL_BUTTON_MIDDLE ? 2 : event->button.button - 1, event->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        break;
    }
}

void kit_pump(void)
{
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
    run_script();
    if (kit_joystick_step) kit_joystick_step();
}

static bool wanted(const MSG *message, HWND hwnd, UINT first, UINT last)
{
    return (!hwnd || message->hwnd == hwnd) && ((!first && !last) || (message->message >= first && message->message <= last));
}

static bool posted_message(MSG *message, HWND hwnd, UINT first, UINT last, bool remove)
{
    DWORD self = GetCurrentThreadId();
    for (unsigned at = queue_head; at != queue_tail; ++at) {
        unsigned index = at % QUEUE;
        if (queue_thread[index] != self || !wanted(&queue[index], hwnd, first, last)) continue;
        *message = queue[index];
        if (!remove) return true;
        if (message->message == WM_INPUT) kit_raw_taken(message->lParam);
        for (; at != queue_head; --at) {
            unsigned to = at % QUEUE, from = (at - 1) % QUEUE;
            queue[to] = queue[from];
            queue_thread[to] = queue_thread[from];
        }
        ++queue_head;
        return true;
    }
    return false;
}
bool kit_posted_message(MSG *message, UINT kind, bool remove) { return posted_message(message, NULL, kind, kind, remove); }

/* The next message in Windows' order: posted ones, quitting, painting, timers. */
static bool next_message(MSG *message, HWND hwnd, UINT first, UINT last, bool remove)
{
    DWORD self = GetCurrentThreadId();
    if (posted_message(message, hwnd, first, last, remove)) return true;
    if (quitting && quitting_thread == self) {
        if (remove) quitting = false, quitting_thread = 0;
        return *message = (MSG){.message = WM_QUIT, .wParam = (WPARAM)quit_code}, true;
    }
    for (int i = 0; i < WINDOWS; ++i) {
        if (!windows[i].used || !windows[i].visible || !windows[i].invalid || windows[i].thread != self) continue;
        *message = (MSG){.hwnd = handle_of(&windows[i]), .message = WM_PAINT};
        if (wanted(message, hwnd, first, last)) return true;
    }
    Uint64 now = kit_ticks();
    for (int i = 0; i < TIMERS; ++i) {
        Timer *timer = &timers[i];
        if (!timer->period || timer->thread != self || timer->due > now) continue;
        *message = (MSG){.hwnd = timer->hwnd, .message = WM_TIMER, .wParam = timer->id, .lParam = (LPARAM)timer->proc};
        if (!wanted(message, hwnd, first, last)) continue;
        if (remove) timer->due = max(timer->due + timer->period, now + 1);
        return true;
    }
    return false;
}

/* The same after the program's hooks have seen it. What one of them keeps for itself is gone. */
static bool hooked_message(MSG *message, HWND hwnd, UINT first, UINT last, bool remove)
{
    while (next_message(message, hwnd, first, last, remove)) {
        if (!kit_message_hooks || message->message == WM_QUIT || kit_message_hooks(message, remove)) return true;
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
    if (script_next < script_count) until = min(until, script[script_next].at);
    if (kit_film_step) until = min(until, now + kit_film_step());
    if (kit_joystick_step) until = min(until, now + kit_joystick_step());
    if (kit_other_threads) until = min(until, now + 1); /* one of them may send a message */
    if (kit_clock_skip_to(until)) return;
    SDL_Event event;
    if (until > now && SDL_WaitEventTimeout(&event, (Sint32)(until - now))) take_event(&event);
}

BOOL WINAPI GetMessageA(LPMSG message, HWND hwnd, UINT first, UINT last)
{
    for (;; wait_message()) {
        kit_quiet_alive();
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
