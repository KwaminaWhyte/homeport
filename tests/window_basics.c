#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-window-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static UINT seen[64];
static int seen_count;
static int cookie;

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (seen_count < 64) seen[seen_count++] = message;
    if (message == WM_CREATE) {
        const CREATESTRUCTA *create = (const CREATESTRUCTA *)lparam;
        CHECK(create && create->lpCreateParams == &cookie && create->cx == 406);
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int place_of(UINT message)
{
    for (int i = 0; i < seen_count; ++i) {
        if (seen[i] == message) return i;
    }
    return -1;
}

int main(void)
{
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    WNDCLASSEXA class = {.cbSize = sizeof class, .style = CS_OWNDC, .lpfnWndProc = proc, .lpszClassName = "test",
                         .hbrBackground = GetStockObject(BLACK_BRUSH)};
    CHECK(RegisterClassExA(&class));
    HWND hwnd = CreateWindowExA(0, "test", "test", WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 406, 525, NULL,
                                NULL, NULL, &cookie);
    CHECK(hwnd);
    RECT client;
    CHECK(GetClientRect(hwnd, &client) && client.right == 400 && client.bottom == 500);
    RECT outer = {0, 0, 640, 480};
    CHECK(AdjustWindowRect(&outer, WS_OVERLAPPEDWINDOW, TRUE) && outer.left == -4 && outer.top == -42 && outer.right == 644);

    /* DefWindowProc gives an activated window the keyboard. */
    seen_count = 0;
    ShowWindow(hwnd, SW_SHOW);
    CHECK(GetFocus() == hwnd && place_of(WM_ACTIVATE) >= 0 && place_of(WM_SETFOCUS) > place_of(WM_ACTIVATE));

    /* A page of 25-pixel cells counted up from the bottom edge. */
    HDC dc = GetDC(hwnd);
    SetMapMode(dc, MM_ISOTROPIC);
    SetViewportExtEx(dc, 25, 25, NULL);
    SetWindowExtEx(dc, 1, -1, NULL);
    SetViewportOrgEx(dc, 0, 500, NULL);
    POINT cell = {2, 3}, origin;
    CHECK(LPtoDP(dc, &cell, 1) && cell.x == 50 && cell.y == 425);
    CHECK(GetViewportOrgEx(dc, &origin) && origin.y == 500);
    BITMAP bitmap;
    CHECK(GetObjectA(GetCurrentObject(dc, OBJ_BITMAP), sizeof bitmap, &bitmap) == sizeof bitmap && bitmap.bmHeight == 500);
    const DWORD *pixels = bitmap.bmBits;
    RECT block = {0, 0, 1, 1};
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    FillRect(dc, &block, red);
    DeleteObject(red);
    CHECK((pixels[499 * bitmap.bmWidth] & 0xffffff) == 0xff0000 && !(pixels[474 * bitmap.bmWidth] & 0xffffff));
    /* Erasing covers the pixels asked for, not the same numbers in cells. */
    RECT corner = {0, 490, 10, 500};
    PAINTSTRUCT paint;
    BeginPaint(hwnd, &paint);
    EndPaint(hwnd, &paint);
    FillRect(dc, &block, GetStockObject(WHITE_BRUSH));
    InvalidateRect(hwnd, &corner, TRUE);
    BeginPaint(hwnd, &paint);
    EndPaint(hwnd, &paint);
    CHECK(!(pixels[495 * bitmap.bmWidth + 5] & 0xffffff) && (pixels[495 * bitmap.bmWidth + 15] & 0xffffff));
    /* A stock font is not stretched by the mapping mode: the text stays within a few cells. */
    FillRect(dc, &block, GetStockObject(BLACK_BRUSH));
    SetTextColor(dc, RGB(255, 255, 255)), SetBkMode(dc, TRANSPARENT);
    TextOutA(dc, 2, 19, "Hi", 2);
    int lit = 0, lowest = 0;
    for (int i = 0; i < 400 * 500; ++i) {
        if (pixels[i] & 0xffffff) ++lit, lowest = i / 400;
    }
    CHECK(lit > 20 && lowest < 45);

    /* Where Windows would have the window's border and title, around a client area at 0,0. */
    HWND framed = CreateWindowExA(0, "test", "", WS_CHILD | WS_VISIBLE, 10, 20, 406, 60, hwnd, NULL, NULL, &cookie);
    RECT place;
    WINDOWPLACEMENT placement = {.length = sizeof placement};
    CHECK(GetWindowRect(hwnd, &place) && place.right - place.left == 406 && place.bottom - place.top == 525 && place.left == -3 && place.bottom == 503);
    CHECK(GetWindowPlacement(hwnd, &placement) && EqualRect(&placement.rcNormalPosition, &place) && placement.showCmd == SW_SHOWNORMAL);
    placement.length = 1;
    CHECK(!GetWindowPlacement(hwnd, &placement));
    CHECK(SetWindowPos(framed, NULL, 30, 40, 0, 0, SWP_NOSIZE | SWP_NOZORDER) && GetWindowRect(framed, &place) && place.left == 30 && place.top == 40 && place.right == 436);
    CHECK(SetWindowPos(framed, NULL, 0, 0, 50, 10, SWP_NOMOVE) && GetWindowRect(framed, &place) && place.left == 30 && place.right == 80 && place.bottom == 50);
    CHECK(SetWindowPos(framed, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_HIDEWINDOW) && !IsWindowVisible(framed));
    DestroyWindow(framed);
    /* A window that waits for a dialog keeps its picture. */
    BeginPaint(hwnd, &paint);
    EndPaint(hwnd, &paint);
    EnableWindow(hwnd, FALSE), EnableWindow(hwnd, TRUE);
    MSG message;
    CHECK(!PeekMessageA(&message, hwnd, WM_PAINT, WM_PAINT, PM_NOREMOVE));

    SetFocus(hwnd);

    /* The keyboard is taken away before the window is told it is going. */
    seen_count = 0;
    DestroyWindow(hwnd);
    CHECK(place_of(WM_KILLFOCUS) >= 0 && place_of(WM_KILLFOCUS) < place_of(WM_DESTROY));
    CHECK(!GetFocus());
    SDL_Quit();
    return failures != 0;
}
