/* Menus, dialogs, the mouse and the message filter, with resources built here as a resource compiler would. */
#include "../../kit/src/window/window.h"
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-menu-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define FULL_ID(n) 0xffff, n
#define HEAD(type, id) 32, 0, FULL_ID(type), FULL_ID(id), 0, 0, 0, 0, 0, 0, 0, 0

enum { OPEN_ITEM = 10, HARD_ITEM = 11, MENU_BAR = 19 };

/* One menu "File" with Open, a line and Hard; one dialog with a line of text and an OK button. */
_Alignas(4) const unsigned short kit_program_resources[] = {
    0, 0, HEAD(0, 0),
    /* 0 */ 56, 0, HEAD(4, 1), 0, 0, MF_POPUP | MF_END, 'F', 'i', 'l', 'e', 0, 0, OPEN_ITEM, 'O', 'p', 'e', 'n', 0, 0, 0, 0, MF_END,
    HARD_ITEM, 'H', 'a', 'r', 'd', 0, 0, 0, 0,
    88, 0, HEAD(5, 2), 0, 0x90c0, 0, 0, 2, 10, 10, 100, 60, 0, 0, 'A', 0, 0,
    0, 0x5000, 0, 0, 5, 5, 50, 8, 0xffff, FULL_ID(0x82), 'T', 0, 0,
    1, 0x5000, 0, 0, 5, 30, 50, 14, 1, FULL_ID(0x80), 'O', 'K', 0, 0, 0,
    /* A dialog that names the menu above. */
    28, 0, HEAD(5, 9), 0, 0x90c0, 0, 0, 0, 0, 0, 200, 160, FULL_ID(1), 0, 'B', 0};
const size_t kit_program_resources_size = sizeof kit_program_resources;

static int chosen, moves, downs, dialog_ids, erased;
static LPARAM last_point;

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_COMMAND) chosen = LOWORD(wparam);
    if (message == WM_ERASEBKGND && wparam) return ++erased; /* done here, not by DefWindowProc */
    if (message == WM_MOUSEMOVE) ++moves, last_point = lparam;
    if (message == WM_LBUTTONDOWN) ++downs, last_point = lparam;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static INT_PTR CALLBACK about(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_INITDIALOG) {
        char text[8];
        CHECK(lparam == 77 && GetDlgItemTextA(hwnd, IDOK, text, 8) == 2 && !strcmp(text, "OK"));
        CHECK(!IsWindowEnabled(GetParent(hwnd)));
        PostMessageA(GetDlgItem(hwnd, IDOK), WM_KEYDOWN, VK_RETURN, 1);
        return TRUE;
    }
    if (message != WM_COMMAND) return FALSE;
    dialog_ids = LOWORD(wparam);
    return EndDialog(hwnd, 5);
}

static void mouse(Uint32 type, int x, int y)
{
    SDL_Event event = {.type = type};
    if (type == SDL_EVENT_MOUSE_MOTION) event.motion.x = (float)x, event.motion.y = (float)y;
    else event.button.button = SDL_BUTTON_LEFT, event.button.x = (float)x, event.button.y = (float)y;
    SDL_PushEvent(&event);
}

static void click(int x, int y) { mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), mouse(SDL_EVENT_MOUSE_BUTTON_UP, x, y); }

static void run(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}

/* A dialog as the program's first window has its menu, and as much room inside as one that comes later. */
static INT_PTR CALLBACK nothing(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return (void)hwnd, (void)message, (void)wparam, (void)lparam, FALSE; }
static void dialog_first(void)
{
    HWND first = CreateDialogParamA(NULL, MAKEINTRESOURCEA(9), NULL, nothing, 0), second = CreateDialogParamA(NULL, MAKEINTRESOURCEA(9), first, nothing, 0);
    RECT one = {0}, two = {0};
    CHECK(GetMenu(first) && GetMenuItemCount(GetMenu(first)) == 1 && kit_menu_height());
    CHECK(GetClientRect(first, &one) && GetClientRect(second, &two) && one.right > 200 && one.right == two.right && one.bottom == two.bottom);
    CHECK(DestroyWindow(second) && DestroyWindow(first) && !kit_menu_height());
}

int main(void)
{
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    HMENU menu = LoadMenuA(NULL, MAKEINTRESOURCEA(1));
    CHECK(menu && GetMenuItemCount(menu) == 1 && GetMenuItemCount(GetSubMenu(menu, 0)) == 3);
    CHECK(CheckMenuItem(menu, HARD_ITEM, MF_CHECKED) == MF_UNCHECKED && CheckMenuItem(menu, HARD_ITEM, MF_CHECKED) == MF_CHECKED);
    CHECK(GetMenuState(menu, HARD_ITEM, MF_BYCOMMAND) & MF_CHECKED);
    CHECK(CheckMenuItem(menu, 999, MF_CHECKED) == (DWORD)-1);
    HMENU spare = LoadMenuA(NULL, MAKEINTRESOURCEA(1));
    CHECK(DeleteMenu(spare, OPEN_ITEM, MF_BYCOMMAND) && GetMenuItemCount(GetSubMenu(spare, 0)) == 2 && GetMenuState(spare, OPEN_ITEM, MF_BYCOMMAND) == (UINT)-1);
    CHECK(GetMenuState(spare, HARD_ITEM, MF_BYCOMMAND) != (UINT)-1 && !DeleteMenu(spare, OPEN_ITEM, MF_BYCOMMAND));
    CHECK(DeleteMenu(spare, 0, MF_BYPOSITION) && !GetMenuItemCount(spare) && DestroyMenu(spare));

    WNDCLASSA class = {.lpfnWndProc = proc, .lpszClassName = "test"};
    RegisterClassA(&class);
    dialog_first();
    HWND hwnd = CreateWindowExA(0, "test", "test", WS_OVERLAPPED | WS_SYSMENU, 0, 0, 406, 344, NULL, menu, NULL, NULL);
    RECT client;
    CHECK(hwnd && GetMenu(hwnd) == menu && GetClientRect(hwnd, &client) && client.bottom == 300);
    ShowWindow(hwnd, SW_SHOW);
    run();

    PAINTSTRUCT paint;
    erased = 0;
    InvalidateRect(hwnd, NULL, FALSE);
    CHECK(BeginPaint(hwnd, &paint) && EndPaint(hwnd, &paint) && !erased);
    InvalidateRect(hwnd, NULL, TRUE);
    CHECK(BeginPaint(hwnd, &paint) && EndPaint(hwnd, &paint) && erased == 1 && !paint.fErase);

    /* Points are counted from under the menu bar. A captured mouse is followed outside the window. */
    moves = 0;
    mouse(SDL_EVENT_MOUSE_MOTION, 30, 100), mouse(SDL_EVENT_MOUSE_MOTION, 40, 120);
    run();
    CHECK(moves == 1 && last_point == MAKELPARAM(40, 120 - MENU_BAR));
    mouse(SDL_EVENT_MOUSE_MOTION, 40, 5000);
    run();
    CHECK(moves == 1);
    SetCapture(hwnd);
    mouse(SDL_EVENT_MOUSE_MOTION, -5, 5000);
    run();
    CHECK(moves == 2 && (short)LOWORD(last_point) == -5 && ReleaseCapture() && !GetCapture());

    /* Where the bar's items are on the screen. A menu that is not open has no place. */
    RECT item = {0};
    POINT corner = {0, 0};
    CHECK(GetMenuItemRect(hwnd, menu, 0, &item) && ClientToScreen(hwnd, &corner));
    CHECK(item.left == corner.x && item.right > item.left + 10 && item.top == corner.y - kit_menu_height() && item.bottom <= corner.y);
    CHECK(!GetMenuItemRect(hwnd, menu, 1, &item) && !GetMenuItemRect(hwnd, GetSubMenu(menu, 0), 0, &item));

    /* The bar opens the menu, an item sends its number, and Escape or a click beside it sends nothing. */
    downs = 0;
    click(10, 8), click(30, MENU_BAR + 10);
    run();
    CHECK(chosen == OPEN_ITEM && !downs);
    chosen = 0;
    click(10, 8), click(300, 200);
    run();
    CHECK(!chosen && !downs);
    EnableMenuItem(menu, OPEN_ITEM, MF_GRAYED);
    click(10, 8), click(30, MENU_BAR + 10), click(300, 200);
    run();
    CHECK(!chosen);
    click(300, 200);
    run();
    CHECK(downs == 1);

    /* Looking leaves a message where it is; a filter passes over the others. */
    MSG message;
    PostMessageA(hwnd, WM_USER, 1, 0), PostMessageA(hwnd, WM_USER + 1, 2, 0);
    CHECK(PeekMessageA(&message, hwnd, WM_USER + 1, WM_USER + 1, PM_NOREMOVE) && message.wParam == 2);
    CHECK(PeekMessageA(&message, hwnd, WM_USER + 1, WM_USER + 1, PM_REMOVE) && message.wParam == 2);
    CHECK(PeekMessageA(&message, NULL, 0, 0, PM_REMOVE) && message.wParam == 1);
    CHECK(!PeekMessageA(&message, hwnd, WM_USER, WM_USER + 1, PM_REMOVE));

    /* Return presses the default button, and the owner can be used again afterwards. */
    CHECK(DialogBoxParamA(NULL, MAKEINTRESOURCEA(2), hwnd, about, 77) == 5 && dialog_ids == IDOK);
    CHECK(IsWindowEnabled(hwnd) && GetFocus() == hwnd);
    CHECK(DialogBoxParamA(NULL, MAKEINTRESOURCEA(3), hwnd, about, 77) == -1);

    CHECK(ShowCursor(FALSE) == -1 && ShowCursor(FALSE) == -2 && ShowCursor(TRUE) == -1 && ShowCursor(TRUE) == 0);

    /* A group box hides nothing inside its frame, however late it was made. */
    HWND group = CreateWindowExA(0, "Button", "Controls", WS_CHILD | BS_GROUPBOX, 10, 10, 200, 100, hwnd, NULL, NULL, NULL);
    HWND label = CreateWindowExA(0, "Static", "text", WS_CHILD, 10, 10, 200, 100, hwnd, NULL, NULL, NULL);
    RECT inside = kit_control_hole(window_of(group)), none = kit_control_hole(window_of(label));
    CHECK(inside.left > 0 && inside.top > 6 && inside.top < 30 && inside.right < 200 && inside.right > 190 && inside.bottom > 90);
    CHECK(IsRectEmpty(&none) && DestroyWindow(group) && DestroyWindow(label));

    /* A rectangle leaves out its right and bottom edges, and without a pen one more row and column. */
    HDC dc = CreateCompatibleDC(NULL);
    BITMAPINFO info = {.bmiHeader = {.biSize = sizeof info.bmiHeader, .biWidth = 8, .biHeight = -8, .biPlanes = 1, .biBitCount = 32}};
    void *bits = NULL;
    HBITMAP bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    const DWORD *pixels = bits;
    SelectObject(dc, bitmap);
    PatBlt(dc, 0, 0, 8, 8, BLACKNESS);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Rectangle(dc, 1, 1, 6, 6);
    CHECK(!pixels[1 * 8 + 1] && pixels[2 * 8 + 2] && pixels[4 * 8 + 4] && !pixels[5 * 8 + 5]);
    SelectObject(dc, GetStockObject(NULL_PEN));
    Rectangle(dc, 1, 1, 6, 6);
    CHECK(pixels[1 * 8 + 1] && pixels[4 * 8 + 4] && !pixels[5 * 8 + 5]);
    CHECK(GetObjectType(bitmap) == OBJ_BITMAP && GetObjectType(dc) == OBJ_MEMDC);

    /* A handle of a table that is gone is known as such, without a look at what was there. */
    HACCEL kept = CreateAcceleratorTableA(&(ACCEL){FVIRTKEY, 'K', 7}, 1), gone = CreateAcceleratorTableA(&(ACCEL){FVIRTKEY, 'G', 8}, 1);
    ACCEL entry = {0};
    CHECK(CopyAcceleratorTableA(gone, &entry, 1) == 1 && entry.cmd == 8 && DestroyAcceleratorTable(gone));
    CHECK(!DestroyAcceleratorTable(gone) && GetLastError() == ERROR_INVALID_HANDLE && !CopyAcceleratorTableA(gone, &entry, 1));
    CHECK(CopyAcceleratorTableA(kept, &entry, 1) == 1 && entry.cmd == 7 && DestroyAcceleratorTable(kept));

    /* A program can hold 10,000 drawing objects, and gets its share back by deleting. The kit's own do not count. */
    static HBRUSH brushes[10001];
    int made = 0;
    while (made < 10001 && (brushes[made] = CreateSolidBrush(0))) ++made;
    CHECK(made > 9000 && made < 10001);
    CHECK(DialogBoxParamA(NULL, MAKEINTRESOURCEA(2), hwnd, about, 77) == 5);
    CHECK(!CreateSolidBrush(0) && DeleteObject(brushes[0]) && (brushes[0] = CreateSolidBrush(0)));
    DestroyWindow(hwnd);
    SDL_Quit();
    return failures != 0;
}
