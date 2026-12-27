/* 16-bit text: the formatter and the wide window functions. u"" is 16 bits wide here as on Windows. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-wide-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define W(text) ((const WCHAR *)u##text)

int kit_swprintf(WCHAR *out, size_t count, const WCHAR *format, ...);
size_t kit_wcslen(const WCHAR *text);

static bool same(const WCHAR *a, const WCHAR *b)
{
    size_t length = kit_wcslen(b);
    return kit_wcslen(a) == length && !memcmp(a, b, length * sizeof *a);
}

int main(void)
{
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    WCHAR out[64];
    /* Microsoft's meanings: s is wide in a wide format, hs is narrow, I64 is 64 bits. */
    CHECK(kit_swprintf(out, 64, W("%s - Time: %I64d / 45 secs - FPS: %.0f"), W("Game"), 5000000000LL, 59.7) == 43);
    CHECK(same(out, W("Game - Time: 5000000000 / 45 secs - FPS: 60")));
    kit_swprintf(out, 64, W("%hs|%S|%ls|%5d|%-4s|%04x|%c%%"), "a", "b", W("c"), 42, W("d"), 0xbeef, 'e');
    CHECK(same(out, W("a|b|c|   42|d   |beef|e%")));
    /* Programs pass the size in bytes. Nothing past the text may be touched. */
    WCHAR small[8];
    memset(small, 0x55, sizeof small);
    kit_swprintf(small, sizeof small, W("%d"), 7);
    CHECK(small[0] == '7' && !small[1] && small[2] == 0x5555);

    WNDCLASSW class = {.lpfnWndProc = DefWindowProcW, .lpszClassName = W("Wide")};
    CHECK(RegisterClassW(&class));
    HWND hwnd = CreateWindowExW(0, W("WIDE"), W("Title"), WS_OVERLAPPED | WS_SYSMENU, 0, 0, 300, 300, NULL, NULL, NULL, NULL);
    CHECK(hwnd);
    CHECK(GetWindowTextW(hwnd, out, 64) == 5 && same(out, W("Title")));
    CHECK(SetWindowTextW(hwnd, W("caf\u00e9")) && GetWindowTextW(hwnd, out, 64) == 4 && same(out, W("caf\u00e9")));
    HDC dc = GetDC(hwnd);
    SIZE wide, narrow;
    CHECK(GetTextExtentPoint32W(dc, W("Score"), 5, &wide) && GetTextExtentPoint32A(dc, "Score", 5, &narrow));
    CHECK(wide.cx == narrow.cx && wide.cy == narrow.cy);
    DestroyWindow(hwnd);
    SDL_Quit();
    return failures != 0;
}
