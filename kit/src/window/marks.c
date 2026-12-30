/* What Windows shows above the windows without its being part of their pictures: the caret where text goes in, and a dragged image. */
#include "window.h"

static struct { HWND hwnd; int x, y, width, height, hidden; } caret;
static UINT blink = 500;

BOOL WINAPI CreateCaret(HWND hwnd, HBITMAP bitmap, int width, int height)
{
    BITMAP about;
    if (!window_of(hwnd)) return SetLastError(ERROR_INVALID_WINDOW_HANDLE), FALSE;
    if ((UINT_PTR)bitmap > 1 && GetObjectA(bitmap, sizeof about, &about)) width = about.bmWidth, height = about.bmHeight;
    caret.hwnd = hwnd, caret.width = max(width, 1), caret.height = max(height, 1), caret.hidden = 1;
    kit_window_changed();
    return TRUE;
}

BOOL WINAPI DestroyCaret(void)
{
    if (!window_of(caret.hwnd)) return SetLastError(ERROR_ACCESS_DENIED), FALSE;
    caret.hwnd = NULL;
    kit_window_changed();
    return TRUE;
}

BOOL WINAPI SetCaretPos(int x, int y) { caret.x = x, caret.y = y, kit_window_changed(); return TRUE; }
BOOL WINAPI GetCaretPos(LPPOINT at) { return at && (*at = (POINT){caret.x, caret.y}, TRUE); }

static BOOL hide(HWND hwnd, int more)
{
    if (!window_of(caret.hwnd) || (hwnd && hwnd != caret.hwnd)) return SetLastError(ERROR_ACCESS_DENIED), FALSE;
    if (more < 0 && !caret.hidden) return TRUE;
    caret.hidden += more; /* hidden as often as shown */
    kit_window_changed();
    return TRUE;
}

BOOL WINAPI ShowCaret(HWND hwnd) { return hide(hwnd, -1); }
BOOL WINAPI HideCaret(HWND hwnd) { return hide(hwnd, 1); }
UINT WINAPI GetCaretBlinkTime(void) { return blink; }
BOOL WINAPI SetCaretBlinkTime(UINT milliseconds) { return blink = milliseconds, TRUE; }

static struct { const uint32_t *pixels; int width, height; POINT at; } image; /* ARGB, the owner's */

void kit_show_drag(const uint32_t *pixels, int width, int height, POINT at)
{
    image.pixels = pixels, image.width = width, image.height = height, image.at = at;
    kit_window_changed();
}

/* The caret does not blink here: it only turns the colours under it round. */
void kit_draw_marks(SDL_Surface *picture, int top)
{
    const Window *window = window_of(caret.hwnd);
    for (int i = 0; window && !caret.hidden && IsWindowVisible(caret.hwnd) && i < caret.width * caret.height; ++i) {
        POINT at = {caret.x + i % caret.width, caret.y + i / caret.width}, origin = kit_origin(window);
        if (at.x < 0 || at.y < 0 || at.x >= width_of(window) || at.y >= height_of(window)) continue;
        at.x += origin.x, at.y += origin.y + top;
        if (at.x >= 0 && at.y >= 0 && at.x < picture->w && at.y < picture->h) ((uint32_t *)(void *)((uint8_t *)picture->pixels + at.y * picture->pitch))[at.x] ^= 0xffffff;
    }
    for (int i = 0; image.pixels && i < image.width * image.height; ++i) {
        POINT at = {image.at.x + i % image.width, image.at.y + i / image.width + top};
        if (at.x < 0 || at.y < 0 || at.x >= picture->w || at.y >= picture->h || !(image.pixels[i] >> 24)) continue;
        uint32_t *out = (uint32_t *)(void *)((uint8_t *)picture->pixels + at.y * picture->pitch) + at.x;
        *out = ((*out & 0xfefefe) >> 1) + ((image.pixels[i] & 0xfefefe) >> 1); /* Windows lets the ground show through */
    }
}
