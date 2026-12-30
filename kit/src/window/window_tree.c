/* The windows among themselves: who covers whom, who belongs to whom, and ways through all of them. */
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

int kit_in_order(Window **list)
{
    int count = 0;
    for (int i = 0; i < WINDOWS; ++i) {
        Window *window = &kit_windows[i];
        if (!window->used) continue;
        int at = count++;
        for (; at && list[at - 1]->level > window->level; --at) list[at] = list[at - 1];
        list[at] = window;
    }
    return count;
}

/* The highest and lowest level there is. */
static int extreme(bool top)
{
    int found = 0;
    for (int i = 0; i < WINDOWS; ++i) {
        if (kit_windows[i].used) found = top ? max(found, kit_windows[i].level) : min(found, kit_windows[i].level);
    }
    return found;
}

/* What a window owns goes up with it. */
void kit_put_on_top(Window *window)
{
    window->level = extreme(true) + 1;
    Window *order[WINDOWS];
    int count = is_child(window) ? 0 : kit_in_order(order);
    for (int i = 0; i < count; ++i) {
        if (order[i] != window && !is_child(order[i]) && order[i]->parent == handle_of(window)) kit_put_on_top(order[i]);
    }
}

void kit_put_after(Window *window, HWND after)
{
    const Window *above = window_of(after);
    kit_window_changed();
    window->placed = true;
    if (above == window) return;
    if (after == HWND_BOTTOM) window->level = extreme(false) - 1;
    else if (!above) kit_put_on_top(window);
    else {
        int level = above->level;
        for (int i = 0; i < WINDOWS; ++i) {
            if (kit_windows[i].used && &kit_windows[i] != window && kit_windows[i].level < level) kit_windows[i].level -= 1;
        }
        window->level = level - 1;
    }
}

/* The windows of one parent, or those with none, the first one first. Windows counts from the top, where the controls of a dialog
 * stand in the order in which they were made. Here the later one is drawn over the earlier, which is what shows on Windows too
 * when each draws in its turn: so levels only count once the program has given one. */
static int siblings(HWND parent, bool child, Window **list)
{
    Window *order[WINDOWS];
    int all = kit_in_order(order), count = 0;
    bool placed = !child;
    for (int i = 0; i < all; ++i) {
        if (is_child(order[i]) != child || (child && order[i]->parent != parent)) continue;
        placed |= order[i]->placed;
        list[count++] = order[i];
    }
    for (int i = 0; placed && i < count / 2; ++i) {
        Window *other = list[i];
        list[i] = list[count - 1 - i], list[count - 1 - i] = other;
    }
    return count;
}

/* Windows takes the windows of a thread away with it. */
void kit_thread_ended(DWORD thread)
{
    for (int i = 0; i < WINDOWS; ++i) {
        if (kit_windows[i].used && kit_windows[i].thread == thread) DestroyWindow(handle_of(&kit_windows[i]));
    }
    kit_queue_forget_thread(thread);
}

HWND WINAPI GetWindow(HWND hwnd, UINT which)
{
    const Window *window = window_of(hwnd);
    Window *list[WINDOWS];
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), NULL;
    if (which == GW_OWNER) return is_child(window) ? NULL : window->parent;
    if (which == GW_CHILD) return siblings(hwnd, true, list) ? handle_of(list[0]) : NULL;
    int count = siblings(window->parent, is_child(window), list), at = 0;
    while (at < count && list[at] != window) ++at;
    if (which == GW_HWNDFIRST) at = 0;
    else if (which == GW_HWNDLAST) at = count - 1;
    else if (which == GW_HWNDNEXT) ++at;
    else if (which == GW_HWNDPREV) --at;
    else return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    return at >= 0 && at < count ? handle_of(list[at]) : NULL;
}

HWND WINAPI GetTopWindow(HWND hwnd)
{
    Window *list[WINDOWS];
    if (hwnd) return GetWindow(hwnd, GW_CHILD);
    return siblings(NULL, false, list) ? handle_of(list[0]) : NULL;
}

HWND WINAPI GetAncestor(HWND hwnd, UINT which)
{
    const Window *window = window_of(hwnd);
    if (!window) return NULL;
    if (which == GA_PARENT) return is_child(window) ? window->parent : NULL;
    while (window_of(window->parent) && (is_child(window) || which == GA_ROOTOWNER)) window = window_of(window->parent);
    return handle_of(window);
}

BOOL WINAPI IsChild(HWND parent, HWND hwnd)
{
    const Window *window = window_of(hwnd);
    while (window && is_child(window)) {
        if (window->parent == parent) return TRUE;
        window = window_of(window->parent);
    }
    return FALSE;
}

/* A child gets a place in its new parent; one that is not a child keeps its place on the screen and only gets another owner. */
HWND WINAPI SetParent(HWND hwnd, HWND parent)
{
    Window *window = window_of(hwnd);
    if (!window || (parent && !window_of(parent))) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), NULL;
    if (parent == hwnd || IsChild(hwnd, parent)) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    HWND before = window->parent;
    window->parent = parent;
    kit_put_on_top(window);
    kit_window_changed();
    return before;
}

BOOL WINAPI BringWindowToTop(HWND hwnd)
{
    Window *window = window_of(hwnd);
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    kit_put_after(window, HWND_TOP);
    return TRUE;
}

/* The program is told at once, as on Windows. The Mac's window follows, and its own word about it changes nothing more. */
void kit_make_small(Window *window, bool small)
{
    if (window->small == small) return;
    window->small = small;
    if (window == kit_main_window()) small ? SDL_MinimizeWindow(kit_shown()) : SDL_RestoreWindow(kit_shown());
    if (small) SendMessageA(handle_of(window), WM_SIZE, SIZE_MINIMIZED, 0);
    else SendMessageA(handle_of(window), WM_SIZE, window->zoomed ? SIZE_MAXIMIZED : SIZE_RESTORED, MAKELPARAM(width_of(window), height_of(window)));
}
BOOL WINAPI IsIconic(HWND hwnd) { return window_of(hwnd) && window_of(hwnd)->small; }
BOOL WINAPI OpenIcon(HWND hwnd)
{
    if (!window_of(hwnd)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    ShowWindow(hwnd, SW_RESTORE);
    return TRUE;
}

BOOL WINAPI CloseWindow(HWND hwnd) /* which makes it small and does not close it */
{
    if (!window_of(hwnd)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    ShowWindow(hwnd, SW_MINIMIZE);
    return TRUE;
}

BOOL WINAPI IsZoomed(HWND hwnd) { return window_of(hwnd) && window_of(hwnd)->zoomed; }
BOOL WINAPI IsWindowUnicode(HWND hwnd) { (void)hwnd; return FALSE; }

/* The program is told of the windows that there were at the start, and may destroy any of them on the way. */
static bool tell(HWND *list, int count, WNDENUMPROC proc, LPARAM lparam)
{
    for (int i = 0; i < count; ++i) {
        if (IsWindow(list[i]) && !proc(list[i], lparam)) return false;
    }
    return true;
}

static int below(HWND parent, HWND *out, int count)
{
    Window *list[WINDOWS];
    int own = siblings(parent, true, list);
    for (int i = 0; i < own && count < WINDOWS; ++i) {
        out[count++] = handle_of(list[i]);
        count = below(handle_of(list[i]), out, count);
    }
    return count;
}

DWORD WINAPI GetWindowThreadProcessId(HWND hwnd, LPDWORD process)
{
    Window *window = window_of(hwnd);
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), 0;
    if (process) *process = GetCurrentProcessId();
    return window->thread;
}
BOOL WINAPI EnumThreadWindows(DWORD thread, WNDENUMPROC proc, LPARAM lparam)
{
    Window *list[WINDOWS];
    HWND found[WINDOWS];
    int all = siblings(NULL, false, list), count = 0;
    for (int i = 0; i < all; ++i) {
        if (!thread || list[i]->thread == thread) found[count++] = handle_of(list[i]);
    }
    return tell(found, count, proc, lparam);
}

BOOL WINAPI EnumWindows(WNDENUMPROC proc, LPARAM lparam) { return EnumThreadWindows(0, proc, lparam); }

BOOL WINAPI EnumChildWindows(HWND parent, WNDENUMPROC proc, LPARAM lparam)
{
    HWND found[WINDOWS];
    if (!parent) return EnumWindows(proc, lparam);
    tell(found, below(parent, found, 0), proc, lparam);
    return TRUE;
}

/* Only this program's windows are on the screen, as far as it can see. */
HWND WINAPI FindWindowExA(HWND parent, HWND after, LPCSTR class_name, LPCSTR title)
{
    Window *list[WINDOWS];
    int count = siblings(parent, parent != NULL, list), at = 0;
    while (after && at < count && handle_of(list[at]) != after) ++at;
    if (after) ++at;
    const WNDCLASSA *class = class_name && IS_INTRESOURCE(class_name) ? kit_find_class(class_name) : NULL;
    for (; at < count; ++at) {
        if (class ? list[at]->class != class : class_name && strcasecmp(list[at]->class->lpszClassName, class_name)) continue;
        if (!title || !strcasecmp(title, list[at]->text ? list[at]->text : "")) return handle_of(list[at]);
    }
    return NULL;
}

HWND WINAPI FindWindowA(LPCSTR class_name, LPCSTR title) { return FindWindowExA(NULL, NULL, class_name, title); }

HWND WINAPI ChildWindowFromPointEx(HWND parent, POINT at, UINT flags)
{
    const Window *window = window_of(parent);
    Window *order[WINDOWS];
    if (!window || at.x < 0 || at.y < 0 || at.x >= width_of(window) || at.y >= height_of(window)) return NULL;
    for (int i = kit_in_order(order) - 1; i >= 0; --i) {
        const Window *child = order[i];
        if (!is_child(child) || child->parent != parent || !PtInRect(&child->place, at)) continue;
        if ((flags & CWP_SKIPINVISIBLE && !child->visible) || (flags & CWP_SKIPDISABLED && child->style & WS_DISABLED) ||
            (flags & CWP_SKIPTRANSPARENT && child->ex_style & WS_EX_TRANSPARENT)) continue;
        return handle_of(child);
    }
    return parent;
}

HWND WINAPI ChildWindowFromPoint(HWND parent, POINT at) { return ChildWindowFromPointEx(parent, at, CWP_ALL); }

/* Those that were hidden this way come back, and no others. */
BOOL WINAPI ShowOwnedPopups(HWND owner, BOOL show)
{
    static bool hidden[WINDOWS];
    if (!window_of(owner)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    for (int i = 0; i < WINDOWS; ++i) {
        const Window *window = &kit_windows[i];
        if (!window->used || is_child(window) || window->parent != owner) continue;
        if (!show && window->visible) hidden[i] = true, ShowWindow(handle_of(window), SW_HIDE);
        else if (show && hidden[i]) hidden[i] = false, ShowWindow(handle_of(window), SW_SHOWNA);
    }
    return TRUE;
}

/* Places for several windows at once */

typedef struct Move { HWND hwnd, after; int x, y, width, height; UINT flags; struct Move *next; } Move;
typedef struct Moves { Move *first, **last; } Moves;

HDWP WINAPI BeginDeferWindowPos(int count)
{
    Moves *list = count < 0 ? NULL : calloc(1, sizeof *list);
    if (list) list->last = &list->first;
    return list;
}

HDWP WINAPI DeferWindowPos(HDWP moves, HWND hwnd, HWND after, int x, int y, int width, int height, UINT flags)
{
    Moves *list = moves;
    Move *move = list && window_of(hwnd) ? malloc(sizeof *move) : NULL;
    if (!move) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), NULL;
    *move = (Move){hwnd, after, x, y, width, height, flags, NULL};
    *list->last = move, list->last = &move->next;
    return list;
}

BOOL WINAPI EndDeferWindowPos(HDWP moves)
{
    Moves *list = moves;
    bool done = list != NULL;
    for (Move *move = list ? list->first : NULL, *next; move; move = next) {
        next = move->next;
        done &= SetWindowPos(move->hwnd, move->after, move->x, move->y, move->width, move->height, move->flags) != 0;
        free(move);
    }
    free(list);
    return done;
}

/* The last message that was taken */

static struct { DWORD time; POINT at; } last;
void kit_note_message(const MSG *message) { last.time = message->time, last.at = message->pt; }
DWORD WINAPI GetMessageTime(void) { return last.time; }
DWORD WINAPI GetMessagePos(void) { return (DWORD)MAKELONG(last.at.x, last.at.y); }

/* Shapes and drawing contexts */

/* The window keeps the region. The one that the Mac shows is a rectangle all the same. */
int WINAPI SetWindowRgn(HWND hwnd, HRGN region, BOOL redraw)
{
    Window *window = window_of(hwnd);
    if (!window) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), 0;
    if (region && window == kit_main_window()) kit_trace("window region", "the main window stays a rectangle");
    if (window->shape && window->shape != region) DeleteObject(window->shape);
    window->shape = region;
    kit_window_changed();
    if (redraw) InvalidateRect(hwnd, NULL, TRUE);
    return 1;
}

int WINAPI GetWindowRgn(HWND hwnd, HRGN region)
{
    const Window *window = window_of(hwnd);
    return window && window->shape ? CombineRgn(region, window->shape, NULL, RGN_COPY) : ERROR;
}

BOOL WINAPI ValidateRgn(HWND hwnd, HRGN region)
{
    RECT box;
    if (region) GetRgnBox(region, &box);
    return ValidateRect(hwnd, region ? &box : NULL);
}

/* What must be painted again is one rectangle here, so all around the region is too. */
BOOL WINAPI InvalidateRgn(HWND hwnd, HRGN region, BOOL erase)
{
    RECT box;
    if (region) GetRgnBox(region, &box);
    return InvalidateRect(hwnd, region ? &box : NULL, erase);
}
int WINAPI ExcludeUpdateRgn(HDC dc, HWND hwnd)
{
    RECT box;
    if (!GetUpdateRect(hwnd, &box, FALSE)) return GetClipBox(dc, &box);
    return ExcludeClipRect(dc, box.left, box.top, box.right, box.bottom);
}

/* A window has one drawing context: there is no other that a region could be for. */
HDC WINAPI GetDCEx(HWND hwnd, HRGN clip, DWORD flags)
{
    enum { DCX_EXCLUDERGN = 0x40, DCX_INTERSECTRGN = 0x80 };
    HDC dc = GetDC(hwnd);
    if (dc && clip && flags & (DCX_EXCLUDERGN | DCX_INTERSECTRGN)) ExtSelectClipRgn(dc, clip, flags & DCX_EXCLUDERGN ? RGN_DIFF : RGN_AND);
    return dc;
}

HWND WINAPI WindowFromDC(HDC dc)
{
    for (int i = 0; dc && i < WINDOWS; ++i) {
        if (kit_windows[i].used && kit_windows[i].dc == dc) return handle_of(&kit_windows[i]);
    }
    return NULL;
}

/* MDI: the class of the window that holds the documents is not here, so there are none to look after. */

LRESULT WINAPI DefFrameProcA(HWND hwnd, HWND client, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_SIZE && window_of(client)) return MoveWindow(client, 0, 0, LOWORD(lparam), HIWORD(lparam), TRUE), 0;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

LRESULT WINAPI DefMDIChildProcA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }
BOOL WINAPI TranslateMDISysAccel(HWND client, LPMSG message) { (void)client, (void)message; return FALSE; }
LRESULT WINAPI DefDlgProcA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return kit_dialog_proc(hwnd, message, wparam, lparam); }
