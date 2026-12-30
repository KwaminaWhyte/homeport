/* Telling a window that the mouse has left it, or has rested on it: TrackMouseEvent. Each question is answered once. */
#include "window.h"
#include "clock.h"

#include <stdlib.h>

enum { HOVER_MS = 400, HOVER_ROOM = 4 }; /* SPI_GETMOUSEHOVERTIME and its width and height, as Windows sets them */

static TRACKMOUSEEVENT asked;
static UINT_PTR timer;
static POINT rested;
static Uint64 since;

static void stop(DWORD flags)
{
    asked.dwFlags &= ~flags;
    if (!(asked.dwFlags & TME_HOVER) && timer) KillTimer(NULL, timer), timer = 0;
}

static void rest(void)
{
    GetCursorPos(&rested);
    since = kit_ticks();
}

static void CALLBACK look(HWND hwnd, UINT message, UINT_PTR id, DWORD time)
{
    (void)hwnd, (void)message, (void)id, (void)time;
    if (!(asked.dwFlags & TME_HOVER) || kit_ticks() - since < asked.dwHoverTime) return;
    POINT at = rested;
    HWND window = asked.hwndTrack;
    stop(TME_HOVER);
    ScreenToClient(window, &at);
    PostMessageA(window, WM_MOUSEHOVER, kit_held_keys(), MAKELPARAM(at.x, at.y));
}

void kit_mouse_over(HWND hwnd)
{
    kit_tips_mouse(hwnd);
    if (!asked.dwFlags) return;
    if (!window_of(asked.hwndTrack)) return stop(~0u);
    if (hwnd != asked.hwndTrack) {
        if (asked.dwFlags & TME_LEAVE) PostMessageA(asked.hwndTrack, WM_MOUSELEAVE, 0, 0);
        return stop(~0u);
    }
    POINT now;
    GetCursorPos(&now);
    if (abs(now.x - rested.x) > HOVER_ROOM / 2 || abs(now.y - rested.y) > HOVER_ROOM / 2) rest();
}

/* The frame of a window has no mouse of its own here, so what a program asks about it never happens. */
BOOL WINAPI TrackMouseEvent(LPTRACKMOUSEEVENT track)
{
    if (!track || track->cbSize != sizeof *track) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    if (track->dwFlags & TME_QUERY) {
        *track = asked, track->cbSize = sizeof *track;
        if (!asked.dwFlags) track->hwndTrack = NULL, track->dwHoverTime = 0;
        return TRUE;
    }
    if (!window_of(track->hwndTrack)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    DWORD wanted = track->dwFlags & (TME_HOVER | TME_LEAVE);
    if (track->dwFlags & TME_CANCEL) {
        if (track->hwndTrack == asked.hwndTrack) stop(wanted);
        return TRUE;
    }
    if (track->dwFlags & TME_NONCLIENT || !wanted) return TRUE;
    POINT at;
    GetCursorPos(&at);
    HWND over = GetCapture() ? GetCapture() : WindowFromPoint(at);
    if (over != track->hwndTrack) { /* it has left already */
        if (wanted & TME_LEAVE) PostMessageA(track->hwndTrack, WM_MOUSELEAVE, 0, 0);
        return TRUE;
    }
    if (asked.hwndTrack != track->hwndTrack) stop(~0u);
    asked.hwndTrack = track->hwndTrack, asked.dwFlags |= wanted;
    if (wanted & TME_HOVER) {
        asked.dwHoverTime = !track->dwHoverTime || track->dwHoverTime == HOVER_DEFAULT ? HOVER_MS : track->dwHoverTime;
        rest();
        if (!timer) timer = SetTimer(NULL, 0, 20, look);
    }
    return TRUE;
}
