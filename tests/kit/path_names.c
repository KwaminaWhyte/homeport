/* Windows paths ignore case, and drop trailing spaces and dots from each part. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

/* The names of MS-DOS, which old programs ask for where a space would be in the way. */
static void short_ones(const char *folder)
{
    char base[MAX_PATH], path[MAX_PATH * 2], other[MAX_PATH], shown[MAX_PATH];
    static const char *const names[] = {"long name of b.html", "Long name of a.html", "plain.txt", "one.two.three", "long name of c.html"};
    snprintf(base, sizeof base, "%skit short names", folder);
    CHECK(CreateDirectoryA(base, NULL));
    for (int i = 0; i < 5; ++i) {
        snprintf(path, sizeof path, "%s\\%s", base, names[i]);
        HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD done;
        CHECK(WriteFile(file, names[i], 5, &done, NULL) && CloseHandle(file));
    }
    snprintf(path, sizeof path, "%s\\long name of b.html", base);
    CHECK(GetShortPathNameA(path, other, sizeof other) && strstr(other, "\\KITSHO~1\\LONGNA~2.HTM") && !strchr(other, ' '));
    CHECK(GetLongPathNameA(other, shown, sizeof shown) && strstr(shown, "\\kit short names\\long name of b.html"));
    HANDLE file = CreateFileA(other, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(file != INVALID_HANDLE_VALUE && CloseHandle(file) && GetFileAttributesA("LONGNA~2.HTM") == INVALID_FILE_ATTRIBUTES);
    snprintf(path, sizeof path, "%s\\PLAIN.TXT", base);
    CHECK(GetShortPathNameA(path, other, sizeof other) && strstr(other, "~1\\plain.txt"));
    snprintf(path, sizeof path, "%s\\one.two.three", base);
    CHECK(GetShortPathNameA(path, other, sizeof other) && strstr(other, "\\ONETWO~1.THR"));
    for (int i = 0; i < 5; ++i) snprintf(path, sizeof path, "%s\\%s", base, names[i]), DeleteFileA(path);
    CHECK(RemoveDirectoryA(base));
}

int main(void)
{
    char folder[MAX_PATH], file[MAX_PATH], odd[MAX_PATH];
    CHECK(GetTempPathA(sizeof folder, folder));
    snprintf(file, sizeof file, "%skit_path_names.txt", folder);
    DeleteFileA(file);
    HANDLE handle = CreateFileA(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(handle != INVALID_HANDLE_VALUE);
    DWORD written = 0;
    CHECK(WriteFile(handle, "ok", 2, &written, NULL) && written == 2);
    CloseHandle(handle);
    snprintf(odd, sizeof odd, "%sKIT_PATH_NAMES.TXT . ", folder);
    handle = CreateFileA(odd, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(handle != INVALID_HANDLE_VALUE);
    char text[4] = "";
    DWORD got = 0;
    CHECK(handle != INVALID_HANDLE_VALUE && ReadFile(handle, text, 2, &got, NULL) && got == 2 && !memcmp(text, "ok", 2));
    if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    CHECK(GetFileAttributesA(odd) != INVALID_FILE_ATTRIBUTES);
    DeleteFileA(file);

    /* An empty name is no file and no folder, not the current one. */
    WIN32_FILE_ATTRIBUTE_DATA about;
    WIN32_FIND_DATAW found;
    static const WCHAR none[1] = {0};
#define NOTHING(x) do { SetLastError(0); CHECK((x) && (GetLastError() == ERROR_PATH_NOT_FOUND || GetLastError() == ERROR_FILE_NOT_FOUND)); } while (0)
    NOTHING(GetFileAttributesA("") == INVALID_FILE_ATTRIBUTES);
    NOTHING(GetFileAttributesW(none) == INVALID_FILE_ATTRIBUTES);
    NOTHING(!GetFileAttributesExA("", GetFileExInfoStandard, &about));
    NOTHING(!GetFileAttributesExW(none, GetFileExInfoStandard, &about));
    NOTHING(!SetFileAttributesA("", FILE_ATTRIBUTE_NORMAL));
    NOTHING(CreateFileA("", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL) == INVALID_HANDLE_VALUE);
    NOTHING(CreateFileW(none, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL) == INVALID_HANDLE_VALUE);
    NOTHING(FindFirstFileW(none, &found) == INVALID_HANDLE_VALUE);
    NOTHING(!CreateDirectoryA("", NULL));
    NOTHING(!RemoveDirectoryA(""));
    NOTHING(!DeleteFileA(""));
    NOTHING(!SetCurrentDirectoryA(""));
    NOTHING(!MoveFileA("", file));
    NOTHING(!CopyFileA("", file, FALSE));
    CHECK(GetFileAttributesA(".") & FILE_ATTRIBUTE_DIRECTORY);
    short_ones(folder);
    if (failures) return 1;
    puts("Path names passed.");
    return 0;
}
