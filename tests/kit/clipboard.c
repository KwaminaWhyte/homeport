/* The clipboard: text and pictures in all their forms, between a program and the Mac, and in edit fields. The SDL of these tests has a clipboard of its own. */
#include <SDL3/SDL.h>
#include <windows.h>
#include <stdbool.h>
#include <richedit.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "clipboard_test";
static int failures, updates, lost, drawn;
static UINT asked;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static HANDLE block(const void *data, size_t size)
{
    HANDLE made = GlobalAlloc(GMEM_MOVEABLE, size);
    memcpy(GlobalLock(made), data, size);
    GlobalUnlock(made);
    return made;
}

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CLIPBOARDUPDATE) ++updates;
    if (message == WM_DRAWCLIPBOARD) ++drawn;
    if (message == WM_DESTROYCLIPBOARD) ++lost;
    if (message == WM_RENDERFORMAT) asked = (UINT)wparam, SetClipboardData((UINT)wparam, block("late", 5));
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static void messages(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}
static void from_another_app(const char *text) /* its text, and SDL's word that this program did not put it there */
{
    SDL_SetClipboardText(text);
    SDL_Event event = {.clipboard = {.type = SDL_EVENT_CLIPBOARD_UPDATE, .owner = false}};
    SDL_PushEvent(&event);
}

static void texts(HWND hwnd)
{
    CHECK(!CloseClipboard() && GetLastError() == 1418 && !GetClipboardData(CF_TEXT) && !SetClipboardData(CF_TEXT, NULL) && !EmptyClipboard());
    CHECK(!OpenClipboard((HWND)(uintptr_t)0x123456) && GetLastError() == ERROR_INVALID_WINDOW_HANDLE);
    CHECK(AddClipboardFormatListener(hwnd) && !AddClipboardFormatListener(hwnd) && !SetClipboardViewer(hwnd) && GetClipboardViewer() == hwnd);
    const DWORD number = GetClipboardSequenceNumber();
    CHECK(OpenClipboard(hwnd) && GetOpenClipboardWindow() == hwnd && EmptyClipboard() && GetClipboardOwner() == hwnd && !CountClipboardFormats());
    CHECK(!GetClipboardData(CF_TEXT) && !IsClipboardFormatAvailable(CF_TEXT));
    const WCHAR euro[] = {0x20ac, '\r', '\n', 0x3a9, 0}; /* a sign that code page 1252 has, and one that it has not */
    CHECK(SetClipboardData(CF_UNICODETEXT, block(euro, sizeof euro)));
    CHECK(IsClipboardFormatAvailable(CF_TEXT) && IsClipboardFormatAvailable(CF_OEMTEXT) && !IsClipboardFormatAvailable(CF_BITMAP));
    const char *narrow = GlobalLock(GetClipboardData(CF_TEXT));
    CHECK(narrow && !strcmp(narrow, "\x80\r\n?"));
    const LCID *locale = GlobalLock(GetClipboardData(CF_LOCALE));
    CHECK(locale && *locale == GetUserDefaultLCID());
    CHECK(EnumClipboardFormats(0) == CF_UNICODETEXT && EnumClipboardFormats(CF_UNICODETEXT) == CF_TEXT && EnumClipboardFormats(CF_TEXT) == CF_OEMTEXT && EnumClipboardFormats(CF_OEMTEXT) == CF_LOCALE && !EnumClipboardFormats(CF_LOCALE));
    CHECK(CloseClipboard() && !GetOpenClipboardWindow() && GetClipboardSequenceNumber() != number);
    messages();
    CHECK(updates == 1 && drawn == 2);
    char *shared = SDL_GetClipboardText();
    CHECK(shared && !strcmp(shared, "\xe2\x82\xac\n\xce\xa9"));
    SDL_free(shared);

    from_another_app("one\ntwo \xe2\x82\xac");
    UINT wanted[] = {CF_BITMAP, CF_TEXT};
    CHECK(GetPriorityClipboardFormat(wanted, 2) == CF_TEXT && !GetClipboardOwner());
    CHECK(OpenClipboard(NULL) && (narrow = GlobalLock(GetClipboardData(CF_TEXT))) && !strcmp(narrow, "one\r\ntwo \x80") && CloseClipboard());

    const UINT own = RegisterClipboardFormatA("Kit test");
    char name[32];
    CHECK(own >= 0xc000 && own == RegisterWindowMessageA("kit TEST") && GetClipboardFormatNameA(own, name, sizeof name) == 8 && !strcmp(name, "Kit test") && !GetClipboardFormatNameA(CF_TEXT, name, sizeof name));
    CHECK(OpenClipboard(hwnd) && EmptyClipboard() && SetClipboardData(own, block("data", 4)) && !SetClipboardData(CF_TEXT, NULL) && CloseClipboard());
    CHECK(asked == CF_TEXT); /* the Mac wants it when the clipboard closes */
    CHECK(OpenClipboard(hwnd) && GlobalSize(GetClipboardData(own)) == 4 && !strcmp(GlobalLock(GetClipboardData(CF_TEXT)), "late") && EmptyClipboard() && lost == 1 && CloseClipboard());
    CHECK(!SDL_HasClipboardText() && RemoveClipboardFormatListener(hwnd) && ChangeClipboardChain(hwnd, NULL) && !GetClipboardViewer());
}

static void pictures(HWND hwnd)
{
    HDC dc = CreateCompatibleDC(NULL), screen = GetDC(NULL);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 3, 2);
    ReleaseDC(NULL, screen);
    HGDIOBJ before = SelectObject(dc, bitmap);
    SetPixel(dc, 0, 0, RGB(255, 0, 0)), SetPixel(dc, 2, 1, RGB(0, 0, 255));
    SelectObject(dc, before);
    CHECK(OpenClipboard(hwnd) && EmptyClipboard() && SetClipboardData(CF_BITMAP, bitmap));
    const BITMAPINFOHEADER *dib = GlobalLock(GetClipboardData(CF_DIB));
    CHECK(dib && dib->biSize == 40 && dib->biWidth == 3 && dib->biHeight == 2 && dib->biBitCount == 32 && (((const uint32_t *)(dib + 1))[3] & 0xffffff) == 0xff0000);
    dib = GlobalLock(GetClipboardData(CF_DIBV5));
    CHECK(dib && dib->biSize == 124 && (((const uint32_t *)dib)[31 + 2] & 0xffffff) == 0x0000ff && CloseClipboard());
    size_t size = 0;
    void *file = SDL_GetClipboardData("image/bmp", &size);
    CHECK(file && size == 14 + 40 + 24 && !memcmp(file, "BM", 2));

    /* And back, as if another app had put the same file there. */
    SDL_Event event = {.clipboard = {.type = SDL_EVENT_CLIPBOARD_UPDATE, .owner = false}};
    SDL_PushEvent(&event);
    CHECK(OpenClipboard(NULL) && !IsClipboardFormatAvailable(CF_TEXT) && (bitmap = GetClipboardData(CF_BITMAP)));
    before = SelectObject(dc, bitmap);
    CHECK(GetPixel(dc, 0, 0) == RGB(255, 0, 0) && GetPixel(dc, 2, 1) == RGB(0, 0, 255) && GetPixel(dc, 1, 1) == 0);
    SelectObject(dc, before);
    SDL_free(file);
    /* A block that is shorter than its header says. */
    BITMAPINFOHEADER broken = {sizeof broken, 1000, 1000, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    CHECK(EmptyClipboard() && SetClipboardData(CF_DIB, block(&broken, sizeof broken)) && !GetClipboardData(CF_BITMAP) && CloseClipboard());
    DeleteDC(dc);
}

static bool holds(HWND hwnd, const char *text)
{
    char now[64];
    GetWindowTextA(hwnd, now, sizeof now);
    return !strcmp(now, text);
}
static void fields(HWND parent)
{
    HWND edit = CreateWindowExA(0, "EDIT", "hello world", WS_CHILD | WS_VISIBLE, 0, 0, 200, 20, parent, NULL, NULL, NULL);
    CHECK(!SendMessageA(edit, EM_CANUNDO, 0, 0));
    SendMessageA(edit, EM_SETSEL, 0, 6), SendMessageA(edit, WM_CUT, 0, 0);
    CHECK(holds(edit, "world") && SendMessageA(edit, EM_CANUNDO, 0, 0));
    SendMessageA(edit, EM_SETSEL, 5, 5), SendMessageA(edit, WM_CHAR, 22 /* Ctrl+V */, 0);
    CHECK(holds(edit, "worldhello "));
    CHECK(SendMessageA(edit, EM_UNDO, 0, 0) && holds(edit, "world") && SendMessageA(edit, WM_UNDO, 0, 0) && holds(edit, "worldhello ")); /* undone, and done again */
    SendMessageA(edit, EM_SETSEL, 5, 11), SendMessageA(edit, WM_CLEAR, 0, 0);
    SendMessageA(edit, WM_CHAR, 'a', 0), SendMessageA(edit, WM_CHAR, 'b', 0);
    CHECK(holds(edit, "worldab") && SendMessageA(edit, EM_UNDO, 0, 0) && holds(edit, "worldhello "));
    SendMessageA(edit, WM_CHAR, 1 /* Ctrl+A */, 0), SendMessageA(edit, WM_CHAR, 3, 0);
    from_another_app("first\nsecond");
    SendMessageA(edit, WM_PASTE, 0, 0);
    CHECK(holds(edit, "first")); /* one line has room for one */
    SendMessageA(edit, EM_SETREADONLY, TRUE, 0), SendMessageA(edit, WM_CHAR, 1, 0), SendMessageA(edit, WM_CHAR, 24, 0);
    CHECK(holds(edit, "first"));
    DestroyWindow(edit);
    edit = CreateWindowExA(0, "EDIT", "secret", WS_CHILD | WS_VISIBLE | ES_PASSWORD, 0, 0, 200, 20, parent, NULL, NULL, NULL);
    SendMessageA(edit, EM_SETSEL, 0, -1), SendMessageA(edit, WM_COPY, 0, 0);
    char *kept = SDL_GetClipboardText();
    CHECK(kept && !strcmp(kept, "first\nsecond"));
    SDL_free(kept);
    DestroyWindow(edit);
    edit = CreateWindowExA(0, "RICHEDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 200, 100, parent, NULL, NULL, NULL);
    CHECK(SendMessageA(edit, EM_CANPASTE, 0, 0));
    SendMessageA(edit, WM_PASTE, 0, 0);
    CHECK(holds(edit, "first\r\nsecond"));
    DestroyWindow(edit);
}

int main(void)
{
    WNDCLASSA info = {.lpfnWndProc = proc, .lpszClassName = "parent"};
    RegisterClassA(&info);
    HWND parent = CreateWindowExA(0, "parent", "first", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 400, 300, NULL, NULL, NULL, NULL);
    if (strcmp(SDL_GetCurrentVideoDriver(), "dummy")) return puts("Only with SDL_VIDEO_DRIVER=dummy: the user's clipboard is not for tests."), 1;
    texts(parent);
    pictures(parent);
    fields(parent);
    DestroyWindow(parent);
    printf("%d failures\n", failures);
    return failures != 0;
}
