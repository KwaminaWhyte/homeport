/* The menu bar by the keyboard, menus below the bar's own, lines that the program draws, and what the program is told meanwhile. */
#include "../../kit/src/window/window.h"
#include "../../kit/src/window/menu.h"
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-menu-keys-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

enum { NEW = 10, OLD, DEEP, DRAWN, LAST, TALL = 40, MENU_BAR = 19 };
static HMENU bar, file, more, view;
static int idle, chosen, measured, drawn, picked, asked, told_end, added, letters, loops;
static UINT told;
static HMENU told_of;
static DRAWITEMSTRUCT seen;

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_COMMAND: chosen = LOWORD(wparam); return 0;
    case WM_CHAR: ++letters; return 0;
    case WM_ENTERIDLE: idle += wparam == MSGF_MENU && lparam && told_of == file; return 0;
    case WM_ENTERMENULOOP: ++loops; return 0;
    case WM_EXITMENULOOP: --loops; return 0;
    case WM_INITMENUPOPUP:
        if (added && (HMENU)wparam == file) added = 0, AppendMenuA(file, MF_STRING, LAST, "&Last"); /* as programs list the files of late */
        return 0;
    case WM_MENUSELECT:
        if (HIWORD(wparam) == 0xffff && !lparam) ++told_end;
        else told = (UINT)wparam, told_of = (HMENU)lparam;
        return 0;
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT *size = (MEASUREITEMSTRUCT *)lparam;
        CHECK(size->CtlType == ODT_MENU && size->itemID == DRAWN && size->itemData == 77 && !wparam);
        return ++measured, size->itemWidth = 90, size->itemHeight = TALL, TRUE;
    }
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *)lparam;
        CHECK(item->CtlType == ODT_MENU && item->itemID == DRAWN && item->hwndItem == (HWND)(void *)view && item->itemData == 77 && item->rcItem.bottom - item->rcItem.top == TALL);
        CHECK(item->rcItem.right - item->rcItem.left >= 90);
        FillRect(item->hDC, &item->rcItem, GetStockObject(BLACK_BRUSH));
        ++drawn, picked += (item->itemState & ODS_SELECTED) != 0, seen = *item;
        return TRUE;
    }
    case WM_MENUCHAR:
        ++asked;
        return (HMENU)lparam == view && LOWORD(wparam) == 'd' ? MAKELRESULT(0, MNC_EXECUTE) : 0;
    default: return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

static void run(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) TranslateMessage(&message), DispatchMessageA(&message);
}
static void press(WPARAM code) { kit_key(code, true, false), kit_key(code, false, false); }

/* One key after the other, each when the program waits for it, in a menu's loop or its own. */
enum { ALT = 0x10000, LOOK };
static const WPARAM *next_key;
static bool playing;
static void look(HWND hwnd);
static VOID CALLBACK play_one(HWND hwnd, UINT message, UINT_PTR id, DWORD time)
{
    (void)message, (void)time;
    const WPARAM code = *next_key;
    if (!code) KillTimer(hwnd, id), kit_menu_close(), playing = false;
    else if (++next_key, code == LOOK) look(hwnd);
    else {
        if (code & ALT) kit_key(VK_LMENU, true, false);
        press(code & 0xff);
        if (code & ALT) kit_key(VK_LMENU, false, false);
    }
}
static int play(HWND hwnd, const WPARAM *keys)
{
    next_key = keys, playing = true, chosen = 0;
    SetTimer(hwnd, 5, 1, play_one);
    kit_run_while(&playing);
    run();
    return chosen;
}
#define KEYS(...) play(hwnd, (const WPARAM[]){__VA_ARGS__, 0})

static void mouse(Uint32 type, int x, int y)
{
    SDL_Event event = {.type = type};
    if (type == SDL_EVENT_MOUSE_MOTION) event.motion.x = (float)x, event.motion.y = (float)y;
    else event.button.button = SDL_BUTTON_LEFT, event.button.x = (float)x, event.button.y = (float)y;
    SDL_PushEvent(&event);
}
static void click(int x, int y) { mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y), mouse(SDL_EVENT_MOUSE_BUTTON_UP, x, y); }

static void look(HWND hwnd) /* while a menu is open */
{
    RECT line = {0}, second = {0};
    CHECK(GetMenuItemRect(hwnd, view, 0, &line) && line.bottom - line.top == TALL && GetMenuItemRect(hwnd, view, 1, &second) && second.top == line.bottom);
    CHECK(!GetMenuItemRect(hwnd, file, 0, &line) && loops == 1 && GetCapture() == hwnd);
}

int main(void)
{
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    bar = CreateMenu(), file = CreatePopupMenu(), more = CreatePopupMenu(), view = CreatePopupMenu();
    AppendMenuA(file, MF_STRING, NEW, "&New"), AppendMenuA(file, MF_SEPARATOR, 0, NULL), AppendMenuA(file, MF_POPUP, (UINT_PTR)more, "&More"), AppendMenuA(file, MF_STRING | MF_GRAYED, OLD, "&Old");
    AppendMenuA(more, MF_STRING, DEEP, "&Far && wide");
    AppendMenuA(view, MF_OWNERDRAW, DRAWN, (LPCSTR)77), AppendMenuA(view, MF_STRING, OLD, "&Old");
    AppendMenuA(bar, MF_POPUP, (UINT_PTR)file, "&File"), AppendMenuA(bar, MF_POPUP, (UINT_PTR)view, "&View");
    RegisterClassA(&(WNDCLASSA){.lpfnWndProc = proc, .lpszClassName = "test"});
    HWND hwnd = CreateWindowExA(0, "test", "test", WS_OVERLAPPED | WS_SYSMENU, 0, 0, 406, 344, NULL, bar, NULL, NULL);
    ShowWindow(hwnd, SW_SHOW);
    kit_activate(true);
    run();

    CHECK(KEYS(ALT | 'F', 'N') == NEW && !letters && idle && told == MAKEWPARAM(NEW, MF_HILITE) && told_of == file && told_end == 1);
    CHECK(!KEYS(ALT | 'Q') && told_end == 1); /* nothing has that letter */
    CHECK(KEYS(VK_LMENU, VK_RETURN, VK_RETURN) == NEW); /* Alt alone chooses the bar, and Return opens its first menu, on its first line */
    CHECK(!KEYS(VK_F10, VK_ESCAPE) && told_end == 3 && !loops);
    CHECK(KEYS(ALT | 'F', VK_DOWN, VK_RIGHT, VK_RETURN) == DEEP && told == MAKEWPARAM(DEEP, MF_HILITE) && told_of == more);
    CHECK(KEYS(ALT | 'F', 'M', 'F') == DEEP);
    CHECK(!KEYS(ALT | 'F', 'O', VK_ESCAPE) && !GetCapture()); /* a gray one is not chosen */

    /* The mouse reaches a menu below the bar's own. New, a line and More above each other, and the menu below beside that. */
    RECT place;
    CHECK(GetMenuItemRect(hwnd, bar, 0, &place));
    click(10, 8), click(30, MENU_BAR + 17 + 9 + 10);
    mouse(SDL_EVENT_MOUSE_MOTION, 95, MENU_BAR + 17 + 9 + 10), click(110, MENU_BAR + 17 + 9 + 10);
    run();
    CHECK(chosen == DEEP);

    /* Shortcuts have a column of their own, wide enough for the longest text beside them. */
    HMENU keys = CreatePopupMenu(), plain = CreatePopupMenu(), text = CreatePopupMenu();
    AppendMenuA(plain, MF_STRING, 1, "A long line"), AppendMenuA(text, MF_STRING, 1, "Ctrl+Shift+N");
    AppendMenuA(keys, MF_STRING, 1, "A long line"), AppendMenuA(keys, MF_STRING, 2, "New\tCtrl+Shift+N");
    const int around = kit_menu_size(CreatePopupMenu()).cx, both = kit_menu_size(plain).cx + kit_menu_size(text).cx - around;
    CHECK(kit_menu_size(keys).cx > both && kit_menu_size(keys).cx < both + 40);

    /* One that the program draws, and whose letter only the program knows. */
    CHECK(KEYS(ALT | 'V', LOOK, 'D') == DRAWN && measured == 1 && drawn >= 1 && asked == 1);
    drawn = picked = 0;
    CHECK(KEYS(VK_F10, VK_RIGHT, VK_DOWN, VK_DOWN, VK_UP, VK_RETURN) == DRAWN && drawn && picked && seen.itemState & ODS_SELECTED);

    /* A program that adds to its menu when it opens sees it open all the same. */
    added = 1;
    CHECK(KEYS(ALT | 'F', 'L') == LAST && !added);
    DestroyWindow(hwnd);
    SDL_Quit();
    if (!failures) puts("ok");
    return failures != 0;
}
