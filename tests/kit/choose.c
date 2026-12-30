/* The dialogs for a color, a font, a file and a folder. A timer does what a player would, as each of them holds the program up. */
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "../../kit/src/window/window.h"

const char kit_program_name[] = "choose_test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static void click(HWND hwnd, int x, int y)
{
    SendMessageA(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y)), SendMessageA(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
}
static void press(HWND dialog, int id) { SendMessageA(dialog, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)GetDlgItem(dialog, id)); }

static HWND owner;
static int way;
static void CALLBACK player(HWND hwnd, UINT message, UINT_PTR id, DWORD time)
{
    HWND dialog = GetActiveWindow();
    char text[64] = "";
    (void)hwnd, (void)message, (void)time;
    if (dialog == owner || !dialog) return;
    KillTimer(NULL, id);
    CHECK(!IsWindowEnabled(owner) && GetWindowTextA(dialog, text, sizeof text));
    UpdateWindow(dialog);
    if (way == 0) { /* green, by its place; then a little more red, by the number; and into the program's own */
        RECT green = {6 + 2 * 16, 16 + 2 * 13, 0, 0};
        MapDialogRect(dialog, &green);
        CHECK(!strcmp(text, "Color") && GetDlgItemInt(dialog, 0x2c2, NULL, FALSE) == 0x12 && GetDlgItemInt(dialog, 0x2c4, NULL, FALSE) == 0x56);
        click(dialog, green.left + 5, green.top + 5);
        CHECK(GetDlgItemInt(dialog, 0x2c3, NULL, FALSE) == 255 && GetDlgItemInt(dialog, 0x2c2, NULL, FALSE) == 0);
        SetDlgItemTextA(dialog, 0x2c2, "7"), press(dialog, 0x2c8), press(dialog, IDOK);
    } else if (way == 1) press(dialog, IDCANCEL);
    else {
        char face[64] = "", size[16] = "";
        HWND faces = GetDlgItem(dialog, 0x470), styles = GetDlgItem(dialog, 0x471);
        CHECK(!strcmp(text, "Font") && SendMessageA(faces, LB_GETCOUNT, 0, 0) >= 2);
        SendMessageA(faces, LB_GETTEXT, (WPARAM)SendMessageA(faces, LB_GETCURSEL, 0, 0), (LPARAM)face), GetDlgItemTextA(dialog, 0x473, size, sizeof size);
        CHECK(!strcmp(face, "Arial") && !strcmp(size, "12") && SendMessageA(styles, LB_GETCURSEL, 0, 0) == 2);
        SendMessageA(styles, LB_SETCURSEL, 3, 0), SetDlgItemTextA(dialog, 0x473, "18"), CheckDlgButton(dialog, 0x411, BST_CHECKED), press(dialog, IDOK);
    }
}

int main(void)
{
    WNDCLASSA info = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "owner"};
    RegisterClassA(&info);
    owner = CreateWindowExA(0, "owner", "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL, NULL, NULL);
    COLORREF own[16] = {0};
    CHOOSECOLORA color = {.lStructSize = sizeof color, .hwndOwner = owner, .rgbResult = 0x563412, .lpCustColors = own, .Flags = CC_RGBINIT};
    SetTimer(NULL, 0, 50, player);
    CHECK(ChooseColorA(&color) && color.rgbResult == RGB(7, 255, 0) && own[0] == RGB(7, 255, 0) && IsWindowEnabled(owner) && !CommDlgExtendedError());
    way = 1, SetTimer(NULL, 0, 50, player);
    CHECK(!ChooseColorA(&color) && color.rgbResult == RGB(7, 255, 0) && !CommDlgExtendedError());
    color.lpCustColors = NULL;
    CHECK(!ChooseColorA(&color) && CommDlgExtendedError() == CDERR_INITIALIZATION);

    HDC dc = GetDC(NULL);
    const int inch = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(NULL, dc);
    LOGFONTA font = {.lfHeight = -MulDiv(12, inch, 72), .lfWeight = FW_BOLD, .lfFaceName = "Arial"};
    CHOOSEFONTA about = {.lStructSize = sizeof about, .hwndOwner = owner, .lpLogFont = &font, .Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_EFFECTS};
    way = 2, SetTimer(NULL, 0, 50, player);
    CHECK(ChooseFontA(&about) && about.iPointSize == 180 && font.lfHeight == -MulDiv(18, inch, 72) && font.lfItalic && font.lfWeight == FW_BOLD && font.lfUnderline && !strcmp(font.lfFaceName, "Arial"));
    about.Flags |= CF_LIMITSIZE, about.nSizeMin = 20, about.nSizeMax = 10;
    CHECK(!ChooseFontA(&about) && CommDlgExtendedError() == CFERR_MAXLESSTHANMIN);

    char file[64] = "", title[32] = "", folder[64];
    OPENFILENAMEA open = {.lStructSize = sizeof open, .hwndOwner = owner, .lpstrFilter = "Text\0*.txt;*.doc\0All\0*.*\0", .lpstrFile = file, .nMaxFile = sizeof file, .lpstrFileTitle = title,
                          .nMaxFileTitle = sizeof title, .lpstrTitle = "Pick one", .lpstrDefExt = "txt"};
    CHECK(!GetOpenFileNameA(&open) && !file[0] && !CommDlgExtendedError()); /* nobody answers: as if the player pressed Cancel */
    kit_test_option("--answer", "0:Pick one=/tmp/some/name.txt");
    CHECK(GetOpenFileNameA(&open) && !strcmp(title, "name.txt") && open.nFileOffset == strlen(file) - 8 && !strcmp(file + open.nFileOffset, "name.txt") && !strcmp(file + open.nFileExtension, "txt"));
    CHECK(strchr(file, '\\') && !strchr(file, '/') && !(open.Flags & OFN_EXTENSIONDIFFERENT));
    open.nMaxFile = 8;
    CHECK(!GetOpenFileNameA(&open) && CommDlgExtendedError() == FNERR_BUFFERTOOSMALL);
    open.nMaxFile = sizeof file, open.lpstrTitle = NULL, file[0] = 0;
    kit_test_option("--answer", "0:Save As=/tmp/some/other");
    CHECK(GetSaveFileNameA(&open) && !strcmp(title, "other.txt")); /* the program's ending is added */
    CHECK(!kit_choose_folder(owner, "Where?", NULL, folder, sizeof folder));
    kit_test_option("--answer", "0:Where?=/tmp");
    CHECK(kit_choose_folder(owner, "Where?", NULL, folder, sizeof folder) && !strcmp(folder + strlen(folder) - 4, "\\tmp"));
    DestroyWindow(owner);
    if (failures) return 1;
    puts("Choosing a color, a font, a file and a folder passed.");
    return 0;
}
