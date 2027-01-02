/* The windows that Direct3D 8 and later draw on, and which of them the player is to see. */
#include "direct_windows.h"

static HWND drawn_on[8];

static const Window *top_of(HWND hwnd)
{
    const Window *window = hwnd ? window_of(hwnd) : NULL;
    while (window && is_child(window)) window = window_of(window->parent);
    return window;
}

void kit_direct_add(HWND hwnd)
{
    int at = 0;
    while (at < (int)SDL_arraysize(drawn_on) - 1 && drawn_on[at] && drawn_on[at] != hwnd) ++at;
    drawn_on[at] = hwnd;
}

bool kit_direct_gone(HWND hwnd)
{
    int left = 0, found = 0;
    for (int i = 0; i < (int)SDL_arraysize(drawn_on); ++i) {
        if (hwnd && drawn_on[i] == hwnd) drawn_on[i] = NULL, ++found;
        else left += drawn_on[i] != NULL;
    }
    return found && !left;
}

static bool is_drawn_on(const Window *window)
{
    for (int i = 0; i < (int)SDL_arraysize(drawn_on); ++i) if (window && top_of(drawn_on[i]) == window) return true;
    return false;
}

int kit_direct_above(Window *const *order, int count)
{
    for (int i = count; i > 0; --i) if (is_drawn_on(order[i - 1])) return i;
    return count;
}

Window *kit_direct_next(const Window *main)
{
    Window *order[WINDOWS];
    if (!main || is_drawn_on(main)) return NULL;
    for (int i = kit_in_order(order) - 1; i >= 0; --i) {
        if (order[i] == main && main->visible) return NULL; /* it covers the rest */
        if (order[i]->visible && !order[i]->empty && is_drawn_on(order[i])) return order[i];
    }
    return NULL;
}
