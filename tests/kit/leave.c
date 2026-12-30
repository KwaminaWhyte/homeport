/* The player quits: every window that was open is asked, and a program that stays can be ended. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

const char kit_program_name[] = "leave_test";
int kit_test_option(const char *name, const char *value);

static int closes;
static LRESULT CALLBACK game(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CLOSE) ++closes;
    if (message == WM_DESTROY && GetWindowLongPtrA(hwnd, GWLP_USERDATA)) PostQuitMessage(7);
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static LRESULT CALLBACK stubborn(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    return message == WM_CLOSE ? ++closes, 0 : DefWindowProcA(hwnd, message, wparam, lparam);
}
static INT_PTR CALLBACK dialog(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)lparam;
    return message == WM_COMMAND && LOWORD(wparam) == IDCANCEL ? ++closes, EndDialog(hwnd, 5), TRUE : FALSE;
}

static HWND window(const char *kind, const char *title) { return CreateWindowExA(0, kind, title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL, NULL, NULL); }
static int messages(void)
{
    MSG message;
    while (GetMessageA(&message, NULL, 0, 0)) DispatchMessageA(&message);
    return (int)message.wParam;
}

static int title_and_game(void) /* the title picture goes first, then the window it left behind */
{
    window("game", "title");
    SetWindowLongPtrA(window("game", "game"), GWLP_USERDATA, 1);
    kit_test_option("--quit", "100");
    return messages() == 7 && closes == 2 ? 0 : 1;
}
static int under_a_dialog(void) /* the dialog first, as the window behind it takes no input, then that window */
{
    static const DWORD shape[] = {WS_POPUP | WS_CAPTION | WS_VISIBLE, 0, 0 /* no controls */, 100u << 16, 100, 0, 0};
    HWND owner = window("game", "game");
    SetWindowLongPtrA(owner, GWLP_USERDATA, 1);
    kit_test_option("--quit", "100");
    if (DialogBoxIndirectParamA(NULL, (LPCDLGTEMPLATEA)shape, owner, (DLGPROC)dialog, 0) != 5 || closes != 1) return 2;
    return messages() == 7 && closes == 2 ? 0 : 1;
}
static int asked_twice(const char *answer) /* it stays the first time; the second time the player may end it */
{
    window("stubborn", "stays");
    if (answer) kit_test_option("--answer", answer);
    kit_test_option("--quit", "100"), kit_test_option("--quit", "2000");
    return messages();
}
static int ended(void) { return asked_twice("0:leave_test=Yes"); }
static int goes_on(void) { return asked_twice(NULL); }

int main(void)
{
    static const struct { int (*run)(void); int code; const char *what; } parts[] = {
        {title_and_game, 0, "every window is asked"}, {under_a_dialog, 0, "a dialog, then the window under it"},
        {ended, 0, "a program that stays is ended"}, {goes_on, 79, "a hidden run does not stay for ever"}};
    int failures = 0;
    for (size_t i = 0; i < sizeof parts / sizeof *parts; ++i) {
        pid_t child = fork(); /* each has the kit for itself */
        if (!child) {
            WNDCLASSA kind = {.lpfnWndProc = game, .lpszClassName = "game"}, other = {.lpfnWndProc = stubborn, .lpszClassName = "stubborn"};
            kit_test_option("--clock", "virtual");
            RegisterClassA(&kind), RegisterClassA(&other);
            alarm(20);
            int code = parts[i].run();
            fflush(NULL);
            _exit(code);
        }
        int status = -1;
        waitpid(child, &status, 0);
        BOOL good = WIFEXITED(status) && WEXITSTATUS(status) == parts[i].code;
        printf("%s  %s (%#x)\n", good ? "ok    " : "FAILED", parts[i].what, (unsigned)status);
        failures += !good;
    }
    return failures != 0;
}
