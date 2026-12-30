/* A list view that asks the program for texts and pictures, boxes to tick, the views with icons, and pictures that go with the list. */
#include <windows.h>
#include <commctrl.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "list_asks_test";
static int failures, asked, asked_pictures, ticked, activated, keep, refuse;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != WM_NOTIFY) return DefWindowProcA(hwnd, message, wparam, lparam);
    NMHDR *head = (NMHDR *)lparam;
    if (head->code == LVN_GETDISPINFOA) {
        LVITEMA *item = &((NMLVDISPINFOA *)lparam)->item;
        if (item->mask & LVIF_TEXT) ++asked, snprintf(item->pszText, (size_t)item->cchTextMax, "row %d.%d", item->iItem, item->iSubItem);
        if (item->mask & LVIF_IMAGE) ++asked_pictures, item->iImage = item->iItem & 1;
        if (keep) item->mask |= LVIF_DI_SETITEM;
    }
    if (head->code == LVN_ITEMCHANGING && refuse) return TRUE;
    if (head->code == LVN_ITEMCHANGED && (((NMLISTVIEW *)lparam)->uNewState ^ ((NMLISTVIEW *)lparam)->uOldState) & LVIS_STATEIMAGEMASK) ++ticked;
    if (head->code == LVN_ITEMACTIVATE) activated = ((NMITEMACTIVATE *)lparam)->iItem + 1;
    return 0;
}

static HWND make(HWND parent, DWORD style, int width, int height)
{
    HWND list = CreateWindowExA(0, WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | style, 0, 0, width, height, parent, (HMENU)3, NULL, NULL);
    LVCOLUMNA column = {.mask = LVCF_WIDTH | LVCF_TEXT, .cx = 100, .pszText = (char *)"C"};
    for (int i = 0; i < 2; ++i) SendMessageA(list, LVM_INSERTCOLUMNA, (WPARAM)i, (LPARAM)&column);
    return list;
}
static void fill(HWND list, int rows, char *text, int image)
{
    for (int i = 0; i < rows; ++i) CHECK(SendMessageA(list, LVM_INSERTITEMA, 0, (LPARAM)&(LVITEMA){.mask = LVIF_TEXT | LVIF_IMAGE, .iItem = i, .pszText = text, .iImage = image}) == i);
}
static COLORREF at(HWND hwnd, int x, int y)
{
    HDC dc = GetDC(hwnd);
    COLORREF color = GetPixel(dc, x, y);
    ReleaseDC(hwnd, dc);
    return color;
}
static HIMAGELIST two_colors(int size)
{
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, size * 2, size);
    HGDIOBJ before = SelectObject(dc, bitmap);
    for (int i = 0; i < 2; ++i) {
        HBRUSH brush = CreateSolidBrush(i ? 0x00ff00 : 0x0000ff);
        FillRect(dc, &(RECT){i * size, 0, i * size + size, size}, brush), DeleteObject(brush);
    }
    SelectObject(dc, before), DeleteDC(dc), ReleaseDC(NULL, screen);
    HIMAGELIST list = ImageList_Create(size, size, ILC_COLOR24, 2, 0);
    ImageList_Add(list, bitmap, NULL), DeleteObject(bitmap);
    return list;
}
static bool same_text(HWND list, int row, int column, const char *wanted)
{
    char text[32] = "";
    ListView_GetItemText(list, row, column, text, sizeof text);
    return !strcmp(text, wanted);
}

static void asks(HWND parent)
{
    HWND list = make(parent, LVS_REPORT, 300, 100);
    HIMAGELIST small = two_colors(16);
    fill(list, 2, LPSTR_TEXTCALLBACKA, I_IMAGECALLBACK);
    SendMessageA(list, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)small);
    CHECK(same_text(list, 1, 0, "row 1.0") && asked == 1 && same_text(list, 1, 1, ""));
    CHECK(SendMessageA(list, LVM_SETITEMTEXTA, 1, (LPARAM)&(LVITEMA){.iSubItem = 1, .pszText = LPSTR_TEXTCALLBACKA}) && same_text(list, 1, 1, "row 1.1"));
    UpdateWindow(list);
    RECT icon = {LVIR_ICON, 0, 0, 0};
    CHECK(SendMessageA(list, LVM_GETITEMRECT, 1, (LPARAM)&icon) && icon.right - icon.left == 16 && at(list, icon.left + 8, icon.top + 8) == 0x00ff00 && asked_pictures);
    LVFINDINFOA find = {.flags = LVFI_STRING, .psz = "row 1.0"};
    CHECK(SendMessageA(list, LVM_FINDITEMA, (WPARAM)-1, (LPARAM)&find) == 1);
    keep = 1, same_text(list, 0, 0, "row 0.0"), keep = 0; /* what it says to keep is not asked for again */
    int before = asked;
    CHECK(same_text(list, 0, 0, "row 0.0") && asked == before && same_text(list, 1, 0, "row 1.0") && asked == before + 1);
    refuse = 1;
    ListView_SetItemState(list, 0, LVIS_SELECTED, LVIS_SELECTED);
    refuse = 0;
    CHECK(!ListView_GetSelectedCount(list));
    SendMessageA(list, LVM_DELETECOLUMN, 0, 0);
    CHECK(same_text(list, 1, 0, "row 1.0") && same_text(list, 0, 0, ""));
    CHECK(ImageList_GetImageCount(small) == 2);
    DestroyWindow(list);
    CHECK(!ImageList_GetImageCount(small)); /* it went with the list */

    small = two_colors(16), list = make(parent, LVS_REPORT | LVS_SHAREIMAGELISTS, 300, 100);
    SendMessageA(list, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)small), DestroyWindow(list);
    CHECK(ImageList_GetImageCount(small) == 2 && ImageList_Destroy(small));
}

static void owned_by_the_program(HWND parent)
{
    HWND list = make(parent, LVS_REPORT | LVS_OWNERDATA, 300, 100);
    CHECK(SendMessageA(list, LVM_INSERTITEMA, 0, (LPARAM)&(LVITEMA){.mask = LVIF_TEXT, .pszText = (char *)"no"}) == -1);
    CHECK(SendMessageA(list, LVM_SETITEMCOUNT, 100000, 0) && ListView_GetItemCount(list) == 100000 && same_text(list, 99999, 1, "row 99999.1"));
    asked = 0, InvalidateRect(list, NULL, TRUE), UpdateWindow(list);
    CHECK(asked > 2 && asked < 40); /* only for what shows */
    SendMessageA(list, LVM_ENSUREVISIBLE, 5000, 0);
    int top = (int)SendMessageA(list, LVM_GETTOPINDEX, 0, 0), fit = (int)SendMessageA(list, LVM_GETCOUNTPERPAGE, 0, 0);
    CHECK(fit > 2 && top + fit == 5001);
    ListView_SetItemState(list, 5000, LVIS_SELECTED, LVIS_SELECTED);
    CHECK(ListView_GetNextItem(list, -1, LVNI_SELECTED) == 5000 && SendMessageA(list, LVM_SETITEMCOUNT, 10, 0) && !ListView_GetSelectedCount(list));
    CHECK(SendMessageA(list, LVM_GETTOPINDEX, 0, 0) <= 10);
    DestroyWindow(list);
}

static void boxes(HWND parent)
{
    HWND list = make(parent, LVS_REPORT | LVS_NOCOLUMNHEADER, 300, 100);
    fill(list, 3, (char *)"tick", 0);
    SendMessageA(list, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_CHECKBOXES, LVS_EX_CHECKBOXES);
    CHECK(ListView_GetCheckState(list, 0) == 0 && SendMessageA(list, LVM_GETIMAGELIST, LVSIL_STATE, 0));
    UpdateWindow(list);
    int dark[2] = {0, 0};
    for (int round = 0; round < 2; ++round) {
        for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) dark[round] += at(list, x, y) == 0;
        if (round) break;
        SendMessageA(list, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(8, 8)), SendMessageA(list, WM_LBUTTONUP, 0, MAKELPARAM(8, 8)), UpdateWindow(list);
    }
    CHECK(dark[1] > dark[0] && ticked == 1 && ListView_GetCheckState(list, 0) == 1 && !ListView_GetSelectedCount(list));
    LVHITTESTINFO hit = {.pt = {8, 8}};
    CHECK(SendMessageA(list, LVM_HITTEST, 0, (LPARAM)&hit) == 0 && hit.flags == LVHT_ONITEMSTATEICON);
    hit.pt = (POINT){150, 8};
    CHECK(SendMessageA(list, LVM_SUBITEMHITTEST, 0, (LPARAM)&hit) == 0 && hit.iSubItem == 1);
    SendMessageA(list, WM_KEYDOWN, VK_DOWN, 0), SendMessageA(list, WM_KEYDOWN, VK_DOWN, 0), SendMessageA(list, WM_KEYDOWN, VK_SPACE, 0);
    CHECK(ListView_GetCheckState(list, 1) == 1 && ticked == 2);
    ListView_SetCheckState(list, 1, 0);
    CHECK(ListView_GetCheckState(list, 1) == 0 && ticked == 3);
    SendMessageA(list, WM_KEYDOWN, VK_RETURN, 0);
    CHECK(activated == 2);
    SendMessageA(list, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(25, 8)), SendMessageA(list, WM_LBUTTONUP, 0, MAKELPARAM(25, 8));
    CHECK(activated == 1);
    DestroyWindow(list);
}

static void icons(HWND parent)
{
    HWND list = make(parent, LVS_ICON, 170, 300);
    HIMAGELIST large = two_colors(32);
    POINT place = {0, 0};
    RECT icon = {LVIR_ICON, 0, 0, 0}, label = {LVIR_LABEL, 0, 0, 0};
    fill(list, 3, (char *)"name", 1);
    SendMessageA(list, LVM_SETIMAGELIST, LVSIL_NORMAL, (LPARAM)large);
    UpdateWindow(list);
    DWORD spacing = (DWORD)SendMessageA(list, LVM_GETITEMSPACING, FALSE, 0);
    CHECK(LOWORD(spacing) == 75 && HIWORD(spacing) == 75);
    CHECK(SendMessageA(list, LVM_GETITEMRECT, 1, (LPARAM)&icon) && icon.left == 75 + 21 && icon.right - icon.left == 32 && at(list, icon.left + 16, icon.top + 16) == 0x00ff00);
    CHECK(SendMessageA(list, LVM_GETITEMRECT, 1, (LPARAM)&label) && label.top >= icon.bottom && label.left > 75 && label.right < 150); /* the name is below and in the middle */
    CHECK(SendMessageA(list, LVM_GETITEMPOSITION, 2, (LPARAM)&place) && place.x == 21 && place.y > 75); /* the third begins a new line */
    SendMessageA(list, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(icon.left + 5, icon.top + 5)), SendMessageA(list, WM_LBUTTONUP, 0, 0);
    CHECK(ListView_GetNextItem(list, -1, LVNI_SELECTED) == 1);
    SendMessageA(list, WM_KEYDOWN, VK_LEFT, 0), SendMessageA(list, WM_KEYDOWN, VK_DOWN, 0);
    CHECK(ListView_GetNextItem(list, -1, LVNI_SELECTED) == 2);
    CHECK(SendMessageA(list, LVM_SETITEMPOSITION, 2, MAKELPARAM(100, 200)) && SendMessageA(list, LVM_GETITEMPOSITION, 2, (LPARAM)&place) && place.x == 100 && place.y == 200);
    UpdateWindow(list);
    CHECK(at(list, 116, 216) == 0x00ff00 && at(list, 37, 95) == 0xffffff);
    CHECK(SendMessageA(list, LVM_ARRANGE, 0, 0) && SendMessageA(list, LVM_GETITEMPOSITION, 2, (LPARAM)&place) && place.x == 21);
    DestroyWindow(list);

    list = make(parent, LVS_LIST, 200, 100); /* down first, then the next column */
    fill(list, 20, (char *)"a name", 0);
    int rows = 0;
    RECT first = {LVIR_BOUNDS, 0, 0, 0}, next = {LVIR_BOUNDS, 0, 0, 0};
    SendMessageA(list, LVM_GETITEMRECT, 0, (LPARAM)&first);
    for (rows = 1; rows < 20; ++rows) {
        next = (RECT){LVIR_BOUNDS, 0, 0, 0}, SendMessageA(list, LVM_GETITEMRECT, (WPARAM)rows, (LPARAM)&next);
        if (next.left != first.left) break;
        CHECK(next.top > first.top);
    }
    CHECK(rows > 2 && rows < 9 && next.top == first.top && next.left == SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0));
    CHECK(SendMessageA(list, LVM_SETCOLUMNWIDTH, 0, 90) && SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0) == 90);
    SendMessageA(list, WM_KEYDOWN, VK_HOME, 0), SendMessageA(list, WM_KEYDOWN, VK_RIGHT, 0);
    CHECK(ListView_GetNextItem(list, -1, LVNI_SELECTED) == rows);
    UpdateWindow(list), DestroyWindow(list);
}

int main(void)
{
    WNDCLASSA info = {.lpfnWndProc = proc, .lpszClassName = "parent", .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1)};
    RegisterClassA(&info);
    HWND parent = CreateWindowExA(0, "parent", "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 500, 400, NULL, NULL, NULL, NULL);
    asks(parent), owned_by_the_program(parent), boxes(parent), icons(parent);
    DestroyWindow(parent);
    if (failures) return 1;
    puts("Lists that ask, boxes and icons passed.");
    return 0;
}
