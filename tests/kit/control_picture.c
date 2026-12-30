/* Pictures in static controls and buttons: given by the program, or named in a dialog's template. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "../../kit/src/window/kit.h"

const char kit_program_name[] = "control_picture_test";

static int failures;
#define CHECK(condition) do { if (!(condition)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition), ++failures; } while (0)

enum { WIDE = 24, HIGH = 10, RED = 0x0000ff, GREEN = 0x00ff00, BLUE = 0xff0000 };

/* A dialog of number 100 with a picture of number 7, and that picture: a red bitmap of 24 x 10 whose last row, the first in memory, is green. */
#define ENTRY(kind, number, bytes) {{0, 32, 0xffff, 0xffff, 0, 0, 0, 0}, bytes, 32, {0xffff, kind}, {0xffff, number}, 0, 0, 0, {0, 0}}
typedef struct Head { DWORD empty[8], size, header; WORD type[2], name[2]; DWORD version; WORD flags, language; DWORD more[2]; } Head;
typedef struct Second { DWORD size, header; WORD type[2], name[2]; DWORD version; WORD flags, language; DWORD more[2]; } Second;
struct {
    Head head;
    WORD dialog[34];
    Second second;
    BITMAPINFOHEADER info;
    BYTE pixels[HIGH][WIDE * 3];
} kit_program_resources = {
    .head = ENTRY(5, 100, sizeof(WORD[34])),
    .dialog = {LOWORD(WS_POPUP), HIWORD(WS_POPUP), 0, 0, 1, 0, 0, 100, 60, 0, 0, 0, /* and its control: */
               LOWORD(SS_BITMAP), HIWORD(WS_CHILD | WS_VISIBLE), 0, 0, 0, 0, 90, 50, 5, 0xffff, 0x82, 0xffff, 7, 0},
    .second = {sizeof(BITMAPINFOHEADER) + HIGH * WIDE * 3, 32, {0xffff, 2}, {0xffff, 7}, 0, 0, 0, {0, 0}},
    .info = {sizeof(BITMAPINFOHEADER), WIDE, HIGH, 1, 24, BI_RGB, 0, 0, 0, 0, 0}};
const size_t kit_program_resources_size = sizeof kit_program_resources;

static COLORREF at(HWND hwnd, int x, int y)
{
    UpdateWindow(hwnd);
    HDC dc = GetDC(hwnd);
    COLORREF color = GetPixel(dc, x, y);
    ReleaseDC(hwnd, dc);
    return color;
}

static HBITMAP plain(int width, int height, COLORREF color, COLORREF last)
{
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, width, height);
    HGDIOBJ before = SelectObject(dc, bitmap);
    HBRUSH brush = CreateSolidBrush(color);
    RECT all = {0, 0, width, height};
    FillRect(dc, &all, brush);
    SetPixel(dc, width - 1, height - 1, last);
    SelectObject(dc, before);
    DeleteObject(brush);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    return bitmap;
}

static SIZE size(HWND hwnd)
{
    RECT all;
    GetClientRect(hwnd, &all);
    return (SIZE){all.right, all.bottom};
}

static int asked;
static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CTLCOLORSTATIC) return (LRESULT)GetStockObject(WHITE_BRUSH);
    if (message == WM_DRAWITEM) {
        const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *)lparam;
        asked += item->CtlType == ODT_STATIC && wparam == 9;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* What a person sees there: the windows put together. */
static COLORREF seen(int x, int y)
{
    char file[1100], step[1200], *folder = SDL_GetCurrentDirectory();
    snprintf(file, sizeof file, "%scontrol_picture.png", folder), SDL_free(folder);
    snprintf(step, sizeof step, "0:%s", file);
    CHECK(kit_test_option("--shot", step) == 2);
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    SDL_Surface *picture = SDL_LoadPNG(file);
    Uint8 r = 0, g = 0, b = 0, a = 0;
    CHECK(picture && SDL_ReadSurfacePixel(picture, x, y, &r, &g, &b, &a));
    SDL_DestroySurface(picture);
    remove(file);
    return RGB(r, g, b);
}

static INT_PTR CALLBACK nothing(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return (void)hwnd, (void)message, (void)wparam, (void)lparam, FALSE; }

static HWND still(HWND parent, DWORD style, int x) { return CreateWindowExA(0, "Static", "", WS_CHILD | WS_VISIBLE | style, x, 10, 50, 40, parent, NULL, NULL, NULL); }

int main(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    for (int y = 0; y < HIGH; ++y) {
        for (int x = 0; x < WIDE; ++x) kit_program_resources.pixels[y][3 * x + (y ? 2 : 1)] = 255;
    }
    WNDCLASSA info = {.lpfnWndProc = procedure, .lpszClassName = "frame"};
    RegisterClassA(&info);
    HWND frame = CreateWindowExA(0, "frame", "Frame", WS_POPUP | WS_VISIBLE, 0, 0, 400, 300, NULL, NULL, NULL, NULL);
    HBITMAP red = plain(20, 12, RED, GREEN), blue = plain(6, 8, BLUE, GREEN);

    /* The control gets the picture's size, and gives the one before back. */
    HWND bare = still(frame, SS_BITMAP, 10);
    CHECK(size(bare).cx == 50);

    /* Without one, what the program draws behind it shows, inside the border. */
    HWND lined = still(frame, SS_BITMAP | SS_CENTERIMAGE | WS_BORDER, 330);
    UpdateWindow(lined);
    HDC behind = GetDC(frame);
    HBRUSH brush = CreateSolidBrush(BLUE);
    FillRect(behind, &(RECT){5, 200, 395, 250}, brush), FillRect(behind, &(RECT){325, 5, 395, 60}, brush);
    ReleaseDC(frame, behind), DeleteObject(brush);
    CHECK(seen(340, 20) == BLUE && seen(330, 20) == 0 && seen(326, 20) == BLUE);
    SendMessageA(lined, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)red), UpdateWindow(lined);
    CHECK(seen(340, 20) == RED);
    DestroyWindow(lined);
    CHECK(!SendMessageA(bare, STM_SETIMAGE, IMAGE_ICON, (LPARAM)LoadIconA(NULL, IDI_APPLICATION)) && !SendMessageA(bare, STM_GETIMAGE, IMAGE_ICON, 0));
    CHECK(!SendMessageA(bare, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)red) && size(bare).cx == 20 && size(bare).cy == 12);
    CHECK(at(bare, 0, 0) == RED && at(bare, 19, 11) == GREEN && (HBITMAP)SendMessageA(bare, STM_GETIMAGE, IMAGE_BITMAP, 0) == red);
    CHECK((HBITMAP)SendMessageA(bare, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)blue) == red && size(bare).cx == 6 && at(bare, 5, 7) == GREEN);

    HWND middle = still(frame, SS_BITMAP | SS_CENTERIMAGE, 70);
    SendMessageA(middle, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)red);
    CHECK(size(middle).cx == 50 && at(middle, 0, 0) == RED && at(middle, 15 + 19, 14 + 11) == GREEN && at(middle, 15 + 20, 14 + 11) == RED);

    HWND wide = still(frame, SS_BITMAP | SS_REALSIZECONTROL, 130);
    SendMessageA(wide, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)red);
    CHECK(size(wide).cx == 50 && at(wide, 1, 1) == RED && at(wide, 49, 39) == GREEN);

    HWND corner = still(frame, SS_BITMAP | SS_RIGHTJUST, 190);
    SendMessageA(corner, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)red);
    RECT place;
    GetWindowRect(corner, &place);
    CHECK(place.right == 240 && place.bottom == 50 && place.left == 220);

    HWND icon = still(frame, SS_ICON, 250);
    HICON shield = LoadIconA(NULL, IDI_APPLICATION);
    CHECK(!SendMessageA(icon, STM_SETICON, (WPARAM)shield, 0) && (HICON)SendMessageA(icon, STM_GETICON, 0, 0) == shield && size(icon).cx == 32 && size(icon).cy == 32);
    int drawn = 0;
    for (int i = 0; i < 32; ++i) drawn += at(icon, i, 16) != 0xffffff;
    CHECK(drawn);

    HWND own = CreateWindowExA(0, "Static", "", WS_CHILD | WS_VISIBLE | SS_OWNERDRAW, 300, 10, 50, 40, frame, (HMENU)9, NULL, NULL);
    UpdateWindow(own);
    CHECK(asked == 1);

    HWND button = CreateWindowExA(0, "Button", "text", WS_CHILD | WS_VISIBLE | BS_BITMAP, 10, 100, 40, 30, frame, NULL, NULL, NULL);
    CHECK(!SendMessageA(button, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)red) && (HBITMAP)SendMessageA(button, BM_GETIMAGE, IMAGE_BITMAP, 0) == red);
    CHECK(at(button, 10, 9) == RED && at(button, 29, 20) == GREEN && at(button, 5, 5) != RED);

    HWND dialog = CreateDialogParamA(NULL, MAKEINTRESOURCEA(100), frame, nothing, 0), named = GetDlgItem(dialog, 5);
    ShowWindow(dialog, SW_SHOW);
    CHECK(named && size(named).cx == WIDE && size(named).cy == HIGH && at(named, 3, 3) == RED && at(named, 3, HIGH - 1) == GREEN);

    CHECK(DestroyWindow(frame) && GetObjectA(red, 0, NULL)); /* the program's own pictures stay */
    SDL_Quit();
    return failures != 0;
}
