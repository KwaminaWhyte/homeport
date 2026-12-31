/* --orders: steps that somebody writes into a file while the program runs. A line counts once it has its end, and a wrong one is said. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "../../kit/src/window/kit.h"

const char kit_program_name[] = "orders_test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static FILE *file;
static void write_down(const char *text) { fputs(text, file), fflush(file); }

/* The key that comes down within this time, or 0. */
static WPARAM key_within(DWORD wait)
{
    MSG message;
    for (const DWORD until = GetTickCount() + wait; (LONG)(until - GetTickCount()) > 0; Sleep(5)) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
            if (message.message == WM_KEYDOWN) return message.wParam;
        }
    }
    return 0;
}

int main(void)
{
    char path[] = "/tmp/orders-test-XXXXXX";
    const int made = mkstemp(path);
    CHECK(made >= 0 && (file = fdopen(made, "w")));
    if (!file) return 1;
    CHECK(kit_test_option("--orders", "/no such folder/at all") == 0 && kit_test_option("--orders", path) == 2);
    const WNDCLASSA type = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "orders"};
    RegisterClassA(&type);
    CHECK(CreateWindowExA(0, "orders", "orders", WS_POPUP | WS_VISIBLE, 0, 0, 64, 48, NULL, NULL, NULL, NULL));
    CHECK(key_within(150) == 0);
    write_down("press A\n");
    CHECK(key_within(2000) == 'A');
    write_down("press");
    CHECK(key_within(200) == 0); /* not whole yet */
    write_down(" B\nno-such-step\npress C\n");
    CHECK(key_within(2000) == 'B' && key_within(2000) == 'C' && key_within(200) == 0);
    fclose(file), unlink(path);
    return failures != 0;
}
