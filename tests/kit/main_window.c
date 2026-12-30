/* Programs open windows that nobody is to see before the one with the game: Delphi's 0 by 0 application window, and helpers that are never
 * shown. The Mac's window belongs to the one that is shown. Then: which messages a window gets when it moves and changes its size. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-main-window-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static UINT seen[256];
static int seen_count;
static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (seen_count < 256) seen[seen_count++] = message;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static int times(UINT message)
{
    int count = 0;
    for (int i = 0; i < seen_count; ++i) count += seen[i] == message;
    return count;
}
static bool mac_window_is(int width, int height)
{
    int count = 0, w = 0, h = 0;
    SDL_Window **all = SDL_GetWindows(&count);
    if (all && count == 1) SDL_GetWindowSize(all[0], &w, &h);
    if (count != 1 || w != width || h != height) fprintf(stderr, "%d Mac windows, the first %d by %d\n", count, w, h);
    SDL_free(all);
    return count == 1 && w == width && h == height;
}

/* A game may show a console window of its own first, and then the window with the game, made as large as AdjustWindowRect says. */
static void after_a_console(HINSTANCE instance, DWORD style)
{
    RECT outer = {0, 0, 640, 480}, client, now;
    HWND console = CreateWindowExA(0, "window", "Console", WS_POPUPWINDOW | WS_CAPTION | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL, instance, NULL);
    AdjustWindowRect(&outer, style, FALSE);
    HWND game = CreateWindowExA(0, "window", "Game", style, 20, 30, outer.right - outer.left, outer.bottom - outer.top, NULL, NULL, instance, NULL);
    CHECK(GetClientRect(game, &client) && client.right == 640 && client.bottom == 480);
    CHECK(GetWindowRect(game, &now) && now.left == 20 && now.top == 30 && now.right - now.left == outer.right - outer.left && now.bottom - now.top == outer.bottom - outer.top);
    ShowWindow(console, SW_HIDE);
    ShowWindow(game, SW_SHOW);
    CHECK(mac_window_is(640, 480));
    CHECK(GetClientRect(game, &client) && client.right == 640 && client.bottom == 480);
    DestroyWindow(game), DestroyWindow(console);
}

/* A display mode fills the picture with the window that is there. It has its own size again afterwards. */
static void through_a_mode(HINSTANCE instance)
{
    RECT client;
    HWND console = CreateWindowExA(0, "window", "Console", WS_POPUPWINDOW | WS_CAPTION | WS_VISIBLE, 0, 0, 540, 450, NULL, NULL, instance, NULL);
    DEVMODEA mode = {.dmSize = sizeof mode, .dmFields = DM_PELSWIDTH | DM_PELSHEIGHT, .dmPelsWidth = 800, .dmPelsHeight = 600};
    CHECK(GetClientRect(console, &client));
    int width = client.right, height = client.bottom;
    CHECK(ChangeDisplaySettingsA(&mode, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL);
    HWND game = CreateWindowExA(0, "window", "Game", WS_POPUP | WS_VISIBLE, 0, 0, 800, 600, NULL, NULL, instance, NULL);
    CHECK(GetClientRect(game, &client) && client.right == 800 && client.bottom == 600);
    ShowWindow(console, SW_HIDE);
    DestroyWindow(game);
    CHECK(ChangeDisplaySettingsA(NULL, 0) == DISP_CHANGE_SUCCESSFUL);
    ShowWindow(console, SW_SHOW);
    CHECK(GetClientRect(console, &client) && client.right == width && client.bottom == height);
    DestroyWindow(console);
}

/* A second window fills the same place as the main one does, and keeps it when its turn comes. */
static void made_large(HINSTANCE instance)
{
    RECT alone, second;
    HWND game = CreateWindowExA(0, "window", "Game", WS_OVERLAPPEDWINDOW, 0, 0, 500, 400, NULL, NULL, instance, NULL);
    ShowWindow(game, SW_MAXIMIZE);
    CHECK(IsZoomed(game) && GetClientRect(game, &alone) && alone.right > 500 && alone.bottom > 400);
    DestroyWindow(game);
    HWND splash = CreateWindowExA(0, "window", "Splash", WS_POPUP | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL, instance, NULL);
    game = CreateWindowExA(0, "window", "Game", WS_OVERLAPPEDWINDOW, 0, 0, 500, 400, NULL, NULL, instance, NULL);
    ShowWindow(game, SW_MAXIMIZE);
    CHECK(IsZoomed(game) && GetClientRect(game, &second) && EqualRect(&alone, &second));
    DestroyWindow(splash);
    CHECK(mac_window_is(alone.right, alone.bottom) && GetClientRect(game, &second) && EqualRect(&alone, &second));
    DestroyWindow(game);
}

/* A window without a border to pull at stays as large as its program made it: some have memory for just that picture. */
static void pulled_at(HINSTANCE instance, DWORD style, int width, int height, int to_width, int to_height, bool follows)
{
    RECT before, after;
    MSG message;
    HWND game = CreateWindowExA(0, "window", "Game", style | WS_VISIBLE, 0, 0, width, height, NULL, NULL, instance, NULL);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    int count = 0;
    SDL_Window **all = SDL_GetWindows(&count);
    CHECK(GetClientRect(game, &before) && count == 1);
    SDL_Event event = {.window = {.type = SDL_EVENT_WINDOW_RESIZED, .windowID = SDL_GetWindowID(all[0]), .data1 = to_width, .data2 = to_height}};
    SDL_free(all);
    CHECK(SDL_PushEvent(&event));
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    CHECK(GetClientRect(game, &after) && (follows ? after.right == to_width && after.bottom == to_height : EqualRect(&before, &after)));
    DestroyWindow(game);
}

/* The Mac's window has a smallest size. One that is smaller fills it when it comes to be the main one. */
static void small_dialog(HINSTANCE instance)
{
    RECT client;
    MSG message;
    HWND splash = CreateWindowExA(0, "window", "Splash", WS_POPUP | WS_VISIBLE, 0, 0, 400, 300, NULL, NULL, instance, NULL);
    HWND name = CreateWindowExA(0, "window", "Name", WS_POPUP | WS_VISIBLE, 0, 0, 300, 105, NULL, NULL, instance, NULL);
    DestroyWindow(splash);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    CHECK(mac_window_is(300, 200) && GetClientRect(name, &client) && client.right == 300 && client.bottom == 200);
    DestroyWindow(name);
}

/* A field of many lines shows the newest when it is told to, and never less than a page. */
static void many_lines(HINSTANCE instance)
{
    HWND parent = CreateWindowExA(0, "window", "Log", WS_POPUP | WS_VISIBLE, 0, 0, 400, 300, NULL, NULL, instance, NULL);
    HWND log = CreateWindowExA(0, "Edit", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY, 0, 0, 380, 100, parent, NULL, instance, NULL);
    char line[24];
    CHECK(SendMessageA(log, EM_GETLINECOUNT, 0, 0) == 1 && SendMessageA(log, EM_GETFIRSTVISIBLELINE, 0, 0) == 0);
    for (int i = 0; i < 40; ++i) {
        snprintf(line, sizeof line, "line %d\r\n", i);
        SendMessageA(log, EM_REPLACESEL, 0, (LPARAM)line);
    }
    int count = (int)SendMessageA(log, EM_GETLINECOUNT, 0, 0), last = (int)SendMessageA(log, EM_GETFIRSTVISIBLELINE, 0, 0);
    CHECK(count == 41 && last > 25 && last < 40);
    CHECK(SendMessageA(log, EM_LINESCROLL, 0, -5) && SendMessageA(log, EM_GETFIRSTVISIBLELINE, 0, 0) == last - 5);
    CHECK(SendMessageA(log, EM_LINESCROLL, 0, 0xffff) && SendMessageA(log, EM_GETFIRSTVISIBLELINE, 0, 0) == last);
    SendMessageA(log, EM_LINESCROLL, 0, -100);
    CHECK(SendMessageA(log, EM_GETFIRSTVISIBLELINE, 0, 0) == 0);
    SendMessageA(log, EM_SCROLLCARET, 0, 0);
    CHECK(SendMessageA(log, EM_GETFIRSTVISIBLELINE, 0, 0) == last);
    DestroyWindow(parent);
}

int main(void)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    WNDCLASSA wc = {.lpfnWndProc = proc, .hInstance = instance, .lpszClassName = "window"};
    CHECK(RegisterClassA(&wc));
    HWND application = CreateWindowExA(0, "window", "Game", WS_POPUP | WS_CAPTION | WS_VISIBLE, 100, 100, 0, 0, NULL, NULL, instance, NULL);
    HWND helper = CreateWindowExA(0, "window", "helper", WS_OVERLAPPED, 0, 0, 50, 50, NULL, NULL, instance, NULL);
    HWND game = CreateWindowExA(0, "window", "Game", WS_POPUP, 0, 0, 320, 200, application, NULL, instance, NULL);
    CHECK(application && helper && game && !IsWindowVisible(helper) && IsWindowVisible(application));
    ShowWindow(game, SW_SHOW);
    CHECK(mac_window_is(320, 200));
    CHECK(GetWindow(game, GW_OWNER) == application && FindWindowA("window", "helper") == helper);

    seen_count = 0;
    SetWindowPos(game, NULL, 0, 0, 400, 300, SWP_NOMOVE | SWP_NOZORDER);
    CHECK(times(WM_WINDOWPOSCHANGING) == 1 && times(WM_WINDOWPOSCHANGED) == 1 && times(WM_SIZE) == 1);
    CHECK(mac_window_is(400, 300));
    RECT client;
    CHECK(GetClientRect(game, &client) && client.right == 400 && client.bottom == 300);

    seen_count = 0;
    CHECK(CloseWindow(game) && IsIconic(game) && GetWindowLongA(game, GWL_STYLE) & WS_MINIMIZE && times(WM_SIZE) == 1 && IsWindowVisible(game));
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    CHECK(times(WM_SIZE) == 1); /* the Mac's own word about it is no second message */
    CHECK(OpenIcon(game) && !IsIconic(game) && times(WM_SIZE) == 2);
    CHECK(DestroyWindow(game) && !IsWindow(game) && IsWindow(application));
    CHECK(DestroyWindow(helper) && DestroyWindow(application));
    after_a_console(instance, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX);
    after_a_console(instance, WS_OVERLAPPEDWINDOW);
    through_a_mode(instance);
    many_lines(instance);
    made_large(instance);
    pulled_at(instance, WS_CAPTION | WS_SYSMENU, 480, 400, 700, 600, false);
    pulled_at(instance, WS_OVERLAPPEDWINDOW, 480, 400, 700, 600, true);
    small_dialog(instance);
    return failures != 0;
}
