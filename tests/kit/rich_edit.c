/* Rich edit controls of both kinds, reading rich text, and what an edit field says of its lines. */
#include <windows.h>
#include <stdbool.h>
#include <richedit.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "rich_edit_test";
static int failures, changes, choices;
static CHARRANGE told;
static bool take_keys;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_COMMAND && HIWORD(wparam) == EN_CHANGE) ++changes;
    if (message == WM_NOTIFY && ((const NMHDR *)lparam)->code == EN_SELCHANGE) ++choices, told = ((const SELCHANGE *)lparam)->chrg;
    if (message == WM_NOTIFY && ((const NMHDR *)lparam)->code == EN_MSGFILTER) return take_keys && ((const MSGFILTER *)lparam)->wParam == 'x';
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* A stream that gives a few bytes each time. */
typedef struct Bytes { char data[600]; LONG size, at, piece; } Bytes;
static DWORD CALLBACK reads(DWORD_PTR cookie, LPBYTE to, LONG size, LONG *done)
{
    Bytes *from = (Bytes *)cookie;
    *done = min(min(size, from->piece), from->size - from->at);
    memcpy(to, from->data + from->at, (size_t)*done);
    from->at += *done;
    return 0;
}
static DWORD CALLBACK writes(DWORD_PTR cookie, LPBYTE from, LONG size, LONG *done)
{
    Bytes *to = (Bytes *)cookie;
    *done = size;
    if (to->size + size >= (LONG)sizeof to->data) return 5;
    memcpy(to->data + to->size, from, (size_t)size);
    to->size += size, to->data[to->size] = 0;
    return 0;
}
static DWORD CALLBACK breaks(DWORD_PTR cookie, LPBYTE to, LONG size, LONG *done) { return (void)cookie, (void)to, (void)size, *done = 0, 9; }

/* This one never says that there is no more. */
static DWORD CALLBACK endless(DWORD_PTR cookie, LPBYTE to, LONG size, LONG *done)
{
    *done = min(size, (LONG)strlen((const char *)cookie));
    memcpy(to, (const char *)cookie, (size_t)*done);
    return 0;
}

static LRESULT stream_in(HWND edit, UINT kind, const char *text, DWORD *error)
{
    Bytes from = {.size = (LONG)strlen(text), .piece = 7};
    snprintf(from.data, sizeof from.data, "%s", text);
    EDITSTREAM stream = {(DWORD_PTR)&from, 0, reads};
    LRESULT count = SendMessageA(edit, EM_STREAMIN, kind, (LPARAM)&stream);
    if (error) *error = stream.dwError;
    return count;
}
static bool shows(HWND edit, const char *wanted)
{
    char text[300];
    GetWindowTextA(edit, text, sizeof text);
    if (strcmp(text, wanted)) fprintf(stderr, "it shows \"%s\", not \"%s\"\n", text, wanted);
    return !strcmp(text, wanted);
}

static void lines(HWND parent) /* of an edit field */
{
    char room[16] = {15, 0};
    HWND edit = CreateWindowExA(0, "EDIT", "one\r\ntwo three\r\n", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 200, 100, parent, NULL, NULL, NULL);
    CHECK(SendMessageA(edit, EM_GETLINECOUNT, 0, 0) == 3 && SendMessageA(edit, EM_LINEINDEX, 1, 0) == 5 && SendMessageA(edit, EM_LINEINDEX, 2, 0) == 16 && SendMessageA(edit, EM_LINEINDEX, 3, 0) == -1);
    CHECK(SendMessageA(edit, EM_LINEFROMCHAR, 4, 0) == 0 && SendMessageA(edit, EM_LINEFROMCHAR, 5, 0) == 1 && SendMessageA(edit, EM_LINELENGTH, 6, 0) == 9 && SendMessageA(edit, EM_LINELENGTH, 0, 0) == 3);
    CHECK(SendMessageA(edit, EM_GETLINE, 1, (LPARAM)room) == 9 && !strcmp(room, "two three") && !SendMessageA(edit, EM_GETMODIFY, 0, 0));
    SendMessageA(edit, EM_SETSEL, 5, 8), SendMessageA(edit, WM_CHAR, 'x', 0);
    CHECK(shows(edit, "one\r\nx three\r\n") && SendMessageA(edit, EM_GETMODIFY, 0, 0));
    SendMessageA(edit, WM_KEYDOWN, VK_UP, 0), SendMessageA(edit, WM_CHAR, 'y', 0);
    CHECK(shows(edit, "oyne\r\nx three\r\n"));
    SendMessageA(edit, EM_SETSEL, 6, 6), SendMessageA(edit, WM_CHAR, VK_BACK, 0); /* the end of a line goes as one */
    CHECK(shows(edit, "oynex three\r\n"));
    DestroyWindow(edit);
    edit = CreateWindowExA(0, "EDIT", "word word word word word word", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 90, 100, parent, NULL, NULL, NULL);
    int count = (int)SendMessageA(edit, EM_GETLINECOUNT, 0, 0);
    CHECK(count > 1 && count < 7 && SendMessageA(edit, EM_LINEINDEX, 1, 0) % 5 == 0);
    DestroyWindow(edit);
}

static void first_version(HWND parent)
{
    DWORD error = 0;
    char text[300];
    HWND edit = CreateWindowExA(0, "RICHEDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 200, 100, parent, (HMENU)5, NULL, NULL);
    CHECK(LoadLibraryA("RICHED32.DLL") && LoadLibraryA("riched20") && edit && SendMessageA(edit, EM_GETLIMITTEXT, 0, 0) == 32767);
    changes = 0;
    CHECK(stream_in(edit, SF_TEXT, "first line\nsecond line\r\nthird", &error) > 0 && !error && shows(edit, "first line\r\nsecond line\r\nthird") && !changes);
    CHECK(SendMessageA(edit, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_KEYEVENTS) == ENM_NONE && SendMessageA(edit, EM_GETEVENTMASK, 0, 0) == (ENM_CHANGE | ENM_SELCHANGE | ENM_KEYEVENTS));
    CHARRANGE range = {12, 18};
    choices = 0;
    SendMessageA(edit, EM_EXSETSEL, 0, (LPARAM)&range);
    CHECK(choices == 1 && told.cpMin == 12 && told.cpMax == 18 && SendMessageA(edit, EM_GETSELTEXT, 0, (LPARAM)text) == 6 && !strcmp(text, "second"));
    SendMessageA(edit, EM_REPLACESEL, 0, (LPARAM)"2nd");
    CHECK(shows(edit, "first line\r\n2nd line\r\nthird") && changes == 1);
    range = (CHARRANGE){0, -1}, SendMessageA(edit, EM_EXSETSEL, 0, (LPARAM)&range), SendMessageA(edit, EM_EXGETSEL, 0, (LPARAM)&range);
    CHECK(range.cpMin == 0 && range.cpMax == 27 && SendMessageA(edit, EM_EXLINEFROMCHAR, 0, 12) == 1 && SendMessageA(edit, EM_LINEINDEX, 2, 0) == 22);
    TEXTRANGEA part = {{6, 15}, text};
    CHECK(SendMessageA(edit, EM_GETTEXTRANGE, 0, (LPARAM)&part) == 9 && !strcmp(text, "line\r\n2nd"));
    FINDTEXTEXA find = {{0, -1}, "LINE", {0, 0}};
    CHECK(SendMessageA(edit, EM_FINDTEXTEX, 0, (LPARAM)&find) == 6 && find.chrgText.cpMax == 10 && SendMessageA(edit, EM_FINDTEXT, FR_MATCHCASE, (LPARAM)&find) == -1);

    take_keys = true, SendMessageA(edit, EM_SETSEL, 0, 0);
    SendMessageA(edit, WM_CHAR, 'x', 0), SendMessageA(edit, WM_CHAR, 'z', 0), take_keys = false; /* the program keeps the x for itself */
    CHECK(shows(edit, "zfirst line\r\n2nd line\r\nthird"));

    EDITSTREAM broken = {.dwCookie = 0};
    broken.pfnCallback = breaks; /* not as a constant: the structure is packed, and the linker wants addresses aligned */
    CHECK(!SendMessageA(edit, EM_STREAMIN, SF_TEXT, (LPARAM)&broken) && broken.dwError == 9);
    stream_in(edit, SF_RTF, "{\\rtf1\\ansi{\\fonttbl{\\f0 Arial;}}{\\colortbl;\\red1;}{\\*\\generator None;}\\pard\\b Bold\\b0  and \\{more\\}\\par\r\nna\\'efve\\tab\\u8364?!\\line\\emdash}", &error);
    CHECK(!error && shows(edit, "Bold and {more}\r\nna\xefve\t\x80!\r\n\x97"));
    EDITSTREAM again = {.dwCookie = (DWORD_PTR)"{\\rtf1 one\\{\\bin3 }}}{\\b two}}"};
    again.pfnCallback = endless;
    SendMessageA(edit, EM_STREAMIN, SF_RTF, (LPARAM)&again);
    CHECK(!again.dwError && shows(edit, "one{two"));
    HWND line = CreateWindowExA(0, RICHEDIT_CLASSA, "", WS_POPUP, 0, 0, 100, 20, NULL, NULL, NULL, NULL);
    again.dwCookie = (DWORD_PTR)"one\r\ntwo\r\n";
    CHECK(SendMessageA(line, EM_STREAMIN, SF_TEXT, (LPARAM)&again) == 3 && shows(line, "one") && DestroyWindow(line));
    stream_in(edit, SF_RTF, "no rich text", &error);
    CHECK(error);
    SendMessageA(edit, WM_SETTEXT, 0, (LPARAM)"a\\b\r\nc"), text[0] = 0;
    Bytes plain = {.size = 0}, rich = {.size = 0};
    EDITSTREAM out = {(DWORD_PTR)&plain, 0, writes}, out_rich = {(DWORD_PTR)&rich, 0, writes};
    CHECK(SendMessageA(edit, EM_STREAMOUT, SF_TEXT, (LPARAM)&out) == 6 && !strcmp(plain.data, "a\\b\r\nc") && SendMessageA(edit, EM_STREAMOUT, SF_RTF, (LPARAM)&out_rich) > 20);
    CHECK(!strncmp(rich.data, "{\\rtf1", 6) && stream_in(edit, SF_RTF, rich.data, &error) == 6 && shows(edit, "a\\b\r\nc"));

    SendMessageA(edit, EM_EXLIMITTEXT, 0, 8), SendMessageA(edit, EM_SETSEL, 0, 0);
    for (int i = 0; i < 5; ++i) SendMessageA(edit, WM_CHAR, 'q', 0);
    CHECK(shows(edit, "qqa\\b\r\nc") && stream_in(edit, SF_TEXT, "longer than eight", NULL) == 17 && shows(edit, "longer than eight"));
    CHECK(SendMessageA(edit, EM_SETOPTIONS, ECOOP_OR, ES_READONLY) & ES_READONLY && GetWindowLongA(edit, GWL_STYLE) & ES_READONLY);
    SendMessageA(edit, WM_CHAR, 'q', 0);
    CHECK(shows(edit, "longer than eight"));
    DestroyWindow(edit);
}

static void later_version(HWND parent)
{
    char text[64];
    WCHAR wide[64];
    HWND edit = CreateWindowExA(0, "RichEdit20A", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 200, 100, parent, NULL, NULL, NULL);
    SendMessageA(edit, WM_SETTEXT, 0, (LPARAM)"one\r\ntwo\r\nthree"); /* a line's end counts as one here */
    CHECK(SendMessageA(edit, EM_LINEINDEX, 1, 0) == 4 && SendMessageA(edit, EM_LINEINDEX, 2, 0) == 8 && SendMessageA(edit, EM_EXLINEFROMCHAR, 0, 8) == 2);
    SendMessageA(edit, EM_SETSEL, 4, 7);
    CHARRANGE range;
    SendMessageA(edit, EM_EXGETSEL, 0, (LPARAM)&range);
    CHECK(range.cpMin == 4 && range.cpMax == 7 && SendMessageA(edit, EM_GETSELTEXT, 0, (LPARAM)text) == 3 && !strcmp(text, "two"));
    TEXTRANGEA part = {{0, 7}, text};
    CHECK(SendMessageA(edit, EM_GETTEXTRANGE, 0, (LPARAM)&part) == 7 && !strcmp(text, "one\rtwo") && shows(edit, "one\r\ntwo\r\nthree"));
    FINDTEXTEXA find = {{13, 0}, "t", {0, 0}};
    CHECK(SendMessageA(edit, EM_FINDTEXTEX, 0, (LPARAM)&find) == 8 && SendMessageA(edit, EM_FINDTEXTEX, FR_DOWN, (LPARAM)&(FINDTEXTEXA){{0, -1}, "t", {0, 0}}) == 4);
    GETTEXTLENGTHEX length = {GTL_USECRLF, CP_ACP}, count = {0, CP_ACP};
    CHECK(SendMessageA(edit, EM_GETTEXTLENGTHEX, (WPARAM)&length, 0) == 15 && SendMessageA(edit, EM_GETTEXTLENGTHEX, (WPARAM)&count, 0) == 13);
    SETTEXTEX set = {0, CP_ACP};
    CHECK(SendMessageA(edit, EM_SETTEXTEX, (WPARAM)&set, (LPARAM)"{\\rtf1 rich}") == 1 && shows(edit, "rich"));

    /* the look: of the whole text, and never of a part */
    CHARFORMATA look = {.cbSize = sizeof look, .dwMask = CFM_COLOR | CFM_SIZE | CFM_BOLD, .dwEffects = CFE_BOLD, .yHeight = 400, .crTextColor = RGB(255, 0, 0)}, now = {.cbSize = sizeof now};
    CHECK(SendMessageA(edit, EM_SETBKGNDCOLOR, 0, RGB(0, 0, 80)) == (LRESULT)GetSysColor(COLOR_WINDOW) && SendMessageA(edit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&look));
    CHECK(SendMessageA(edit, EM_GETCHARFORMAT, TRUE, (LPARAM)&now) & CFM_COLOR && now.yHeight == 400 && now.crTextColor == RGB(255, 0, 0) && now.dwEffects & CFE_BOLD);
    UpdateWindow(edit);
    int red = 0;
    HDC dc = GetDC(edit);
    for (int y = 0; y < 40; ++y) for (int x = 0; x < 80; ++x) red += GetPixel(dc, x, y) == RGB(255, 0, 0);
    CHECK(red > 40 && GetPixel(dc, 190, 90) == RGB(0, 0, 80));
    ReleaseDC(edit, dc);
    SendMessageA(edit, EM_SETSEL, 0, 2);
    CHECK(!SendMessageA(edit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&look));
    DestroyWindow(edit);

    edit = CreateWindowExA(0, "RichEdit20W", "one\r\ntwo", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 200, 100, parent, NULL, NULL, NULL);
    TEXTRANGEW letters = {{2, 5}, wide};
    CHECK(SendMessageA(edit, EM_GETTEXTRANGE, 0, (LPARAM)&letters) == 3 && wide[0] == 'e' && wide[1] == '\r' && wide[2] == 't' && !wide[3]);
    GETTEXTEX how = {sizeof wide, GT_USECRLF, 1200, NULL, NULL};
    CHECK(SendMessageA(edit, EM_GETTEXTEX, (WPARAM)&how, (LPARAM)wide) == 8 && wide[4] == '\n' && wide[7] == 'o');
    CHARFORMATW face = {.cbSize = sizeof face, .dwMask = CFM_FACE, .szFaceName = {'A', 'r', 'i', 'a', 'l', 0}}, given = {.cbSize = sizeof given};
    CHECK(SendMessageA(edit, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&face) && SendMessageA(edit, EM_GETCHARFORMAT, 0, (LPARAM)&given) && given.szFaceName[4] == 'l' && !given.szFaceName[5]);
    DestroyWindow(edit);
}

int main(void)
{
    WNDCLASSA info = {.lpfnWndProc = proc, .lpszClassName = "parent", .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1)};
    RegisterClassA(&info);
    HWND parent = CreateWindowExA(0, "parent", "first", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 400, 300, NULL, NULL, NULL, NULL);
    lines(parent);
    first_version(parent);
    later_version(parent);
    DestroyWindow(parent);
    printf("%d failures\n", failures);
    return failures != 0;
}
