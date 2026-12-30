/* A UNICODE program: wchar_t of 16 bits, in the C and C++ libraries and in Windows calls. */
#include <windows.h>
#include <commctrl.h>
#include <tchar.h>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

extern "C" const char kit_program_name[] = "unicode_test";

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
using namespace std;

static void c_library()
{
    static_assert(sizeof(WCHAR) == 2 && sizeof(wchar_t) == 2 && is_same<TCHAR, wchar_t>::value, "WCHAR is 16 bits");
    WCHAR text[32];
    CHECK(wcslen(L"abc") == 3 && !wcscmp(L"abc", L"abc") && wcscmp(L"abc", L"abd") < 0 && _wcsicmp(L"ABC", L"abc") == 0);
    CHECK(!wcscmp(wcscpy(text, L"one"), L"one") && !wcscmp(wcscat(text, L" two"), L"one two"));
    CHECK(wcschr(text, L't') == text + 4 && wcsstr(text, L"two") == text + 4 && !wcsstr(text, L"three"));
    CHECK(wcstol(L"-12x", NULL, 10) == -12 && _wtoi(L"77") == 77);
    CHECK(swprintf(text, 32, L"%d %ls %s", 5, L"wide", L"too") == 10 && !wcscmp(text, L"5 wide too"));
    CHECK(wcscpy_s(text, L"safe") == 0 && !_tcscmp(text, _T("safe")) && lstrlen(text) == 4);
    /* In a wide format %s is wide and %S narrow. */
    CHECK(wsprintf(text, L"%s|%S|%04X|%-4d|%c", L"w", "n", 0xab, 7, L'z') == 15 && !wcscmp(text, L"w|n|00AB|7   |z"));
}

static void cpp_library()
{
    wstring text = L"a long enough text to live outside of the string object";
    text += L"!";
    CHECK(text.size() == 56 && text.find(L"live") == 22 && text.substr(2, 4) == L"long" && text.back() == L'!');
    CHECK(to_wstring(10300) == L"10300" && to_wstring(-1ull) == L"18446744073709551615" && to_wstring(1.5) == L"1.500000");
    CHECK(stoi(L"42") == 42 && stod(L"2.5") == 2.5);
    map<wstring, int> names{{L"b", 2}, {L"a", 1}};
    CHECK(names.begin()->first == L"a");

    wstringstream words(L"Esteban 10300 1.25");
    wstring name;
    int score = 0;
    double part = 0;
    CHECK(words >> name >> score >> part && name == L"Esteban" && score == 10300 && part == 1.25);
    wostringstream out;
    out << L"x=" << 12 << L' ' << 0.5 << L' ' << "narrow";
    CHECK(out.str() == L"x=12 0.5 narrow");

    char folder[MAX_PATH];
    CHECK(GetTempPathA(MAX_PATH, folder) > 0);
    wstring path = wstring(folder, folder + strlen(folder)) + L"kit_unicode.txt";
    {
        wofstream file(path.c_str());
        file << L"Jos\u00e9\t" << 4900 << L"\n" << L"Ana " << 7 << L"\n";
    }
    wifstream file(path.c_str());
    vector<pair<wstring, int>> players;
    while (file >> name >> score) players.push_back({name, score});
    CHECK(players.size() == 2 && players[0].first == L"Jos\u00e9" && players[0].second == 4900 && players[1].second == 7);
    file.close();
    CHECK(DeleteFile(path.c_str()));
}

static void windows()
{
    WNDCLASSEX info{sizeof info};
    info.lpfnWndProc = DefWindowProc;
    info.lpszClassName = L"Wide\u00e9";
    WCHAR text[32];
    CHECK(RegisterClassEx(&info) != 0);
    HWND hwnd = CreateWindow(L"wide\u00e9", L"T\u00eftle", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, NULL, NULL);
    CHECK(hwnd);
    CHECK(GetWindowText(hwnd, text, 32) == 5 && !wcscmp(text, L"T\u00eftle") && GetWindowTextLength(hwnd) == 5);
    CHECK(GetWindowText(hwnd, text, 3) == 2 && !wcscmp(text, L"T\u00ef"));
    CHECK(SetWindowTextA(hwnd, "caf\xe9") && GetWindowText(hwnd, text, 32) == 4 && !wcscmp(text, L"caf\u00e9"));
    char narrow[8];
    CHECK(GetWindowTextA(hwnd, narrow, 8) == 4 && !strcmp(narrow, "caf\xe9"));

    /* The kit's own controls are narrow inside. */
    HWND edit = CreateWindow(L"EDIT", L"first", WS_CHILD | WS_VISIBLE, 0, 0, 90, 20, hwnd, (HMENU)5, NULL, NULL);
    CHECK(edit && GetDlgItem(hwnd, 5) == edit && GetDlgItemText(hwnd, 5, text, 32) == 5 && !wcscmp(text, L"first"));
    CHECK(SetDlgItemText(hwnd, 5, L"\u00e9t\u00e9") && GetWindowText(edit, text, 32) == 3 && !wcscmp(text, L"\u00e9t\u00e9"));

    HWND list = CreateWindow(WC_LISTVIEW, L"", WS_CHILD | LVS_REPORT, 0, 0, 200, 100, hwnd, NULL, NULL, NULL);
    LVCOLUMN column{LVCF_TEXT | LVCF_WIDTH, 0, 90, const_cast<LPWSTR>(L"Name")};
    CHECK(ListView_InsertColumn(list, 0, &column) == 0 && ListView_InsertColumn(list, 1, &column) == 1);
    LVITEM item{};
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.pszText = const_cast<LPWSTR>(L"Jos\u00e9");
    item.lParam = 9;
    CHECK(ListView_InsertItem(list, &item) == 0);
    ListView_SetItemText(list, 0, 1, const_cast<LPWSTR>(L"10300"));
    ListView_GetItemText(list, 0, 1, text, 32);
    CHECK(!wcscmp(text, L"10300"));
    LVITEM got{};
    got.mask = LVIF_TEXT | LVIF_PARAM;
    got.pszText = text;
    got.cchTextMax = 32;
    CHECK(ListView_GetItem(list, &got) && !wcscmp(text, L"Jos\u00e9") && got.lParam == 9);
    DestroyWindow(hwnd);
}

int main()
{
    c_library();
    cpp_library();
    windows();
    if (failures) return 1;
    puts("Unicode programs passed.");
    return 0;
}
