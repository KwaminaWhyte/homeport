/* The two extra mouse buttons, the sideways wheel, and the numpad's own Enter key, as messages and as what is held. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>

#include "../../kit/src/window/window.h"

const char kit_program_name[] = "mouse_keys_test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

/* The next message of the mouse or keyboard, or an empty one. */
static MSG next(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        if (message.message >= WM_KEYFIRST && message.message <= WM_MOUSELAST && message.message != WM_MOUSEMOVE && message.message != WM_TIMER) return message;
        DispatchMessageA(&message);
    }
    return (MSG){0};
}
static bool is(UINT kind, WORD held, WORD extra)
{
    MSG message = next();
    return message.message == kind && LOWORD(message.wParam) == held && HIWORD(message.wParam) == extra && LOWORD(message.lParam) == 40 && HIWORD(message.lParam) == 30;
}
static bool is_enter(UINT kind, bool extended)
{
    MSG message = next();
    return message.message == kind && message.wParam == VK_RETURN && (message.lParam >> 16 & 0xff) == 0x1c && !(message.lParam & 1 << 24) == !extended;
}
static void send_key(SDL_Keycode key, bool down)
{
    SDL_Event event = {.key = {.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP, .windowID = SDL_GetWindowID(kit_shown()), .key = key, .down = down}};
    SDL_PushEvent(&event);
}
static void send_wheel(float across, float down)
{
    SDL_Event event = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .windowID = SDL_GetWindowID(kit_shown()), .x = across, .y = down, .integer_x = (int)across, .integer_y = (int)down}};
    SDL_PushEvent(&event);
}

int main(void)
{
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    WNDCLASSA type = {.style = CS_DBLCLKS, .lpfnWndProc = DefWindowProcA, .lpszClassName = "keys"};
    RegisterClassA(&type);
    HWND window = CreateWindowExA(0, "keys", "", WS_POPUP | WS_VISIBLE, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    CHECK(window && GetFocus() == window);
    UpdateWindow(window);
    kit_mouse_move((POINT){40, 30});
    next();

    kit_mouse_button(3, true);
    CHECK(is(WM_XBUTTONDOWN, MK_XBUTTON1, XBUTTON1) && (GetAsyncKeyState(VK_XBUTTON1) & 0xffff) == 0x8001 && !GetAsyncKeyState(VK_XBUTTON2));
    kit_mouse_button(4, true);
    CHECK(is(WM_XBUTTONDOWN, MK_XBUTTON1 | MK_XBUTTON2, XBUTTON2) && GetAsyncKeyState(VK_XBUTTON2) & 0x8000);
    kit_mouse_button(3, false), kit_mouse_button(4, false);
    CHECK(is(WM_XBUTTONUP, MK_XBUTTON2, XBUTTON1) && is(WM_XBUTTONUP, 0, XBUTTON2) && !(GetAsyncKeyState(VK_XBUTTON1) & 0x8000));
    kit_mouse_button(4, true), kit_mouse_button(4, false); /* the second time, quickly */
    CHECK(is(WM_XBUTTONDBLCLK, MK_XBUTTON2, XBUTTON2) && is(WM_XBUTTONUP, 0, XBUTTON2));
    kit_mouse_button(0, true), kit_mouse_button(0, false);
    CHECK(is(WM_LBUTTONDOWN, MK_LBUTTON, 0) && is(WM_LBUTTONUP, 0, 0));

    send_wheel(1, 0), send_wheel(-2, 0), send_wheel(0, 1);
    CHECK(is(WM_MOUSEHWHEEL, 0, 120) && is(WM_MOUSEHWHEEL, 0, (WORD)-120) && is(WM_MOUSEHWHEEL, 0, (WORD)-120) && is(WM_MOUSEWHEEL, 0, 120) && !next().message);

    send_key(SDLK_KP_ENTER, true), send_key(SDLK_KP_ENTER, false), send_key(SDLK_RETURN, true), send_key(SDLK_RETURN, false);
    CHECK(is_enter(WM_KEYDOWN, true) && is_enter(WM_KEYUP, true) && is_enter(WM_KEYDOWN, false) && is_enter(WM_KEYUP, false));
    return failures != 0;
}
