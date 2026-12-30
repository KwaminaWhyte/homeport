/* Tool tips: when they show, what they say and where, and when they go. */
#include <windows.h>
#include <commctrl.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

void kit_mouse_move(POINT at);

const char kit_program_name[] = "tool_tip_test";
static int failures, asked, shown, gone;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NOTIFY) {
        NMHDR *about = (NMHDR *)lparam;
        if (about->code == TTN_GETDISPINFOA) ++asked, strcpy(((NMTTDISPINFOA *)lparam)->szText, "asked for");
        if (about->code == TTN_SHOW) ++shown;
        if (about->code == TTN_POP) ++gone;
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void let_pass(DWORD time)
{
    MSG message;
    for (DWORD end = GetTickCount() + time; (int)(end - GetTickCount()) > 0; Sleep(5)) while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}

static void move(HWND hwnd, int x, int y) /* the mouse, to a point of this window */
{
    POINT at = {x, y};
    ClientToScreen(hwnd, &at);
    kit_mouse_move(at);
    let_pass(20);
}

int main(void)
{
    WNDCLASSA info = {.lpfnWndProc = proc, .lpszClassName = "parent", .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1)};
    char text[80] = "";
    RECT place;
    RegisterClassA(&info);
    HWND frame = CreateWindowExA(0, "parent", "frame", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 400, 300, NULL, NULL, NULL, NULL);
    HWND button = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE, 200, 100, 50, 20, frame, NULL, NULL, NULL);
    HWND tip = CreateWindowExA(WS_EX_TOPMOST, TOOLTIPS_CLASSA, NULL, WS_POPUP | TTS_ALWAYSTIP, 0, 0, 0, 0, frame, NULL, NULL, NULL);
    CHECK(tip && !IsWindowVisible(tip) && SendMessageA(tip, TTM_GETDELAYTIME, TTDT_INITIAL, 0) == 500 && SendMessageA(tip, TTM_GETDELAYTIME, TTDT_AUTOPOP, 0) == 5000);
    TOOLINFOA part = {.cbSize = sizeof part, .uFlags = TTF_SUBCLASS, .hwnd = frame, .uId = 3, .rect = {10, 10, 60, 40}, .lpszText = (char *)"a part", .lParam = 9};
    TOOLINFOA whole = {.cbSize = sizeof whole, .uFlags = TTF_SUBCLASS | TTF_IDISHWND, .hwnd = frame, .uId = (UINT_PTR)button, .lpszText = LPSTR_TEXTCALLBACKA};
    CHECK(SendMessageA(tip, TTM_ADDTOOLA, 0, (LPARAM)&part) && SendMessageA(tip, TTM_ADDTOOLA, 0, (LPARAM)&whole) && SendMessageA(tip, TTM_GETTOOLCOUNT, 0, 0) == 2);
    SendMessageA(tip, TTM_SETDELAYTIME, TTDT_INITIAL, 60), SendMessageA(tip, TTM_SETDELAYTIME, TTDT_RESHOW, 30);

    HWND focus = GetFocus();
    move(frame, 150, 200), move(frame, 20, 20);
    CHECK(!IsWindowVisible(tip));
    let_pass(120);
    GetWindowRect(tip, &place);
    POINT at;
    GetCursorPos(&at);
    CHECK(IsWindowVisible(tip) && shown == 1 && place.left == at.x && place.top == at.y + 20 && place.right - place.left > 20 && GetFocus() == focus && GetActiveWindow() == frame);
    HDC dc = GetDC(tip);
    CHECK(GetPixel(dc, 1, 1) == GetSysColor(COLOR_INFOBK));
    ReleaseDC(tip, dc);
    CHECK(SendMessageA(tip, TTM_GETCURRENTTOOLA, 0, 0));
    move(frame, 150, 200);
    CHECK(!IsWindowVisible(tip) && gone == 1);

    move(button, 10, 10), let_pass(120);
    CHECK(IsWindowVisible(tip) && asked == 1);
    part.lpszText = text;
    SendMessageA(tip, TTM_GETTEXTA, 0, (LPARAM)&part);
    CHECK(!strcmp(text, "a part") && SendMessageA(tip, TTM_GETTOOLINFOA, 0, (LPARAM)&part) && part.lParam == 9);
    SendMessageA(tip, TTM_DELTOOLA, 0, (LPARAM)&whole);
    CHECK(!IsWindowVisible(tip) && SendMessageA(tip, TTM_GETTOOLCOUNT, 0, 0) == 1);

    SendMessageA(tip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 50);
    move(frame, 30, 20), let_pass(300);
    CHECK(!IsWindowVisible(tip) && shown == 3 && gone == 2); /* it went by itself; the one that lost its tool told nobody */
    SendMessageA(tip, TTM_ACTIVATE, FALSE, 0);
    move(frame, 150, 200), move(frame, 30, 20), let_pass(120);
    CHECK(shown == 3);

    SendMessageA(tip, TTM_ACTIVATE, TRUE, 0);
    TOOLINFOA led = {.cbSize = sizeof led, .uFlags = TTF_TRACK | TTF_ABSOLUTE, .hwnd = frame, .uId = 4, .lpszText = (char *)"led"};
    SendMessageA(tip, TTM_ADDTOOLA, 0, (LPARAM)&led), SendMessageA(tip, TTM_TRACKPOSITION, 0, MAKELPARAM(70, 80)), SendMessageA(tip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&led);
    GetWindowRect(tip, &place);
    CHECK(IsWindowVisible(tip) && place.left == 70 && place.top == 80);
    DestroyWindow(frame);
    printf("%d failures\n", failures);
    return failures != 0;
}
