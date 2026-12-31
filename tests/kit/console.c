/* The console that a program makes: what is written there can be read back, and it is where the C library finds it. */
#include <windows.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main(void)
{
    HANDLE none = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(none == INVALID_HANDLE_VALUE && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(!FreeConsole() && GetLastError() == ERROR_INVALID_PARAMETER && !AttachConsole(ATTACH_PARENT_PROCESS) && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(!SetConsoleTitleA("x") && GetLastError() == ERROR_INVALID_HANDLE);

    char name[] = "/tmp/kit-console-XXXXXX";
    const int file = mkstemp(name), before = dup(STDOUT_FILENO), typed = dup(STDIN_FILENO);
    dup2(file, STDOUT_FILENO);
    CHECK(AllocConsole() && !AllocConsole() && GetLastError() == ERROR_ACCESS_DENIED);
    HANDLE out = CreateFileA("conout$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(out != INVALID_HANDLE_VALUE && GetFileType(out) == FILE_TYPE_CHAR);
    DWORD done = 0, mode = 0;
    CONSOLE_SCREEN_BUFFER_INFO info;
    CHECK(GetConsoleMode(out, &mode) && mode == 3 && GetConsoleScreenBufferInfo(out, &info) && info.dwSize.X == 80 && !info.dwCursorPosition.X && info.wAttributes == 7);
    const WCHAR wide[] = {'o', 0xe9, '\n', 'x'};
    CHECK(WriteConsoleW(out, wide, 4, &done, NULL) && done == 4);
    CHECK(SetConsoleTextAttribute(out, FOREGROUND_RED) && WriteFile(out, "yz\r\n\tq", 6, &done, NULL) && done == 6);
    CHECK(GetConsoleScreenBufferInfo(out, &info) && info.dwCursorPosition.X == 9 && info.dwCursorPosition.Y == 2);
    WCHAR back[4] = {0};
    WORD colors[2] = {0};
    CHECK(ReadConsoleOutputCharacterW(out, back, 3, (COORD){0, 1}, &done) && done == 3 && back[0] == 'x' && back[1] == 'y' && back[2] == 'z');
    CHECK(ReadConsoleOutputAttribute(out, colors, 2, (COORD){0, 1}, &done) && colors[0] == 7 && colors[1] == FOREGROUND_RED);

    /* 300 lines further the first ones are gone. */
    for (int i = 0; i < 299; ++i) WriteConsoleA(out, "\n", 1, &done, NULL);
    CHECK(GetConsoleScreenBufferInfo(out, &info) && info.dwCursorPosition.Y == 299 && info.srWindow.Bottom == 299 && info.srWindow.Top == 275);
    CHECK(FillConsoleOutputCharacterA(out, '#', 100, (COORD){79, 0}, &done) && done == 100 && SetConsoleCursorPosition(out, (COORD){0, 0}));
    CHECK(!SetConsoleCursorPosition(out, (COORD){80, 0}) && GetLastError() == ERROR_INVALID_PARAMETER);
    CHAR_INFO cells[4] = {{{'A'}, 1}, {{'B'}, 2}, {{'C'}, 3}, {{'D'}, 4}}, seen[4];
    SMALL_RECT region = {78, 5, 90, 6};
    CHECK(WriteConsoleOutputW(out, cells, (COORD){2, 2}, (COORD){0, 0}, &region) && region.Right == 79 && region.Bottom == 6);
    SMALL_RECT part = {78, 5, 79, 6}, again = {10, 10, 11, 11};
    CHECK(ScrollConsoleScreenBufferW(out, &part, NULL, (COORD){10, 10}, &(CHAR_INFO){{'.'}, 7}) && ReadConsoleOutputW(out, seen, (COORD){2, 2}, (COORD){0, 0}, &again));
    CHECK(!memcmp(seen, cells, sizeof seen) && ReadConsoleOutputCharacterW(out, back, 1, (COORD){79, 6}, &done) && back[0] == '.');

    char title[16];
    CHECK(SetConsoleTitleA("Debug") && GetConsoleTitleA(title, sizeof title) == 5 && !strcmp(title, "Debug") && !GetConsoleWindow());
    CHECK(SetConsoleOutputCP(932) && GetConsoleOutputCP() == 932 && WriteConsoleA(out, "\x82\xa0", 2, &done, NULL) && done == 2);
    CHECK(ReadConsoleOutputCharacterW(out, back, 1, (COORD){0, 0}, &done) && back[0] == 0x3042);

    /* What is typed comes a line at a time, and events only from the program. */
    int ends[2];
    CHECK(!pipe(ends) && write(ends[1], "one\ntwo\n", 8) == 8 && dup2(ends[0], STDIN_FILENO) == STDIN_FILENO);
    close(ends[1]);
    HANDLE in = CreateFileW((const WCHAR[]){'C', 'O', 'N', 'I', 'N', '$', 0}, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    INPUT_RECORD key = {KEY_EVENT, {{TRUE, 1, 'A', 30, {'a'}, 0}}}, got[2];
    CHECK(GetNumberOfConsoleInputEvents(in, &done) && !done && WriteConsoleInputW(in, &key, 1, &done) && done == 1 && PeekConsoleInputW(in, got, 2, &done) && done == 1);
    CHECK(ReadConsoleInputW(in, got, 2, &done) && done == 1 && got[0].Event.KeyEvent.wVirtualKeyCode == 'A' && PeekConsoleInputW(in, got, 2, &done) && !done);
    CHECK(ReadConsoleW(in, back, 4, &done, NULL) && done == 4 && back[0] == 'o' && !ReadConsoleW(out, back, 4, &done, NULL));

    CHECK(FreeConsole() && !WriteConsoleW(out, wide, 4, &done, NULL) && GetLastError() == ERROR_INVALID_HANDLE);
    CloseHandle(out), CloseHandle(in);
    fflush(stdout), dup2(before, STDOUT_FILENO), dup2(typed, STDIN_FILENO);
    char text[32] = "";
    CHECK(pread(file, text, 14, 0) == 14 && !memcmp(text, "o\xc3\xa9\nxyz\r\n\tq\n\n", 13)); /* where the Mac program writes, in UTF-8 */
    close(file), unlink(name);

    HANDLE nothing = CreateFileA("NUL", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(nothing != INVALID_HANDLE_VALUE);
    CHECK(WriteFile(nothing, "gone", 4, &done, NULL) && done == 4 && CloseHandle(nothing));
    WIN32_FIND_DATAA found;
    CHECK(FindFirstFileA("NU?", &found) == INVALID_HANDLE_VALUE); /* and no file of that name */
    if (failures) return 1;
    puts("The console passed.");
    return 0;
}
