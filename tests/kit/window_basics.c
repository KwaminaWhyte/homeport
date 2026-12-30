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

static char order[16];
static int hook_code;
static HHOOK first_hook, second_hook;
static LRESULT CALLBACK older_key(int code, WPARAM wparam, LPARAM lparam)
{
    (void)code, (void)lparam;
    strcat(order, "a");
    return wparam == 'X'; /* X is kept from the program */
}
static LRESULT CALLBACK newer_key(int code, WPARAM wparam, LPARAM lparam)
{
    hook_code = code;
    strcat(order, "b");
    return CallNextHookEx(second_hook, code, wparam, lparam);
}
static LRESULT CALLBACK change_message(int code, WPARAM wparam, LPARAM lparam)
{
    MSG *message = (MSG *)lparam;
    if (code == HC_ACTION && wparam == PM_REMOVE && message->message == WM_USER) message->wParam += 1;
    return 0;
}

/* A program's own dialog: a second window that it shows itself has the keyboard until it goes. */
static void beside(HWND hwnd)
{
    WNDCLASSA type = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "beside"};
    RegisterClassA(&type);
    HWND dialog = CreateWindowExA(0, "beside", "Really?", WS_POPUP | WS_CAPTION, 10, 10, 100, 50, hwnd, NULL, NULL, NULL);
    HWND button = CreateWindowExA(0, "beside", "Yes", WS_CHILD | WS_VISIBLE, 0, 0, 20, 10, dialog, NULL, NULL, NULL);
    seen_count = 0;
    ShowWindow(dialog, SW_SHOWNOACTIVATE);
    CHECK(GetFocus() == hwnd && place_of(WM_ACTIVATE) < 0);
    ShowWindow(dialog, SW_HIDE);
    EnableWindow(hwnd, FALSE);
    ShowWindow(dialog, SW_SHOWNORMAL);
    CHECK(GetFocus() == dialog && GetActiveWindow() == dialog && place_of(WM_ACTIVATE) >= 0 && place_of(WM_KILLFOCUS) >= 0);
    SetFocus(button);
    seen_count = 0;
    EnableWindow(hwnd, TRUE);
    ShowWindow(dialog, SW_HIDE);
    CHECK(GetFocus() == hwnd && place_of(WM_ACTIVATE) >= 0 && place_of(WM_SETFOCUS) > place_of(WM_ACTIVATE));
    ShowWindow(dialog, SW_SHOW);
    SetFocus(button);
    DestroyWindow(dialog);
    CHECK(GetFocus() == hwnd && GetActiveWindow() == hwnd);
}

/* Keyboard hooks run newest first and may keep a key; a message hook may change what the program gets. */
static void hooks(HWND hwnd)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) { }
    first_hook = SetWindowsHookExA(WH_KEYBOARD, older_key, NULL, GetCurrentThreadId());
    second_hook = SetWindowsHookExA(WH_KEYBOARD, newer_key, NULL, GetCurrentThreadId());
    HHOOK third = SetWindowsHookExA(WH_GETMESSAGE, change_message, NULL, GetCurrentThreadId());
    CHECK(first_hook && second_hook && third);
    PostMessageA(hwnd, WM_KEYDOWN, 'A', 1);
    CHECK(PeekMessageA(&message, hwnd, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE) && hook_code == HC_NOREMOVE);
    CHECK(PeekMessageA(&message, hwnd, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE) && hook_code == HC_ACTION && message.wParam == 'A');
    CHECK(!strcmp(order, "baba"));
    PostMessageA(hwnd, WM_KEYDOWN, 'X', 1);
    CHECK(!PeekMessageA(&message, hwnd, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE));
    PostMessageA(hwnd, WM_USER, 4, 0);
    CHECK(PeekMessageA(&message, hwnd, WM_USER, WM_USER, PM_REMOVE) && message.wParam == 5);
    CHECK(UnhookWindowsHookEx(first_hook) && UnhookWindowsHookEx(second_hook) && UnhookWindowsHookEx(third) && !UnhookWindowsHookEx(third));
    PostMessageA(hwnd, WM_KEYDOWN, 'X', 1);
    CHECK(PeekMessageA(&message, hwnd, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE) && strlen(order) == 6);
}

/* A button in a group, which lets the mouse through itself. */
static void inside_a_group(HWND hwnd)
{
    HWND group = CreateWindowExA(0, "Button", "", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 40, 40, 80, 60, hwnd, NULL, NULL, NULL);
    HWND button = CreateWindowExA(0, "Button", "", WS_CHILD | WS_VISIBLE, 10, 10, 30, 20, group, NULL, NULL, NULL);
    CHECK(WindowFromPoint((POINT){55, 55}) == button && WindowFromPoint((POINT){110, 90}) == hwnd);
    DestroyWindow(group);
}

/* A program that destroys its window again when it hears that it goes. */
static LRESULT CALLBACK twice(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DESTROY && !GetWindowLongPtrA(hwnd, GWLP_USERDATA)) SetWindowLongPtrA(hwnd, GWLP_USERDATA, 1), DestroyWindow(hwnd);
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static void destroyed_twice(void)
{
    WNDCLASSA info = {.lpfnWndProc = twice, .lpszClassName = "twice", .cbWndExtra = 8};
    RegisterClassA(&info);
    HWND hwnd = CreateWindowExA(0, "twice", "a title", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    CHECK(DestroyWindow(hwnd) && !IsWindow(hwnd));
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
    CHECK(GetMapMode(dc) == MM_TEXT);
    SetMapMode(dc, MM_ISOTROPIC);
    CHECK(GetMapMode(dc) == MM_ISOTROPIC && !GetMapMode(NULL));
    SetViewportExtEx(dc, 25, 25, NULL);
    SetWindowExtEx(dc, 1, -1, NULL);
    SetViewportOrgEx(dc, 0, 500, NULL);
    CHECK(GetMapMode(dc) == MM_ISOTROPIC); /* and asking changes nothing */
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
    placement.length = sizeof placement + sizeof(RECT);
    CHECK(GetWindowPlacement(hwnd, &placement) && SetWindowPlacement(hwnd, &placement));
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

    /* Only what is asked for is drawn again. */
    CHECK(DrawMenuBar(hwnd) && RedrawWindow(hwnd, NULL, NULL, RDW_FRAME) && !PeekMessageA(&message, hwnd, WM_PAINT, WM_PAINT, PM_NOREMOVE));
    CHECK(RedrawWindow(hwnd, NULL, NULL, RDW_INTERNALPAINT) && PeekMessageA(&message, hwnd, WM_PAINT, WM_PAINT, PM_NOREMOVE));
    BeginPaint(hwnd, &paint);
    CHECK(IsRectEmpty(&paint.rcPaint));
    /* That stays asked for until the message is taken, once: winit asks for the next while it paints. */
    CHECK(PeekMessageA(&message, hwnd, WM_PAINT, WM_PAINT, PM_REMOVE) && !PeekMessageA(&message, hwnd, WM_PAINT, WM_PAINT, PM_NOREMOVE));
    CHECK(RedrawWindow(hwnd, NULL, NULL, RDW_INTERNALPAINT) && RedrawWindow(hwnd, NULL, NULL, RDW_NOINTERNALPAINT) && !PeekMessageA(&message, hwnd, WM_PAINT, WM_PAINT, PM_NOREMOVE));
    CHECK(RedrawWindow(hwnd, &(RECT){5, 6, 7, 8}, NULL, RDW_INVALIDATE) && PeekMessageA(&message, hwnd, WM_PAINT, WM_PAINT, PM_NOREMOVE));
    BeginPaint(hwnd, &paint);
    CHECK(paint.rcPaint.left == 5 && paint.rcPaint.bottom == 8);
    CHECK(RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE) && RedrawWindow(hwnd, NULL, NULL, RDW_VALIDATE) && !PeekMessageA(&message, hwnd, WM_PAINT, WM_PAINT, PM_NOREMOVE));

    /* -1 asks for what was sent to the thread, and not to a window. */
    PostMessageA(hwnd, WM_USER + 7, 1, 0), PostThreadMessageA(GetCurrentThreadId(), WM_USER + 7, 2, 0);
    CHECK(PeekMessageA(&message, (HWND)-1, WM_USER + 7, WM_USER + 7, PM_REMOVE) && !message.hwnd && message.wParam == 2);
    CHECK(!PeekMessageA(&message, (HWND)-1, WM_USER + 7, WM_USER + 7, PM_REMOVE) && PeekMessageA(&message, hwnd, WM_USER + 7, WM_USER + 7, PM_REMOVE) && message.wParam == 1);

    /* A window shows when its style says so. */
    WNDCLASSA quiet = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "quiet"};
    HWND styled = RegisterClassA(&quiet) ? CreateWindowExA(WS_EX_TRANSPARENT | WS_EX_LAYERED, "quiet", "", 0, 0, 0, 100, 100, NULL, NULL, NULL, NULL) : NULL;
    CHECK(styled && !IsWindowVisible(styled) && !(SetWindowLongPtrA(styled, GWL_STYLE, (LONG)(WS_POPUP | WS_VISIBLE)) & WS_VISIBLE));
    CHECK(IsWindowVisible(styled) && RedrawWindow(styled, NULL, NULL, RDW_INTERNALPAINT) && PeekMessageA(&message, styled, WM_PAINT, WM_PAINT, PM_NOREMOVE));
    DestroyWindow(styled);

    inside_a_group(hwnd);
    destroyed_twice();
    CHECK((INT_PTR)ShellExecuteA(hwnd, "open", "C:\\other\\Program.EXE", "-x", NULL, SW_SHOW) == 2); /* and the Mac is not asked */

    SetFocus(hwnd);
    beside(hwnd);
    hooks(hwnd);

    /* The keyboard is taken away before the window is told it is going. */
    seen_count = 0;
    DestroyWindow(hwnd);
    CHECK(place_of(WM_KILLFOCUS) >= 0 && place_of(WM_KILLFOCUS) < place_of(WM_DESTROY));
    CHECK(!GetFocus());
    SDL_Quit();
    return failures != 0;
}
