/* Status bars, tool bars and up-down controls, made by the calls for them. */
#include <windows.h>
#include <commctrl.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "bars_test";
static int failures, command, steps, scrolled, dropped, clicks, refuse;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_COMMAND && HIWORD(wparam) == 0) command = LOWORD(wparam);
    if (message == WM_VSCROLL && LOWORD(wparam) == SB_THUMBPOSITION) scrolled = HIWORD(wparam);
    if (message == WM_NOTIFY) {
        const NMHDR *head = (const NMHDR *)lparam;
        if (head->code == UDN_DELTAPOS) return ++steps, refuse;
        if (head->code == TBN_DROPDOWN) dropped = ((const NMTOOLBARA *)lparam)->iItem;
        if (head->code == NM_CLICK) ++clicks;
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static COLORREF at(HWND hwnd, int x, int y)
{
    HDC dc = GetDC(hwnd);
    COLORREF color = GetPixel(dc, x, y);
    ReleaseDC(hwnd, dc);
    return color;
}
static int dark(HWND hwnd, RECT place)
{
    int count = 0;
    for (int y = place.top; y < place.bottom; ++y) for (int x = place.left; x < place.right; ++x) {
        const COLORREF color = at(hwnd, x, y);
        count += GetRValue(color) + GetGValue(color) + GetBValue(color) < 300; /* letters have soft edges */
    }
    return count;
}
static void click(HWND hwnd, int x, int y)
{
    SendMessageA(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y)), SendMessageA(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
}

static void status(HWND parent)
{
    HWND bar = CreateStatusWindowA(WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, "ready", parent, 7);
    char text[32];
    RECT all, place, part;
    int borders[3], right[3] = {100, 200, -1};
    GetClientRect(parent, &all), GetWindowRect(bar, &place);
    CHECK(bar && place.right - place.left == all.right && SendMessageA(bar, SB_GETPARTS, 0, 0) == 1);
    ScreenToClient(parent, (POINT *)&place.left), ScreenToClient(parent, (POINT *)&place.right);
    CHECK(place.bottom == all.bottom && place.top > all.bottom - 30 && place.top < all.bottom - 14);
    CHECK(LOWORD(SendMessageA(bar, SB_GETTEXTA, 0, (LPARAM)text)) == 5 && !strcmp(text, "ready"));
    CHECK(SendMessageA(bar, SB_SETPARTS, 3, (LPARAM)right) && SendMessageA(bar, SB_SETTEXTA, 1 | SBT_NOBORDERS, (LPARAM)"\tmiddle") && !SendMessageA(bar, SB_SETTEXTA, 9, (LPARAM)"none"));
    CHECK(SendMessageA(bar, SB_GETTEXTLENGTHA, 1, 0) == MAKELONG(7, SBT_NOBORDERS) && SendMessageA(bar, SB_GETBORDERS, 0, (LPARAM)borders));
    CHECK(SendMessageA(bar, SB_GETRECT, 1, (LPARAM)&part) && part.left == 100 + borders[2] && part.right == 200);
    UpdateWindow(bar);
    CHECK(dark(bar, (RECT){part.left, part.top, part.left + 20, part.bottom}) == 0 && dark(bar, (RECT){part.left + 20, part.top, part.right - 20, part.bottom}) > 10);
    CHECK(SendMessageA(bar, SB_SETTEXTW, 2, (LPARAM)u"last") && SendMessageA(bar, SB_GETTEXTLENGTHA, 2, 0) == 4);
    click(bar, 5, 5);
    CHECK(clicks == 1);
    MoveWindow(parent, 0, 0, 640, 300, FALSE);
    SendMessageA(bar, WM_SIZE, 0, 0); /* as every program passes it on */
    GetWindowRect(bar, &place), GetClientRect(parent, &all);
    CHECK(place.right - place.left == all.right);
    SendMessageA(bar, SB_SETTEXTA, SB_SIMPLEID, (LPARAM)"only this"), SendMessageA(bar, SB_SIMPLE, TRUE, 0);
    CHECK(SendMessageA(bar, SB_ISSIMPLE, 0, 0));
    UpdateWindow(bar);
    CHECK(DestroyWindow(bar));
}

static void tools(HWND parent)
{
    HDC screen = GetDC(parent), dc = CreateCompatibleDC(screen);
    HBITMAP pictures = CreateCompatibleBitmap(screen, 48, 15);
    HGDIOBJ before = SelectObject(dc, pictures);
    static const COLORREF colors[] = {0x0000ff, 0x00ff00, 0xff0000};
    for (int i = 0; i < 3; ++i) {
        HBRUSH face = CreateSolidBrush(RGB(192, 192, 192)), brush = CreateSolidBrush(colors[i]);
        FillRect(dc, &(RECT){i * 16, 0, i * 16 + 16, 15}, face), FillRect(dc, &(RECT){i * 16 + 4, 4, i * 16 + 12, 12}, brush);
        DeleteObject(face), DeleteObject(brush);
    }
    SelectObject(dc, before), DeleteDC(dc), ReleaseDC(parent, screen);
    const TBBUTTON buttons[] = {{.iBitmap = 0, .idCommand = 11, .fsState = TBSTATE_ENABLED, .iString = -1}, {.iBitmap = 1, .idCommand = 12, .fsState = 0, .iString = -1}, {.fsStyle = TBSTYLE_SEP},
                                {.iBitmap = 2, .idCommand = 13, .fsState = TBSTATE_ENABLED | TBSTATE_CHECKED, .fsStyle = TBSTYLE_CHECKGROUP, .iString = -1},
                                {.iBitmap = 0, .idCommand = 14, .fsState = TBSTATE_ENABLED, .fsStyle = TBSTYLE_CHECKGROUP, .iString = -1}};
    HWND bar = CreateToolbarEx(parent, WS_VISIBLE, 8, 3, NULL, (UINT_PTR)pictures, buttons, 5, 0, 0, 16, 15, sizeof *buttons);
    RECT first, second, third, fourth;
    CHECK(bar && SendMessageA(bar, TB_BUTTONCOUNT, 0, 0) == 5 && SendMessageA(bar, TB_COMMANDTOINDEX, 13, 0) == 3 && SendMessageA(bar, TB_COMMANDTOINDEX, 99, 0) == -1);
    CHECK(SendMessageA(bar, TB_GETITEMRECT, 0, (LPARAM)&first) && SendMessageA(bar, TB_GETITEMRECT, 1, (LPARAM)&second) && first.right - first.left == 23 && second.left == first.right);
    CHECK(SendMessageA(bar, TB_GETITEMRECT, 3, (LPARAM)&third) && third.left == second.right + 8 && SendMessageA(bar, TB_GETITEMRECT, 4, (LPARAM)&fourth));
    UpdateWindow(bar);
    CHECK(at(bar, (first.left + first.right) / 2, (first.top + first.bottom) / 2) == 0x0000ff);
    CHECK(at(bar, first.left + 4, first.top + 4) == GetSysColor(COLOR_3DFACE)); /* the grey of the picture is not part of it */
    click(bar, first.left + 5, first.top + 5);
    CHECK(command == 11);
    click(bar, second.left + 5, second.top + 5); /* it is grey */
    CHECK(command == 11 && SendMessageA(bar, TB_ENABLEBUTTON, 12, TRUE) && SendMessageA(bar, TB_ISBUTTONENABLED, 12, 0) == 1);
    click(bar, second.left + 5, second.top + 5);
    CHECK(command == 12);
    click(bar, fourth.left + 5, fourth.top + 5);
    CHECK(command == 14 && SendMessageA(bar, TB_ISBUTTONCHECKED, 14, 0) == 1 && SendMessageA(bar, TB_ISBUTTONCHECKED, 13, 0) == 0);
    SendMessageA(bar, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(first.left + 5, first.top + 5)), SendMessageA(bar, WM_LBUTTONUP, 0, MAKELPARAM(300, 200)); /* let go elsewhere */
    CHECK(command == 14);
    TBBUTTON more = {.iBitmap = -2, .idCommand = 15, .fsState = TBSTATE_ENABLED, .fsStyle = TBSTYLE_DROPDOWN, .iString = SendMessageA(bar, TB_ADDSTRINGA, 0, (LPARAM)"Words\0")}, back;
    char text[16];
    RECT last;
    CHECK(SendMessageA(bar, TB_INSERTBUTTONA, 99, (LPARAM)&more) && SendMessageA(bar, TB_GETBUTTONTEXTA, 15, (LPARAM)text) == 5 && !strcmp(text, "Words"));
    CHECK(SendMessageA(bar, TB_GETBUTTON, 5, (LPARAM)&back) && back.idCommand == 15 && SendMessageA(bar, TB_GETITEMRECT, 5, (LPARAM)&last));
    click(bar, last.right - 4, last.top + 5);
    CHECK(dropped == 15 && command == 14);
    CHECK(SendMessageA(bar, TB_HIDEBUTTON, 11, TRUE) && !SendMessageA(bar, TB_GETITEMRECT, 0, (LPARAM)&first) && SendMessageA(bar, TB_DELETEBUTTON, 0, 0) && SendMessageA(bar, TB_BUTTONCOUNT, 0, 0) == 5);
    UpdateWindow(bar);
    CHECK(DestroyWindow(bar) && DeleteObject(pictures));
}

static void arrows(HWND parent)
{
    HWND field = CreateWindowExA(0, "Edit", "", WS_CHILD | WS_VISIBLE, 10, 100, 80, 20, parent, (HMENU)21, NULL, NULL);
    HWND pair = CreateUpDownControl(WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS, 0, 0, 0, 0, parent, 22, NULL, field, 2000, 0, 999);
    char text[16];
    RECT place, own;
    GetWindowRect(field, &place), GetWindowRect(pair, &own);
    CHECK(pair && own.right - place.left == 80 && own.left < place.right && own.bottom - own.top == 20);
    CHECK(GetWindowTextA(field, text, sizeof text) && !strcmp(text, "999"));
    click(pair, 5, 4);
    CHECK(GetWindowTextA(field, text, sizeof text) && !strcmp(text, "1,000") && steps == 1 && scrolled == 1000);
    click(pair, 5, 15), click(pair, 5, 15);
    CHECK(SendMessageA(pair, UDM_GETPOS, 0, 0) == 998);
    SetWindowTextA(field, "1,234"); /* what the player types counts */
    CHECK(SendMessageA(pair, UDM_GETPOS, 0, 0) == 1234);
    SetWindowTextA(field, "9999");
    CHECK(HIWORD(SendMessageA(pair, UDM_GETPOS, 0, 0)) && SendMessageA(field, WM_KEYDOWN, VK_UP, 0) == 0);
    SendMessageA(pair, UDM_SETPOS32, 0, 50), SendMessageA(field, WM_KEYDOWN, VK_UP, 0);
    CHECK(SendMessageA(pair, UDM_GETPOS32, 0, 0) == 51);
    refuse = 1, click(pair, 5, 4), refuse = 0;
    CHECK(SendMessageA(pair, UDM_GETPOS32, 0, 0) == 51);
    SendMessageA(pair, UDM_SETRANGE32, 10, 0); /* the upper one below the lower: up counts down */
    SendMessageA(pair, UDM_SETPOS32, 0, 5), click(pair, 5, 4);
    CHECK(SendMessageA(pair, UDM_GETPOS32, 0, 0) == 4);
    SendMessageA(pair, UDM_SETRANGE32, 0, 1000000), SendMessageA(pair, UDM_SETBASE, 16, 0), SendMessageA(pair, UDM_SETPOS32, 0, 0xabcd);
    CHECK(GetWindowTextA(field, text, sizeof text) && !strcmp(text, "0xABCD") && SendMessageA(pair, UDM_GETPOS32, 0, 0) == 0xabcd);
    UpdateWindow(pair);
    DestroyWindow(field), click(pair, 5, 4); /* the field is gone */
    DestroyWindow(pair);

    field = CreateWindowExA(0, "Edit", "", WS_CHILD | WS_VISIBLE, 10, 100, 80, 20, parent, (HMENU)21, NULL, NULL);
    pair = CreateWindowExA(0, UPDOWN_CLASSA, "", WS_CHILD | WS_VISIBLE | UDS_AUTOBUDDY | UDS_SETBUDDYINT | UDS_WRAP, 0, 130, 16, 20, parent, (HMENU)22, NULL, NULL);
    CHECK((HWND)SendMessageA(pair, UDM_GETBUDDY, 0, 0) == field);
    SendMessageA(pair, UDM_SETRANGE, 0, MAKELPARAM(5, 1)), SendMessageA(pair, UDM_SETPOS, 0, 5), click(pair, 5, 4);
    CHECK(SendMessageA(pair, UDM_GETPOS, 0, 0) == 1 && SendMessageA(pair, UDM_GETRANGE, 0, 0) == MAKELONG(5, 1)); /* round to the start */
    DestroyWindow(pair), DestroyWindow(field);
}

int main(void)
{
    WNDCLASSA info = {.lpfnWndProc = proc, .lpszClassName = "parent", .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1)};
    RegisterClassA(&info);
    HWND parent = CreateWindowExA(0, "parent", "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 500, 300, NULL, NULL, NULL, NULL);
    status(parent), tools(parent), arrows(parent);
    DestroyWindow(parent);
    if (failures) return 1;
    puts("Status bars, tool bars and up-down controls passed.");
    return 0;
}
