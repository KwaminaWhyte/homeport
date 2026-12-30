/* The list view, buttons the program draws itself, class data, and a window that outlives the one behind it. */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "list_view_test";
static int failures, drawn, columns;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DRAWITEM) {
        const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *)lparam;
        CHECK(wparam == 5 && item->CtlID == 5 && item->hDC && item->rcItem.right == 40 && !(item->itemState & ODS_SELECTED));
        ++drawn;
        return TRUE;
    }
    if (message == WM_NOTIFY && ((NMHDR *)lparam)->code == LVN_COLUMNCLICK) ++columns;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int CALLBACK backwards(LPARAM a, LPARAM b, LPARAM data) { return (int)(b - a) * (int)data; }

static void list_view(HWND parent)
{
    HWND list = CreateWindowExA(0, WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | LVS_REPORT, 0, 0, 100, 100, parent, NULL, NULL, NULL);
    char text[16];
    LVCOLUMNA column = {.mask = LVCF_TEXT | LVCF_WIDTH, .cx = 40, .pszText = (char *)"C"};
    CHECK(list && SendMessageA(list, LVM_INSERTCOLUMNA, 0, (LPARAM)&column) == 0);
    for (int i = 0; i < 3; ++i) {
        LVITEMA item = {.mask = LVIF_TEXT | LVIF_PARAM, .iItem = i, .pszText = (char *[]){(char *)"a", (char *)"b", (char *)"c"}[i], .lParam = i};
        CHECK(SendMessageA(list, LVM_INSERTITEMA, 0, (LPARAM)&item) == i);
    }
    SendMessageA(list, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 2)), SendMessageA(list, WM_LBUTTONUP, 0, MAKELPARAM(5, 2));
    CHECK(columns == 1 && ListView_GetNextItem(list, -1, LVNI_SELECTED) == -1);
    SendMessageA(list, WM_KEYDOWN, VK_DOWN, 0), SendMessageA(list, WM_KEYDOWN, VK_DOWN, 0);
    CHECK(ListView_GetNextItem(list, -1, LVNI_SELECTED) == 1 && ListView_GetSelectedCount(list) == 1);
    CHECK(ListView_DeleteItem(list, 0) && ListView_GetNextItem(list, -1, LVNI_SELECTED) == 0 && ListView_GetItemCount(list) == 2);
    CHECK(ListView_SortItems(list, backwards, 1));
    ListView_GetItemText(list, 0, 0, text, sizeof text);
    CHECK(!strcmp(text, "c") && !ListView_DeleteItem(list, 9));
    LVFINDINFOA by_text = {.flags = LVFI_STRING, .psz = "B"}, by_data = {.flags = LVFI_PARAM, .lParam = 2};
    CHECK(SendMessageA(list, LVM_FINDITEMA, (WPARAM)-1, (LPARAM)&by_text) == 1 && SendMessageA(list, LVM_FINDITEMA, 1, (LPARAM)&by_text) == -1);
    CHECK(SendMessageA(list, LVM_FINDITEMA, (WPARAM)-1, (LPARAM)&by_data) == 0);
    UpdateWindow(list);
    DestroyWindow(list);
}

static COLORREF at(HWND hwnd, int x, int y)
{
    HDC dc = GetDC(hwnd);
    COLORREF color = GetPixel(dc, x, y);
    ReleaseDC(hwnd, dc);
    return color;
}

static HIMAGELIST one_color(COLORREF color, int width)
{
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, width, 20);
    HGDIOBJ before = SelectObject(dc, bitmap);
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &(RECT){0, 0, width, 20}, brush);
    SelectObject(dc, before), DeleteObject(brush), DeleteDC(dc), ReleaseDC(NULL, screen);
    HIMAGELIST list = ImageList_Create(width, 20, ILC_COLOR24, 1, 0);
    ImageList_Add(list, bitmap, NULL);
    DeleteObject(bitmap);
    return list;
}

/* The picture for a row's state, its own beside it, and columns as wide as what they hold. */
static void pictures(HWND parent)
{
    enum { RED = 0x0000ff, GREEN = 0x00ff00 };
    HWND list = CreateWindowExA(0, WC_LISTVIEWA, "", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_NOCOLUMNHEADER, 0, 0, 300, 100, parent, NULL, NULL, NULL);
    HIMAGELIST red = one_color(RED, 10), green = one_color(GREEN, 16);
    CHECK(!SendMessageA(list, LVM_SETIMAGELIST, LVSIL_STATE, (LPARAM)red) && !SendMessageA(list, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)green));
    CHECK((HIMAGELIST)SendMessageA(list, LVM_GETIMAGELIST, LVSIL_SMALL, 0) == green && !SendMessageA(list, LVM_SETIMAGELIST, 7, (LPARAM)red));
    LVCOLUMNA column = {.mask = LVCF_TEXT | LVCF_WIDTH, .cx = 60, .pszText = (char *)"a long title of a column"};
    SendMessageA(list, LVM_INSERTCOLUMNA, 0, (LPARAM)&column), SendMessageA(list, LVM_INSERTCOLUMNA, 1, (LPARAM)&column);
    LVITEMA item = {.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_STATE, .pszText = (char *)"ab", .state = 1 << 12, .stateMask = LVIS_STATEIMAGEMASK};
    SendMessageA(list, LVM_INSERTITEMA, 0, (LPARAM)&item);
    item.iItem = 1, item.state = 0, item.iImage = -1;
    SendMessageA(list, LVM_INSERTITEMA, 0, (LPARAM)&item);
    UpdateWindow(list);
    CHECK(at(list, 2, 10) == RED && at(list, 9, 10) == RED && at(list, 10, 10) == GREEN && at(list, 25, 10) == GREEN && at(list, 26, 10) == 0xffffff);
    CHECK(at(list, 2, 31) == 0xffffff && at(list, 12, 31) == 0xffffff);
    item = (LVITEMA){.mask = LVIF_IMAGE | LVIF_STATE, .iItem = 1, .stateMask = LVIS_STATEIMAGEMASK};
    CHECK(SendMessageA(list, LVM_GETITEMA, 0, (LPARAM)&item) && item.iImage == -1 && !item.state);

    CHECK(SendMessageA(list, LVM_SETCOLUMNWIDTH, 0, MAKELPARAM(LVSCW_AUTOSIZE, 0)));
    int narrow = (int)SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0);
    CHECK(narrow > 26 && narrow < 60 && SendMessageA(list, LVM_SETCOLUMNWIDTH, 0, MAKELPARAM(LVSCW_AUTOSIZE_USEHEADER, 0)));
    int first = (int)SendMessageA(list, LVM_GETCOLUMNWIDTH, 0, 0);
    CHECK(first > narrow && SendMessageA(list, LVM_SETCOLUMNWIDTH, 1, MAKELPARAM(LVSCW_AUTOSIZE_USEHEADER, 0)));
    CHECK(SendMessageA(list, LVM_GETCOLUMNWIDTH, 1, 0) == max(300 - first, first));
    CHECK(!SendMessageA(list, LVM_SETCOLUMNWIDTH, 1, MAKELPARAM(-3, 0)));
    DestroyWindow(list), ImageList_Destroy(red), ImageList_Destroy(green);
}

int main(void)
{
    WNDCLASSA info = {.lpfnWndProc = proc, .lpszClassName = "parent", .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1)};
    MSG message;
    RegisterClassA(&info);
    HWND first = CreateWindowExA(0, "parent", "first", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 400, 300, NULL, NULL, NULL, NULL);
    HWND second = CreateWindowExA(0, "parent", "second", WS_POPUP | WS_CAPTION | WS_VISIBLE, 20, 30, 250, 260, NULL, NULL, NULL, NULL);
    list_view(first);
    pictures(first);

    HWND button = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 40, 20, second, (HMENU)5, NULL, NULL);
    UpdateWindow(button);
    CHECK(drawn == 1);
    HCURSOR hand = LoadCursorA(NULL, IDC_HAND);
    ULONG_PTR before = SetClassLongPtrA(button, GCLP_HCURSOR, (LONG_PTR)hand);
    CHECK(GetClassLongPtrA(button, GCLP_HCURSOR) == (ULONG_PTR)hand && SetClassLongPtrA(button, GCLP_HCURSOR, (LONG_PTR)before) == (ULONG_PTR)hand);

    /* The first window is the one the Mac shows. When it goes, the second takes its place and keeps what is in it. */
    RECT area;
    CHECK(SetWindowPos(first, NULL, 0, 0, 500, 320, 0) && GetWindowRect(first, &area) && area.right - area.left == 500 && area.bottom - area.top == 320);
    DestroyWindow(first);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    CHECK(!IsWindow(first) && IsWindowVisible(second) && GetActiveWindow() == second && GetParent(button) == second);
    RECT edges = {0};
    AdjustWindowRectEx(&edges, WS_POPUP | WS_CAPTION, FALSE, 0);
    CHECK(GetClientRect(second, &area) && area.right == 250 - (edges.right - edges.left) && area.bottom == 260 - (edges.bottom - edges.top));
    DestroyWindow(second);
    if (failures) return 1;
    puts("List views and drawn buttons passed.");
    return 0;
}
