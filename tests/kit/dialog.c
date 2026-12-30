/* A dialog from a resource, driven by scripted keys and clicks, whose procedure is declared BOOL as old programs do. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../kit/src/window/kit.h"

const char kit_program_name[] = "dialog_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)
#define CONTROL(style, x, y, cx, cy, id, kind) LOWORD(style), HIWORD((style) | WS_CHILD | WS_VISIBLE), 0, 0, x, y, cx, cy, id, 0xffff, kind

enum { NAME = 10, CHECK_BOX = 11, RADIO_A = 12, RADIO_B = 13, LIST = 14, COMBO = 15 };

static const WORD dialog[] = {
    LOWORD(WS_POPUP | WS_CAPTION | DS_CENTER), HIWORD(WS_POPUP | WS_CAPTION), 0, 0, 6, 0, 0, 160, 120, 0, 0, 'T', 0, 0,
    CONTROL(WS_TABSTOP | WS_BORDER, 10, 10, 80, 12, NAME, 0x81), 0, 0, 0,
    CONTROL(WS_TABSTOP | BS_AUTOCHECKBOX, 10, 30, 60, 10, CHECK_BOX, 0x80), 'C', 0, 0,
    CONTROL(WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, 10, 45, 60, 10, RADIO_A, 0x80), 'A', 0, 0,
    CONTROL(WS_TABSTOP | BS_AUTORADIOBUTTON, 10, 60, 60, 10, RADIO_B, 0x80), 'B', 0, 0,
    CONTROL(WS_TABSTOP | WS_GROUP | WS_BORDER | LBS_NOTIFY | LBS_SORT, 90, 30, 60, 50, LIST, 0x83), 0, 0, 0,
    CONTROL(WS_TABSTOP | CBS_DROPDOWNLIST, 90, 85, 60, 60, COMBO, 0x85), 0, 0, 0,
    CONTROL(WS_TABSTOP | WS_GROUP | BS_DEFPUSHBUTTON, 10, 90, 40, 14, IDOK, 0x80), 'O', 0, 0};

/* The program's resources as a .res file: an empty entry, then dialog 100. */
struct { DWORD empty[8], size, header; WORD type[2], name[2]; DWORD version; WORD flags, language; DWORD more[2]; WORD data[sizeof dialog / 2]; }
    kit_program_resources = {.empty = {0, 32, 0xffff, 0xffff}, .size = sizeof dialog, .header = 32, .type = {0xffff, 5}, .name = {0xffff, 100}};
const size_t kit_program_resources_size = sizeof kit_program_resources;

static char got[32];
static UINT checks[3], selections;
static LONG_PTR picked;
static LRESULT combo_count, combo_sel, combo_data, combo_found;
static char combo_text[16];
static int combo_closed, combo_dropped;

static BOOL CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)lparam;
    if (message == WM_INITDIALOG) {
        static const char *const names[] = {"pear", "Apple", "fig"};
        for (int i = 0; i < 3; ++i) {
            LRESULT at = SendDlgItemMessageA(hwnd, LIST, LB_ADDSTRING, 0, (LPARAM)names[i]);
            SendDlgItemMessageA(hwnd, LIST, LB_SETITEMDATA, (WPARAM)at, i + 100);
            at = SendDlgItemMessageA(hwnd, COMBO, CB_ADDSTRING, 0, (LPARAM)names[i]);
            SendDlgItemMessageA(hwnd, COMBO, CB_SETITEMDATA, (WPARAM)at, 200 + i);
        }
        SendDlgItemMessageA(hwnd, COMBO, CB_SETCURSEL, 1, 0);
        combo_count = SendDlgItemMessageA(hwnd, COMBO, CB_GETCOUNT, 0, 0);
        combo_sel = SendDlgItemMessageA(hwnd, COMBO, CB_GETCURSEL, 0, 0);
        combo_data = SendDlgItemMessageA(hwnd, COMBO, CB_GETITEMDATA, (WPARAM)combo_sel, 0);
        combo_found = SendDlgItemMessageA(hwnd, COMBO, CB_FINDSTRINGEXACT, 0, (LPARAM)"fig");
        SendDlgItemMessageA(hwnd, COMBO, CB_GETLBTEXT, (WPARAM)combo_sel, (LPARAM)combo_text);
        RECT shown; GetWindowRect(GetDlgItem(hwnd, COMBO), &shown);
        RECT dropped; SendDlgItemMessageA(hwnd, COMBO, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&dropped);
        combo_closed = (int)(shown.bottom - shown.top), combo_dropped = (int)(dropped.bottom - dropped.top);
        CheckRadioButton(hwnd, RADIO_A, RADIO_B, RADIO_A);
        return TRUE;
    }
    if (message != WM_COMMAND) return FALSE;
    if (LOWORD(wparam) == LIST && HIWORD(wparam) == LBN_SELCHANGE) ++selections;
    if (wparam != IDOK) return FALSE;
    GetDlgItemTextA(hwnd, NAME, got, sizeof got);
    for (int i = 0; i < 3; ++i) checks[i] = IsDlgButtonChecked(hwnd, CHECK_BOX + i);
    picked = SendDlgItemMessageA(hwnd, LIST, LB_GETITEMDATA, (WPARAM)SendDlgItemMessageA(hwnd, LIST, LB_GETCURSEL, 0, 0), 0);
    EndDialog(hwnd, 42);
    return TRUE;
}

static int presses, releases, characters, doubles;
static BOOL held;

static LRESULT CALLBACK window_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_KEYDOWN && wparam == VK_CONTROL) ++presses, held = GetAsyncKeyState(VK_CONTROL) < 0;
    if (message == WM_KEYUP && wparam == VK_CONTROL) ++releases, held &= GetAsyncKeyState(VK_CONTROL) >= 0;
    if (message == WM_CHAR && wparam == VK_RETURN) ++characters;
    if (message == WM_LBUTTONDBLCLK && LOWORD(lparam) == 50 && HIWORD(lparam) == 60) ++doubles;
    if (message == WM_DESTROY) PostQuitMessage(7);
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static BOOL CALLBACK small_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)wparam;
    if (message == WM_INITDIALOG) {
        RECT around;
        GetClientRect(hwnd, &around);
        GetDlgItemTextA(hwnd, IDOK, got, sizeof got);
        EndDialog(hwnd, around.right > 100 && around.right < 600 ? (INT_PTR)lparam : 1);
    }
    return FALSE;
}

int main(void)
{
    memcpy(kit_program_resources.data, dialog, sizeof dialog);
    WNDCLASSA window_class = {.lpszClassName = "Test", .lpfnWndProc = window_procedure, .style = CS_DBLCLKS};
    RegisterClassA(&window_class);
    HWND hwnd = CreateWindowExA(0, "test", "test", WS_POPUP, 0, 0, 640, 480, NULL, NULL, NULL, NULL);
    CHECK(hwnd);
    CHECK(kit_test_option("--clock", "real") == 2 && kit_test_option("--clock", "odd") == 0);
    ShowWindow(hwnd, SW_SHOW);
    CHECK(GetFocus() == hwnd);

    /* Focus starts in the name; Tab goes on to the check box and the radio buttons, where arrows choose. */
    static const char *const keys[] = {"M", "u", "x", "Backspace", "Tab", "Space", "Tab", "Down", "Tab", "Down", "Down"};
    char text[32];
    int at = 50;
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i, at += 100) {
        snprintf(text, sizeof text, "%d:%s", at, keys[i]);
        CHECK(kit_test_option("--press", text) == 2);
    }
    snprintf(text, sizeof text, "%d:Return", at);
    kit_test_option("--press", text);
    CHECK(DialogBoxParamA(NULL, MAKEINTRESOURCEA(99), hwnd, (DLGPROC)procedure, 0) == -1);
    CHECK(DialogBoxParamA(NULL, MAKEINTRESOURCEA(100), hwnd, (DLGPROC)procedure, 0) == 42);
    CHECK(!strcmp(got, "Mu"));
    /* A dialog in memory with the font of message boxes, whose size is 0x7fff and which has no name. */
    static const WORD plain[] = {1, 0xffff, 0, 0, 0, 0, LOWORD(WS_POPUP | WS_CAPTION | DS_SETFONT), HIWORD(WS_POPUP | WS_CAPTION), 1, 0, 0, 160, 60, 0, 0, 0, 0x7fff,
        0, 0, 0, 0, 0, LOWORD(WS_TABSTOP), HIWORD(WS_CHILD | WS_VISIBLE), 10, 40, 40, 14, IDOK, 0, 0xffff, 0x80, 'G', 'o', 0, 0, 0};
    static DWORD aligned[sizeof plain / 4 + 1];
    memcpy(aligned, plain, sizeof plain);
    CHECK(DialogBoxIndirectParamA(NULL, (LPCDLGTEMPLATEA)aligned, hwnd, (DLGPROC)small_procedure, 77) == 77 && !strcmp(got, "Go"));
    CHECK(checks[0] == BST_CHECKED && checks[1] == BST_UNCHECKED && checks[2] == BST_CHECKED);
    CHECK(selections == 2 && picked == 102); /* sorted: Apple, fig, pear */
    CHECK(combo_count == 3 && combo_sel == 1 && combo_data == 201 && combo_found == 2 && !strcmp(combo_text, "Apple"));
    CHECK(combo_closed > 0 && combo_closed < combo_dropped); /* the field shows, the list waits below it */
    CHECK(IsWindowEnabled(hwnd) && GetFocus() == hwnd);

    static const char *const steps[][2] = {{"--hold", "100:Left Ctrl,100"}, {"--press", "300:Return"}, {"--double-click", "400:50,60"},
                                           {"--answer", "700:Test=No"}, {"--quit", "900"}};
    for (size_t i = 0; i < sizeof steps / sizeof *steps; ++i) {
        snprintf(text, sizeof text, "%d%s", at + 200 + atoi(steps[i][1]), steps[i][1] + strspn(steps[i][1], "0123456789"));
        CHECK(kit_test_option(steps[i][0], text) == 2);
    }
    CHECK(kit_test_option("--answer", "0:Test=Yes") == 2 && kit_test_option("--answer", "0:Another=no") == 2);
    CHECK(MessageBoxA(hwnd, "Sure?", "Test", MB_YESNO) == IDYES && MessageBoxA(hwnd, "Sure?", "Another", MB_YESNO) == IDNO);
    MSG message;
    for (;;) {
        if (!PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            WaitMessage();
            continue;
        }
        if (message.message == WM_QUIT) break;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (presses != 1 || releases != 1 || characters != 1 || doubles != 1)
        fprintf(stderr, "presses %d, releases %d, characters %d, double clicks %d\n", presses, releases, characters, doubles);
    CHECK(message.message == WM_QUIT && message.wParam == 7);
    CHECK(presses == 1 && releases == 1 && held && characters == 1 && doubles == 1);
    CHECK(MessageBoxA(NULL, "Sure?", "Test", MB_YESNO) == IDNO);
    return 0;
}
